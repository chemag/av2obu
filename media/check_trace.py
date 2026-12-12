#!/usr/bin/env python3

# SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Cross-check the av2obu reads against an AVM decoder trace.

The reference is the AVM decoder (avmdec), instrumented to log every
bit buffer read (avm_rb_read_*(): f(n), uvlc(), leb128(), ns(n), su(n),
rg(n), subexp, ...) with its bit offset in the IVF frame, its size, and its
value (see avm_rb_trace.patch, and the avmdec-trace target in the Makefile).
Those reads are exactly the header syntax elements: the tile data is read
by the arithmetic decoder, which is not traced.

For each stream, the script runs "av2obu --dump-reads" (one line per
descriptor read, with the same bit offsets), and compares the two lists,
frame by frame and bit offset by bit offset, in both directions:

* an AVM read with no av2obu read at the same bit offset is an error
  (MISSING),
* a read at the same bit offset with a different size, or a different
  value, is an error (MISMATCH), unless both sides read the same bit span
  contiguously in different steps (e.g. AVM reads the byte alignment bit
  by bit, and the CDEF primary and secondary strengths as one 6-bit
  literal), and the two sides give the same bits for the span (only for
  fixed-width reads: f(n), tu(n), and the alignment and trailing bits):
  such spans are counted separately,
* an av2obu read with no AVM read at the same bit offset is an error
  (EXTRA), except for the ones that AVM does not do through its bit
  buffer: the num_bytes_in_obu of each OBU (AVM decodes it with
  avm_uleb_decode()), the byte alignment and trailing bits (AVM checks
  them on the bytes), and the tile sizes (AVM reads them with
  mem_get_le*()).

Values are compared when both sides use the same descriptor. The reads are
the same bits in both cases, so a matching bit offset and size means the
same bits were read as one syntax element.

The AVM decoder reads some headers more than once (e.g. it peeks at the
sequence header): identical reads at the same bit offset are counted once.

Usage:
  check_trace.py [--av2obu <tool>] <stream.ivf>...
(each stream needs its <stream.ivf>.avmtrace trace next to it)
"""

import argparse
import csv
import subprocess
import sys

# av2obu reads that the AVM decoder does without its bit buffer
OURS_ONLY_KINDS = {"align", "trailing", "le"}
# descriptors whose values the two sides compute the same way
COMPARABLE_KINDS = {"f", "uvlc", "svlc", "su", "ns", "rg", "leb128", "le",
                    "tu"}


def file_bits(data, pos, num_bits):
    """The bits at a bit offset of a buffer."""
    return "".join(format(data[(pos + i) // 8], "08b")[(pos + i) % 8]
                   for i in range(num_bits))


def raw_bits(num_bits, value, kind, frame_data=None, pos=0):
    """The bits read by a fixed-width read, or None for variable-length
    descriptors."""
    if kind == "bytes":
        # a block of bytes that AVM copies (not parsed): the bits are the
        # stream bits
        return file_bits(frame_data, pos, num_bits)
    if kind in ("f", "align", "trailing"):
        return format(value, "0%ib" % num_bits) if num_bits else ""
    if kind == "tu":
        # tu(n): value 1 bits, then a 0 bit if value < n
        return "1" * value + "0" * (num_bits - value)
    return None


def read_ivf_frames(path):
    data = open(path, "rb").read()
    frames = []
    offset = 32
    while offset + 12 <= len(data):
        size = int.from_bytes(data[offset:offset + 4], "little")
        frames.append(data[offset + 12:offset + 12 + size])
        offset += 12 + size
    return frames


def parse_avm_trace(path, frame_sizes):
    """Return {frame: {bit_offset: (num_bits, value, kind, label)}}, and
    the number of conflicting duplicates."""
    frames = {}
    conflicts = []
    for line in open(path):
        fields = line.rstrip("\n").split(",")
        if len(fields) < 6:
            continue
        tu, pos, num_bits, value = (int(x) for x in fields[:4])
        kind, label = fields[4], fields[5]
        if pos < 0 or tu >= len(frame_sizes):
            continue
        # reads past the frame end are look-aheads into the next one
        if pos + num_bits > 8 * frame_sizes[tu] or num_bits == 0:
            continue
        reads = frames.setdefault(tu, {})
        if pos in reads:
            old = reads[pos]
            if (old[0], old[1]) != (num_bits, value):
                conflicts.append((tu, pos, old, (num_bits, value, kind,
                                                 label)))
            # keep the last read (the decode, not the peek)
        reads[pos] = (num_bits, value, kind, label)
    return frames, conflicts


def parse_av2obu_reads(text):
    frames = {}
    rows = csv.reader(text.splitlines())
    next(rows, None)
    for row in rows:
        if len(row) < 5:
            continue
        frame, pos, num_bits, value = (int(x) for x in row[:4])
        frames.setdefault(frame, {})[pos] = (num_bits, value, row[4])
    return frames


def parse_obu_starts(text, frame_offsets):
    """Return {frame: set of bit offsets of each OBU num_bytes_in_obu}."""
    starts = {}
    rows = csv.reader(text.splitlines())
    next(rows, None)
    for row in rows:
        frame, offset = int(row[1]), int(row[2])
        starts.setdefault(frame, set()).add(8 * (offset - frame_offsets[frame]))
    return starts


def check_stream(av2obu, path, verbose, ignore_obu_size_values):
    frames_data = read_ivf_frames(path)
    frame_sizes = [len(frame) for frame in frames_data]
    frame_offsets = []
    offset = 32
    for size in frame_sizes:
        frame_offsets.append(offset + 12)
        offset += 12 + size
    avm, conflicts = parse_avm_trace(path + ".avmtrace", frame_sizes)
    proc = subprocess.run([av2obu, "--dump-reads", path],
                          capture_output=True, text=True)
    ours = parse_av2obu_reads(proc.stdout)
    lengths = subprocess.run([av2obu, "--dump-length", path],
                             capture_output=True, text=True)
    obu_starts = parse_obu_starts(lengths.stdout, frame_offsets)

    errors = []
    checked = 0
    values = 0
    regrouped = 0
    ignored = 0
    for frame in sorted(set(avm) | set(ours)):
        a = avm.get(frame, {})
        o = ours.get(frame, {})
        starts = obu_starts.get(frame, set())
        # group the reads of both sides into spans of overlapping reads
        events = [(pos, pos + v[0], "avm", pos) for pos, v in a.items()]
        events += [(pos, pos + v[0], "ours", pos) for pos, v in o.items()]
        events.sort(key=lambda e: (e[0], e[1]))
        groups = []
        for event in events:
            if groups and event[0] < groups[-1]["end"]:
                groups[-1]["events"].append(event)
                groups[-1]["end"] = max(groups[-1]["end"], event[1])
            else:
                groups.append({"start": event[0], "end": event[1],
                               "events": [event]})
        for group in groups:
            avm_pos = sorted(e[3] for e in group["events"] if e[2] == "avm")
            our_pos = sorted(e[3] for e in group["events"] if e[2] == "ours")
            if not avm_pos:
                # reads that the AVM decoder does not do through its bit
                # buffer
                for pos in our_pos:
                    onum_bits, ovalue, okind = o[pos]
                    if okind in OURS_ONLY_KINDS or (okind == "leb128" and
                                                    pos in starts):
                        ignored += 1
                    else:
                        errors.append("frame %i bit %i: EXTRA %s read of %i "
                                      "bits (value %i)" % (
                                          frame, pos, okind, onum_bits,
                                          ovalue))
                continue
            if not our_pos:
                for pos in avm_pos:
                    num_bits, value, kind, label = a[pos]
                    errors.append("frame %i bit %i: MISSING %s read of %i "
                                  "bits (value %i, %s)" % (
                                      frame, pos, kind, num_bits, value,
                                      label))
                continue
            if len(avm_pos) == 1 and len(our_pos) == 1:
                pos = avm_pos[0]
                num_bits, value, kind, label = a[pos]
                onum_bits, ovalue, okind = o[our_pos[0]]
                if our_pos[0] != pos or onum_bits != num_bits:
                    errors.append("frame %i bit %i: MISMATCH size: avm %s %i "
                                  "bits at bit %i (value %i, %s), av2obu %s "
                                  "%i bits at bit %i (value %i)" % (
                                      frame, pos, kind, num_bits, pos, value,
                                      label, okind, onum_bits, our_pos[0],
                                      ovalue))
                    continue
                checked += 1
                if kind == okind and kind in COMPARABLE_KINDS:
                    values += 1
                    if (ignore_obu_size_values and kind == "leb128" and
                            pos in starts):
                        continue
                    if value != ovalue:
                        errors.append("frame %i bit %i: MISMATCH value: avm "
                                      "%i (%s %s), av2obu %i" % (
                                          frame, pos, value, kind, label,
                                          ovalue))
                continue
            # several reads on a side: both sides must read the same span,
            # contiguously (e.g. AVM reads the byte alignment bit by bit)
            def contiguous(positions, reads):
                end = group["start"]
                for pos in positions:
                    if pos != end:
                        return False
                    end = pos + reads[pos][0]
                return end == group["end"]
            frame_data = frames_data[frame]
            avm_bits = [raw_bits(a[p][0], a[p][1], a[p][2], frame_data, p)
                        for p in avm_pos]
            our_bits = [raw_bits(o[p][0], o[p][1], o[p][2], frame_data, p)
                        for p in our_pos]
            same_bits = (None not in avm_bits and None not in our_bits and
                         "".join(avm_bits) == "".join(our_bits))
            if (contiguous(avm_pos, a) and contiguous(our_pos, o) and
                    same_bits):
                regrouped += 1
                values += 1
                checked += max(len(avm_pos), len(our_pos))
                if verbose:
                    print("  note: frame %i bits %i-%i: avm reads %s, "
                          "av2obu reads %s" % (
                              frame, group["start"], group["end"],
                              [(a[p][0], a[p][3]) for p in avm_pos],
                              [(o[p][0], o[p][2]) for p in our_pos]))
            else:
                errors.append("frame %i bits %i-%i: MISMATCH span: avm %s, "
                              "av2obu %s" % (
                                  frame, group["start"], group["end"],
                                  [(p, a[p][0], a[p][3]) for p in avm_pos],
                                  [(p, o[p][0], o[p][2]) for p in our_pos]))
    for tu, pos, old, new in conflicts:
        if verbose:
            print("  note: frame %i bit %i: AVM reads %r, then %r" %
                  (tu, pos, old, new))
    if proc.returncode != 0:
        errors.append("av2obu exit code %i" % proc.returncode)
    status = "ok" if not errors else "FAILED"
    print("%s: %s (%i reads matched, %i values compared, %i spans read in "
          "different steps, %i framing reads not in the AVM trace)" % (
              path, status, checked, values, regrouped, ignored))
    for error in errors[:(None if verbose else 20)]:
        print("  " + error)
    if not verbose and len(errors) > 20:
        print("  ... %i more" % (len(errors) - 20))
    return not errors, checked, values


def main(argv):
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("--av2obu", default="../build/tools/av2obu",
                        help="av2obu tool binary")
    parser.add_argument("-v", "--verbose", action="store_true")
    parser.add_argument(
        "--ignore-obu-size-values", action="store_true",
        help="do not compare the num_bytes_in_obu values (for streams cut "
        "from the stream the trace comes from, with truncated OBUs)")
    parser.add_argument("streams", nargs="+")
    options = parser.parse_args(argv[1:])
    all_ok = True
    total_checked = 0
    total_values = 0
    for path in options.streams:
        ok, checked, values = check_stream(options.av2obu, path,
                                           options.verbose,
                                           options.ignore_obu_size_values)
        all_ok = all_ok and ok
        total_checked += checked
        total_values += values
    print("%i streams, %i reads matched, %i values compared: %s" % (
        len(options.streams), total_checked, total_values,
        "ok" if all_ok else "FAILED"))
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
