#!/usr/bin/env python3

# SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Small IVF and OBU helpers used to build and inspect the AV2 test media.

AV2 OBUs carry no size field: each OBU in an IVF frame (one temporal unit)
is preceded by its length, as a leb128() num_bytes_in_obu (Annex B,
"Length delimited bitstream format", of the AV2 v1.0.0 spec).

Subcommands:

  list <infile>
      Print the OBUs of each temporal unit (offset, length, obu_type,
      tlayer/mlayer/xlayer ids).

  to-obu <infile> <outfile>
      Write the temporal units of an IVF file back to back, as a length
      delimited bitstream (an Annex B ".obu" file).

  cut [--truncate=<n>] <infile> <outfile> <first> <count>
      Keep <count> temporal units starting at <first> (an IVF file). With
      --truncate, each tile group OBU keeps only the first <n> bytes of its
      payload (enough for the headers of a single tile frame), so the output
      is small, and not decodable.

  make-av2c <infile> <outfile>
      Write an av2C payload (OutOfBandAV2CodecConfigurationBox, without the
      box header, as defined in the AV2 ISOBMFF binding) with the sequence
      header OBUs of the first temporal unit as its configOBUs.

  add-metadata <infile> <outfile>
      Insert spec-built OBUs that avmenc does not write (Sections 5.12,
      5.15, and 5.17 of the AV2 spec) in the first 2 temporal units, where
      Section 7.3 places them: metadata OBUs (short and group, prefix and
      suffix, global and layer-specific, with timecode, decoded frame
      hash, temporal point info, user data unregistered, ITU-T T.35, scan
      type, banding hints, and HDR content light level and mastering
      display units, and a cancel), a buffer removal timing OBU, and a content interpretation
      OBU. They are built here, bit by bit.

  add-config <infile> <outfile>
      Insert spec-built configuration OBUs that avmenc does not write
      (Sections 5.6, 5.8 to 5.13, 5.16, and 5.17.9 of the AV2 spec) in the
      first 3 temporal units, where Section 7.3 places them: a multistream
      decoder operation OBU, a global and a local
      layer configuration record, operating point set, and atlas segment
      info (all 5 atlas modes, over the 3 temporal units), an operating
      point dependent buffer removal timing OBU, a quantizer matrix OBU
      (user defined and default matrices), padding OBUs, and an ICC
      profile metadata OBU. They are built here, bit by bit.

  extract-bits <infile> <frame> <obu> <start_bit> [<end_bit>]
      Print the bits [start_bit, end_bit) of an OBU (bit positions counted
      from the start of its num_bytes_in_obu), re-packed from bit 0 and
      padded with zeros, as a C
      byte array (8 bytes per line). This is how the unit test buffers
      that start in the middle of an OBU were taken from real streams.
"""

import struct
import sys

OBU_TYPE_NAMES = {
    1: "OBU_SEQUENCE_HEADER", 2: "OBU_TEMPORAL_DELIMITER",
    3: "OBU_MULTI_FRAME_HEADER", 4: "OBU_CLOSED_LOOP_KEY",
    5: "OBU_OPEN_LOOP_KEY", 6: "OBU_LEADING_TILE_GROUP",
    7: "OBU_REGULAR_TILE_GROUP", 8: "OBU_METADATA_SHORT",
    9: "OBU_METADATA_GROUP", 10: "OBU_SWITCH", 11: "OBU_LEADING_SEF",
    12: "OBU_REGULAR_SEF", 13: "OBU_LEADING_TIP", 14: "OBU_REGULAR_TIP",
    15: "OBU_BUFFER_REMOVAL_TIMING", 16: "OBU_LAYER_CONFIGURATION_RECORD",
    17: "OBU_ATLAS_SEGMENT", 18: "OBU_OPERATING_POINT_SET",
    19: "OBU_BRIDGE_FRAME", 20: "OBU_MSDO", 21: "OBU_RAS_FRAME",
    22: "OBU_QUANTIZATION_MATRIX", 23: "OBU_FILM_GRAIN",
    24: "OBU_CONTENT_INTERPRETATION", 25: "OBU_PADDING",
}

OBU_SEQUENCE_HEADER = 1
OBU_TEMPORAL_DELIMITER = 2
OBU_METADATA_SHORT = 8
OBU_METADATA_GROUP = 9
OBU_BUFFER_REMOVAL_TIMING = 15
OBU_LAYER_CONFIGURATION_RECORD = 16
OBU_ATLAS_SEGMENT = 17
OBU_OPERATING_POINT_SET = 18
OBU_MSDO = 20
OBU_QUANTIZATION_MATRIX = 22
OBU_CONTENT_INTERPRETATION = 24
OBU_PADDING = 25
GLOBAL_XLAYER_ID = 31


def read_ivf(data):
    header = data[:32]
    frames = []
    offset = 32
    while offset + 12 <= len(data):
        size, pts = struct.unpack("<IQ", data[offset:offset + 12])
        frames.append((pts, data[offset + 12:offset + 12 + size]))
        offset += 12 + size
    return header, frames


def write_ivf(header, frames):
    out = bytearray(header)
    struct.pack_into("<I", out, 24, len(frames))
    for pts, frame in frames:
        out += struct.pack("<IQ", len(frame), pts) + frame
    return bytes(out)


def read_leb128(data, offset):
    value = 0
    for i in range(8):
        byte = data[offset + i]
        value |= (byte & 0x7F) << (i * 7)
        if not byte & 0x80:
            return value, i + 1
    raise ValueError("invalid leb128")


def leb128(value):
    out = bytearray()
    while True:
        byte = value & 0x7F
        value >>= 7
        if value:
            out.append(byte | 0x80)
        else:
            out.append(byte)
            return bytes(out)


def leb128_padded(value, num_bytes):
    """leb128() of value in exactly num_bytes bytes (Section 4.11.6 allows
    leading zero continuation bytes)."""
    out = bytearray()
    for i in range(num_bytes):
        byte = value & 0x7F
        value >>= 7
        out.append(byte | (0x80 if i < num_bytes - 1 else 0))
    assert value == 0
    return bytes(out)


def split_obus(tu):
    """Return the list of (offset, length, obu_type, tlayer, mlayer, xlayer)
    of a temporal unit. offset and length include num_bytes_in_obu."""
    obus = []
    offset = 0
    while offset < len(tu):
        size, size_len = read_leb128(tu, offset)
        header = tu[offset + size_len]
        extension_flag = header >> 7
        obu_type = (header >> 2) & 0x1F
        tlayer = header & 0x3
        if extension_flag:
            ext = tu[offset + size_len + 1]
            mlayer, xlayer = ext >> 5, ext & 0x1F
        else:
            mlayer = 0
            xlayer = GLOBAL_XLAYER_ID if obu_type in (2, 20) else 0
        length = size_len + size
        obus.append((offset, length, obu_type, tlayer, mlayer, xlayer))
        offset += length
    return obus


class BitWriter:
    def __init__(self):
        self.bits = []

    def f(self, n, value):
        for i in range(n - 1, -1, -1):
            self.bits.append((value >> i) & 1)

    def uvlc(self, value):
        # Section 4.11.3: leadingZeros zeros, a one, then the low bits of
        # value + 1
        value += 1
        n = value.bit_length() - 1
        self.f(n, 0)
        self.f(n + 1, value)

    def rg(self, n, value):
        # Section 4.11.10: unary quotient, a zero, then n bits
        for _ in range(value >> n):
            self.bits.append(1)
        self.bits.append(0)
        self.f(n, value & ((1 << n) - 1))

    def svlc(self, value):
        # Section 4.11.4: uvlc() of 2 * value - 1 (positive) or -2 * value
        self.uvlc(2 * value - 1 if value > 0 else -2 * value)

    def leb128(self, value):
        for byte in leb128(value):
            self.f(8, byte)

    def byte_align(self):
        while len(self.bits) % 8:
            self.bits.append(0)

    def trailing_bits(self):
        # Section 5.2.3: trailing_one_bit, then zero bits up to alignment
        self.bits.append(1)
        self.byte_align()

    def to_bytes(self):
        out = bytearray()
        for i in range(0, len(self.bits), 8):
            byte = 0
            for bit in self.bits[i:i + 8]:
                byte = (byte << 1) | bit
            out.append(byte)
        return bytes(out)


def obu(obu_type, payload, tlayer=0, mlayer=None, xlayer=None):
    """An Annex B OBU: num_bytes_in_obu, obu_header(), payload."""
    if mlayer is None and xlayer is None:
        header = bytes([(obu_type << 2) | tlayer])
    else:
        header = bytes([0x80 | (obu_type << 2) | tlayer,
                        (mlayer << 5) | xlayer])
    return leb128(len(header) + len(payload)) + header + payload


# metadata units (Section 5.17), without their trailing bits
def unit_timecode(full):
    bw = BitWriter()
    # metadata_timecode() (Section 5.17.7)
    bw.f(5, 0 if full else 4)  # counting_type
    bw.f(1, 1 if full else 0)  # full_timestamp_flag
    bw.f(1, 0 if full else 1)  # discontinuity_flag
    bw.f(1, 0 if full else 1)  # cnt_dropped_flag
    bw.f(9, 7 if full else 300)  # n_frames
    if full:
        bw.f(6, 30)  # seconds_value
        bw.f(6, 5)  # minutes_value
        bw.f(5, 1)  # hours_value
        bw.f(5, 0)  # time_offset_length
    else:
        bw.f(1, 1)  # seconds_flag
        bw.f(6, 59)  # seconds_value
        bw.f(1, 1)  # minutes_flag
        bw.f(6, 0)  # minutes_value
        bw.f(1, 0)  # hours_flag
        bw.f(5, 10)  # time_offset_length
        bw.f(10, 513)  # time_offset_value
    bw.byte_align()
    return bw.to_bytes()


def unit_decoded_frame_hash(per_plane):
    bw = BitWriter()
    # metadata_decoded_frame_hash() (Section 5.17.12)
    bw.f(4, 0)  # hash_type (MD5)
    bw.f(1, per_plane)  # per_plane
    bw.f(1, 0)  # has_grain
    bw.f(1, 0)  # is_monochrome
    bw.f(1, 0)  # reserved
    for plane in range(3 if per_plane else 1):
        for i in range(16):
            bw.f(8, (0x10 * plane + 3 * i + 1) & 0xFF)  # plane/frame hash
    return bw.to_bytes()


def unit_temporal_point_info(time):
    bw = BitWriter()
    # metadata_temporal_point_info() (Section 5.17.11)
    bw.leb128(time)  # frame_presentation_time
    return bw.to_bytes()


def unit_user_data_unregistered():
    bw = BitWriter()
    # metadata_user_data_unregistered() (Section 5.17.13)
    for i in range(16):
        bw.f(8, 0xA0 + i)  # uuid_iso_iec_11578
    for byte in b"av2obu":
        bw.f(8, byte)  # user_data_payload_byte
    return bw.to_bytes()


def unit_itut_t35():
    bw = BitWriter()
    # metadata_itut_t35() (Section 5.17.4)
    bw.f(8, 0xB5)  # itu_t_t35_country_code (USA)
    for byte in (0x00, 0x3C, 0x00, 0x01, 0x04, 0x01):
        bw.f(8, byte)  # itu_t_t35_payload_bytes
    return bw.to_bytes()


def unit_banding_hints():
    bw = BitWriter()
    # metadata_banding_hints() (Section 5.17.8)
    bw.f(1, 1)  # coding_banding_present_flag
    bw.f(1, 0)  # source_banding_present_flag
    bw.f(1, 1)  # banding_hints_flag
    bw.f(1, 1)  # three_color_components_flag
    for plane in range(3):
        bw.f(1, 1 if plane != 1 else 0)  # banding_in_component_present_flag
        if plane != 1:
            bw.f(6, 12 + plane)  # max_band_width_minus_4
            bw.f(4, 3)  # max_band_step_minus_1
    bw.f(1, 1)  # band_units_information_present_flag
    bw.f(5, 1)  # num_band_units_rows_minus_1
    bw.f(5, 2)  # num_band_units_cols_minus_1
    bw.f(1, 1)  # varying_size_band_units_flag
    bw.f(3, 2)  # band_block_in_luma_samples
    for r in range(2):
        bw.f(5, 3 + r)  # vert_size_in_band_blocks_minus_1
    for c in range(3):
        bw.f(5, 2 + c)  # horz_size_in_band_blocks_minus_1
    for i in range(6):
        bw.f(1, i & 1)  # banding_in_band_unit_present_flag
    bw.byte_align()
    return bw.to_bytes()


def unit_scan_type():
    bw = BitWriter()
    # metadata_scan_type() (Section 5.17.10)
    bw.f(5, 3)  # mps_pic_struct_type
    bw.f(2, 1)  # mps_source_scan_type_idc
    bw.f(1, 0)  # mps_duplicate_flag
    return bw.to_bytes()


def unit_hdr_cll():
    bw = BitWriter()
    # metadata_hdr_cll() (Section 5.17.5)
    bw.f(16, 1000)  # max_cll
    bw.f(16, 400)  # max_fall
    return bw.to_bytes()


def unit_hdr_mdcv():
    bw = BitWriter()
    # metadata_hdr_mdcv() (Section 5.17.6)
    for x, y in ((34000, 16000), (13250, 34500), (7500, 3000)):
        bw.f(16, x)  # primary_chromaticity_x[i]
        bw.f(16, y)  # primary_chromaticity_y[i]
    bw.f(16, 15635)  # white_point_chromaticity_x
    bw.f(16, 16450)  # white_point_chromaticity_y
    bw.f(32, 10000000)  # luminance_max
    bw.f(32, 1)  # luminance_min
    return bw.to_bytes()


def metadata_short_obu(metadata_type, unit, cancel=0, xlayer=None,
                       suffix=0):
    # metadata_short_obu() (Section 5.17.2)
    bw = BitWriter()
    bw.f(1, suffix)  # metadata_is_suffix
    bw.f(3, 2)  # muh_layer_idc (LAYER_CURRENT)
    bw.f(1, cancel)  # muh_cancel_flag
    bw.f(3, 2)  # muh_persistence_idc (NO_PERSISTENCE)
    bw.leb128(metadata_type)  # metadata_type
    if not cancel:
        bw.bits += BitWriter_bits(unit)
    bw.trailing_bits()
    if xlayer is None:
        return obu(OBU_METADATA_SHORT, bw.to_bytes())
    return obu(OBU_METADATA_SHORT, bw.to_bytes(), 0, 0, xlayer)


def BitWriter_bits(data):
    bits = []
    for byte in data:
        for i in range(7, -1, -1):
            bits.append((byte >> i) & 1)
    return bits


def metadata_group_obu(units, xlayer, suffix):
    """units: list of (metadata_type, layer_idc, cancel, unit bytes, extra
    header bytes)."""
    # metadata_group_obu() (Section 5.17.3)
    bw = BitWriter()
    bw.f(1, suffix)  # metadata_is_suffix
    bw.f(2, 3)  # metadata_necessity_idc (MIXED)
    bw.f(5, 1)  # metadata_application_id (MOBILE_OR_TV)
    bw.leb128(len(units) - 1)  # metadata_unit_cnt_minus_1
    for metadata_type, layer_idc, cancel, unit, extra in units:
        bw.leb128(metadata_type)  # metadata_type
        header = BitWriter()
        if not cancel:
            header.leb128(len(unit))  # muh_payload_size
            header.f(3, layer_idc)  # muh_layer_idc
            header.f(3, 1)  # muh_persistence_idc (BASIC_PERSISTENCE)
            header.f(8, 5)  # muh_priority
            header.f(2, 0)  # muh_reserved_zero_2bits
            if layer_idc == 3:  # LAYER_VALUES
                if xlayer == GLOBAL_XLAYER_ID:
                    header.f(32, 0x3)  # muh_xlayer_map
                    header.f(8, 0x1)  # muh_mlayer_map (xlayer 0)
                    header.f(8, 0x3)  # muh_mlayer_map (xlayer 1)
                else:
                    header.f(8, 0x1)  # muh_mlayer_map
        for byte in extra:
            header.f(8, byte)  # muh_header_extension_byte
        bw.f(7, len(header.bits) // 8)  # muh_header_size
        bw.f(1, cancel)  # muh_cancel_flag
        bw.bits += header.bits
        if not cancel:
            bw.bits += BitWriter_bits(unit)
    bw.trailing_bits()
    if xlayer == GLOBAL_XLAYER_ID:
        return obu(OBU_METADATA_GROUP, bw.to_bytes(), 0, 0, GLOBAL_XLAYER_ID)
    return obu(OBU_METADATA_GROUP, bw.to_bytes())


def buffer_removal_timing_obu(ops_dependent):
    # buffer_removal_timing_obu() (Section 5.12)
    bw = BitWriter()
    bw.f(1, ops_dependent)  # br_ops_dependent_flag
    if ops_dependent:
        # the operating point set with ops_id 2 has 1 operating point
        bw.f(4, 2)  # br_ops_id
        bw.f(3, 1)  # br_ops_cnt[ br_ops_id ]
        bw.f(1, 1)  # br_decoder_model_present_op_flag[ 2 ][ 0 ]
        bw.rg(4, 37)  # br_time_op[ 2 ][ 0 ]
    else:
        bw.rg(4, 21)  # br_time
    bw.trailing_bits()
    return obu(OBU_BUFFER_REMOVAL_TIMING, bw.to_bytes())


def content_interpretation_obu():
    # content_interpretation_obu() (Section 5.15)
    bw = BitWriter()
    bw.f(2, 0)  # ci_scan_type_idc
    bw.f(1, 1)  # ci_color_description_present_flag
    bw.f(1, 1)  # ci_chroma_sample_position_present_flag
    bw.f(1, 1)  # ci_aspect_ratio_info_present_flag
    bw.f(1, 1)  # ci_timing_info_present_flag
    bw.f(2, 0)  # ci_reserved_2bit
    bw.rg(2, 0)  # ci_color_description_idc
    bw.f(8, 1)  # ci_color_primaries (BT.709)
    bw.f(8, 1)  # ci_transfer_characteristics (BT.709)
    bw.f(8, 1)  # ci_matrix_coefficients (BT.709)
    bw.f(1, 0)  # ci_full_range_flag
    bw.uvlc(0)  # ci_chroma_sample_position_top
    bw.uvlc(0)  # ci_chroma_sample_position_bottom
    bw.f(8, 255)  # ci_aspect_ratio_idc (explicit)
    bw.uvlc(16)  # ci_sar_width
    bw.uvlc(15)  # ci_sar_height
    # timing_info() (Section 5.4.12)
    bw.f(32, 1)  # num_units_in_display_tick
    bw.f(32, 30)  # time_scale
    bw.f(1, 1)  # equal_picture_interval
    bw.uvlc(0)  # num_ticks_per_picture_minus_1
    # is_extensible_obu(): obu_extension_flag, then trailing bits
    bw.f(1, 0)  # obu_extension_flag
    bw.trailing_bits()
    return obu(OBU_CONTENT_INTERPRETATION, bw.to_bytes())


def do_list(argv):
    _, frames = read_ivf(open(argv[0], "rb").read())
    for num, (pts, tu) in enumerate(frames):
        print("frame %i pts %i size %i" % (num, pts, len(tu)))
        for offset, length, obu_type, tl, ml, xl in split_obus(tu):
            print("  %6i %6i %2i %-32s t%i m%i x%i" % (
                offset, length, obu_type,
                OBU_TYPE_NAMES.get(obu_type, "OBU_RESERVED"), tl, ml, xl))


def do_to_obu(argv):
    infile, outfile = argv
    _, frames = read_ivf(open(infile, "rb").read())
    open(outfile, "wb").write(b"".join(tu for _, tu in frames))


TILE_GROUP_OBU_TYPES = (4, 5, 6, 7, 10, 21)


def truncate_tile_groups(tu, keep):
    out = bytearray()
    for offset, length, obu_type, _, _, _ in split_obus(tu):
        size, size_len = read_leb128(tu, offset)
        data = tu[offset + size_len:offset + length]
        if obu_type in TILE_GROUP_OBU_TYPES:
            header_len = 2 if data[0] & 0x80 else 1
            data = data[:header_len + keep]
        # keep the size of the num_bytes_in_obu field, so that the bit
        # offsets of the OBU contents do not change
        out += leb128_padded(len(data), size_len) + data
    return bytes(out)


def do_cut(argv):
    keep = None
    if argv[0].startswith("--truncate="):
        keep = int(argv[0].split("=", 1)[1])
        argv = argv[1:]
    infile, outfile, first, count = argv
    header, frames = read_ivf(open(infile, "rb").read())
    frames = frames[int(first):int(first) + int(count)]
    if keep is not None:
        frames = [(pts, truncate_tile_groups(tu, keep)) for pts, tu in frames]
    open(outfile, "wb").write(write_ivf(header, frames))


def do_make_av2c(argv):
    infile, outfile = argv
    _, frames = read_ivf(open(infile, "rb").read())
    tu = frames[0][1]
    config_obus = [tu[offset:offset + length]
                   for offset, length, obu_type, _, _, _ in split_obus(tu)
                   if obu_type == OBU_SEQUENCE_HEADER]
    # reserved1 (4 bits) = 0, version (4 bits) = 0,
    # config_obus_count_minus1 (8 bits), then the length delimited OBUs
    out = bytes([0x00, len(config_obus) - 1]) + b"".join(config_obus)
    open(outfile, "wb").write(out)


def do_add_metadata(argv):
    infile, outfile = argv
    header, frames = read_ivf(open(infile, "rb").read())
    # Section 7.3.7 ("Temporal unit") and 7.3.3 ("Coded output frame unit")
    # define where each OBU goes: global (GLOBAL_XLAYER_ID) prefix metadata
    # right after the temporal delimiter, the layer OBUs (content
    # interpretation, buffer removal timing, prefix metadata) after the
    # sequence header, and the suffix metadata after the frame.
    inserts = [
        {
            "global": [
                metadata_short_obu(1, unit_hdr_cll(), 0, GLOBAL_XLAYER_ID),
                metadata_short_obu(2, unit_hdr_mdcv(), 0, GLOBAL_XLAYER_ID),
                metadata_group_obu([
                    (3, 3, 0, unit_itut_t35(), b""),
                    (10, 1, 0, unit_user_data_unregistered(), b""),
                ], GLOBAL_XLAYER_ID, 0),
            ],
            "prefix": [
                content_interpretation_obu(),
                buffer_removal_timing_obu(0),
                metadata_short_obu(4, unit_timecode(True)),
                metadata_short_obu(3, unit_itut_t35()),
                metadata_short_obu(9, unit_temporal_point_info(1000)),
            ],
            "suffix": [
                metadata_group_obu([
                    (5, 2, 0, unit_decoded_frame_hash(1), b""),
                    (10, 3, 0, unit_user_data_unregistered(), b"\x55"),
                    (8, 0, 1, b"", b""),
                ], 0, 1),
            ],
        },
        {
            "global": [],
            "prefix": [
                metadata_short_obu(4, unit_timecode(False)),
                metadata_short_obu(5, b"", 1),
                metadata_short_obu(8, unit_scan_type()),
                metadata_short_obu(6, unit_banding_hints()),
            ],
            "suffix": [
                metadata_short_obu(5, unit_decoded_frame_hash(0), 0, None, 1),
            ],
        },
    ]
    out_frames = []
    for num, (pts, tu) in enumerate(frames):
        if num < len(inserts):
            obus = split_obus(tu)
            # after the temporal delimiter
            pos_global = obus[0][0] + obus[0][1]
            # after the sequence header (if any)
            pos_prefix = pos_global
            for offset, length, obu_type, _, _, _ in obus:
                if obu_type == OBU_SEQUENCE_HEADER:
                    pos_prefix = offset + length
            tu = (tu[:pos_global] + b"".join(inserts[num]["global"]) +
                  tu[pos_global:pos_prefix] +
                  b"".join(inserts[num]["prefix"]) + tu[pos_prefix:] +
                  b"".join(inserts[num]["suffix"]))
        out_frames.append((pts, tu))
    open(outfile, "wb").write(write_ivf(header, out_frames))


# configuration OBUs (Sections 5.6, 5.8 to 5.11, 5.13, and 5.16)
def extensible_trailer(bw):
    # is_extensible_obu(): obu_extension_flag, then trailing bits
    bw.f(1, 0)
    bw.trailing_bits()


def lcr_xlayer_info(bw, is_global, atlas_present, embedded):
    # lcr_xlayer_info( isGlobal, xId ) (Section 5.8.6)
    bw.f(1, 1)  # lcr_rep_info_present_flag
    bw.f(1, 1)  # lcr_xlayer_purpose_present_flag
    bw.f(1, 1)  # lcr_xlayer_color_info_present_flag
    bw.f(1, 1 if embedded else 0)  # lcr_embedded_layer_info_present_flag
    # lcr_rep_info() (Section 5.8.7)
    bw.uvlc(176)  # lcr_max_pic_width
    bw.uvlc(144)  # lcr_max_pic_height
    bw.f(1, 1)  # lcr_format_info_present_flag
    bw.f(1, 1)  # lcr_cropping_window_present_flag
    bw.uvlc(1)  # lcr_bit_depth_idc (8 bits)
    bw.uvlc(0)  # lcr_chroma_format_idc (4:2:0)
    for offset in (0, 2, 0, 4):
        bw.uvlc(offset)  # lcr_cropping_win_*_offset
    bw.f(7, 5)  # lcr_xlayer_purpose_id
    # lcr_xlayer_color_info() (Section 5.8.9)
    bw.rg(2, 0)  # layer_color_description_idc
    bw.f(8, 1)  # layer_color_primaries
    bw.f(8, 13)  # layer_transfer_characteristics
    bw.f(8, 1)  # layer_matrix_coefficients
    bw.f(1, 0)  # layer_full_range_flag
    bw.byte_align()
    if embedded:
        # lcr_embedded_layer_info() (Section 5.8.8): mlayer 0
        bw.f(8, 0x01)  # lcr_mlayer_map
        bw.f(4, 0x1)  # lcr_tlayer_map[ 0 ]
        if atlas_present:
            bw.f(8, 0)  # lcr_layer_atlas_segment_id
            bw.f(8, 1)  # lcr_priority_order
            bw.f(8, 0)  # lcr_rendering_method
        bw.f(8, 0)  # lcr_layer_type (texture)
        bw.f(8, 4)  # lcr_view_type (VIEW_EXPLICIT)
        bw.f(8, 3)  # lcr_view_id
        bw.f(1, 0)  # lcr_same_sh_max_resolution_flag
        bw.uvlc(176)  # lcr_max_expected_width
        bw.uvlc(144)  # lcr_max_expected_height
        bw.byte_align()
    elif is_global and atlas_present:
        bw.f(8, 0)  # lcr_xlayer_atlas_segment_id
        bw.f(8, 2)  # lcr_xlayer_priority_order
        bw.f(8, 1)  # lcr_xlayer_rendering_method


def global_lcr_obu():
    # layer_config_record_obu() with lcr_global_info() (Section 5.8.1)
    bw = BitWriter()
    bw.f(3, 1)  # lcr_global_config_record_id
    bw.f(31, 0x1)  # lcr_xlayer_map (xlayer 0)
    bw.f(1, 1)  # lcr_aggregate_info_present_flag
    bw.f(1, 1)  # lcr_seq_profile_tier_level_info_present_flag
    bw.f(1, 1)  # lcr_global_payload_present_flag
    bw.f(1, 0)  # lcr_dependent_xlayers_flag
    bw.f(1, 1)  # lcr_global_atlas_id_present_flag
    bw.f(7, 0)  # lcr_global_purpose_id
    bw.f(1, 0)  # lcr_doh_constraint_flag
    bw.f(1, 0)  # lcr_enforce_tile_alignment_flag
    bw.f(3, 0)  # lcr_global_atlas_id
    bw.f(5, 0)  # lcr_global_reserved_zero_5bits
    # lcr_aggregate_info() (Section 5.8.3)
    bw.f(6, 0)  # lcr_config_idc
    bw.f(5, 1)  # lcr_aggregate_level_idx
    bw.f(1, 0)  # lcr_max_tier_flag
    bw.f(4, 0)  # lcr_max_interop
    # lcr_seq_profile_tier_level_info( 0 ) (Section 5.8.4)
    bw.f(5, 0)  # lcr_seq_profile_idc
    bw.f(5, 0)  # lcr_max_level_idx
    bw.f(1, 0)  # lcr_tier_flag
    bw.f(3, 1)  # lcr_max_mlayer_count
    bw.f(2, 0)  # lsptli_reserved_2bits
    # lcr_data_size[ 0 ] and lcr_global_payload( 0, sz ) (Section 5.8.5),
    # with 2 bytes of lcr_remaining_payload_bit
    payload = BitWriter()
    lcr_xlayer_info(payload, 1, 1, False)
    payload.byte_align()
    payload_bytes = payload.to_bytes() + b"\x00\x00"
    bw.leb128(len(payload_bytes))
    for byte in payload_bytes:
        bw.f(8, byte)
    extensible_trailer(bw)
    return obu(OBU_LAYER_CONFIGURATION_RECORD, bw.to_bytes(), 0, 0,
               GLOBAL_XLAYER_ID)


def local_lcr_obu():
    # layer_config_record_obu() with lcr_local_info( 0 ) (Section 5.8.2)
    bw = BitWriter()
    bw.f(3, 1)  # lcr_global_id
    bw.f(3, 1)  # lcr_local_id
    bw.f(1, 1)  # lcr_profile_tier_level_info_present_flag
    bw.f(1, 1)  # lcr_local_atlas_id_present_flag
    # lcr_seq_profile_tier_level_info( 0 )
    bw.f(5, 0)
    bw.f(5, 0)
    bw.f(1, 0)
    bw.f(3, 1)
    bw.f(2, 0)
    bw.f(3, 0)  # lcr_local_atlas_id
    bw.f(5, 0)  # lcr_local_reserved_zero_5bits
    lcr_xlayer_info(bw, 0, 1, True)
    extensible_trailer(bw)
    return obu(OBU_LAYER_CONFIGURATION_RECORD, bw.to_bytes())


def ops_ptl(bw):
    # ops_seq_profile_tier_level_info() (Section 5.11.2)
    bw.f(5, 0)  # ops_seq_profile_idc
    bw.f(5, 0)  # ops_level_idx
    bw.f(1, 0)  # ops_tier_flag
    bw.f(3, 1)  # ops_mlayer_count
    bw.f(2, 0)  # ops_ptl_reserved_2bits


def ops_mlayer_info(bw):
    # ops_mlayer_info() (Section 5.11.5): mlayer 0, tlayer 0
    bw.f(8, 0x01)  # ops_mlayer_map
    bw.f(4, 0x1)  # ops_tlayer_map[ 0 ]


def ops_obu(is_global, ops_id):
    # operating_point_set_obu() (Section 5.10)
    bw = BitWriter()
    bw.f(1, 0)  # ops_reset_flag
    bw.f(4, ops_id)  # ops_id
    bw.f(3, 2 if is_global else 1)  # ops_cnt
    bw.f(4, 1)  # ops_priority
    bw.f(7, 2)  # ops_intent
    bw.f(1, 1)  # ops_intent_present_flag
    bw.f(1, 1)  # ops_ptl_present_flag
    bw.f(1, 1)  # ops_color_info_present_flag
    bw.f(2, 2 if is_global else 0)  # ops_mlayer_info_idc (or reserved)
    for i in range(2 if is_global else 1):
        # operating_point_payload( xId, opsID, i ) (Section 5.11)
        op = BitWriter()
        op.f(7, 3)  # ops_op_intent
        if is_global:
            # ops_aggregate_info() (Section 5.11.1)
            op.f(6, 0)
            op.f(5, 1)
            op.f(1, 0)
            op.f(4, 0)
        else:
            ops_ptl(op)
        # ops_color_info() (Section 5.11.4)
        op.rg(2, 1)  # ops_color_description_idc
        op.f(1, 1)  # ops_full_range_flag
        op.f(1, 1)  # ops_decoder_model_info_for_this_op_present_flag
        # ops_decoder_model_info() (Section 5.11.3)
        op.uvlc(10)  # ops_decoder_buffer_delay
        op.uvlc(20)  # ops_encoder_buffer_delay
        op.f(1, 0)  # ops_low_delay_mode_flag
        op.f(1, 1)  # ops_initial_display_delay_present_flag
        op.f(4, 3)  # ops_initial_display_delay_minus_1
        if is_global:
            op.f(31, 0x1)  # ops_xlayer_map (xlayer 0)
            ops_ptl(op)
            # ops_mlayer_info_idc 2
            op.f(1, 1 - i)  # ops_mlayer_explicit_info_flag
            if i == 0:
                ops_mlayer_info(op)
            else:
                op.f(4, ops_id)  # ops_embedded_ops_id
                op.f(3, 0)  # ops_embedded_op_index
        else:
            ops_mlayer_info(op)
        op.byte_align()
        data = op.to_bytes()
        bw.leb128(len(data))  # ops_data_size
        for byte in data:
            bw.f(8, byte)
    extensible_trailer(bw)
    if is_global:
        return obu(OBU_OPERATING_POINT_SET, bw.to_bytes(), 0, 0,
                   GLOBAL_XLAYER_ID)
    return obu(OBU_OPERATING_POINT_SET, bw.to_bytes())


def atlas_obu(mode, is_global):
    # atlas_segment_info_obu() (Section 5.9)
    bw = BitWriter()
    bw.f(3, 0)  # atlas_segment_id
    bw.uvlc(mode)  # ats_atlas_segment_mode_idc
    if mode == 0:
        # ENHANCED_ATLAS: ats_region_info() (Section 5.9.2.1), with uniform
        # spacing, and ats_region_to_segment_mapping() (Section 5.9.2.2)
        bw.uvlc(1)  # ats_num_region_columns_minus_1
        bw.uvlc(0)  # ats_num_region_rows_minus_1
        bw.f(1, 1)  # ats_uniform_spacing_flag
        bw.uvlc(87)  # ats_region_width_minus_1
        bw.uvlc(143)  # ats_region_height_minus_1
        bw.f(1, 1)  # ats_single_region_per_atlas_segment_flag
        num_segments = 2
    elif mode == 1:
        # BASIC_ATLAS: ats_basic_info() (Section 5.9.5)
        bw.f(1, 1)  # ats_stream_id_present
        bw.uvlc(176)  # ats_width
        bw.uvlc(144)  # ats_height
        bw.uvlc(0)  # ats_num_atlas_segments_minus_1
        bw.f(5, 0)  # ats_input_stream_id
        for value in (0, 0, 176, 144):
            bw.uvlc(value)
        num_segments = 1
    elif mode == 2:
        # SINGLE_ATLAS
        bw.uvlc(175)  # ats_nominal_width_minus_1
        bw.uvlc(143)  # ats_nominal_height_minus_1
        num_segments = 1
    else:
        # MULTISTREAM_ATLAS (3) and MULTISTREAM_ALPHA_ATLAS (4):
        # ats_multistream_info() (Section 5.9.3) and
        # ats_multistream_with_alpha_info() (Section 5.9.4)
        bw.uvlc(352)  # ats_msi_width
        bw.uvlc(144)  # ats_msi_height
        bw.uvlc(1)  # ats_msi_num_atlas_segments_minus_1
        if mode == 4:
            bw.f(1, 1)  # ats_msi_alpha_segments_present_flag
        bw.f(1, 1)  # ats_msi_background_info_present_flag
        bw.f(8, 16)
        bw.f(8, 128)
        bw.f(8, 128)
        for i in range(2):
            bw.f(5, i)  # ats_msi_input_stream_id
            for value in (176 * i, 0, 176, 144):
                bw.uvlc(value)
            if mode == 4 and i != 1:
                bw.f(1, 0)  # ats_msi_alpha_segment_flag
        num_segments = 2
    # ats_label_segment_info() (Section 5.9.1)
    bw.f(1, 1)  # ats_signaled_atlas_segment_ids_flag
    for i in range(num_segments):
        bw.f(8, 10 + i)  # ats_atlas_segment_id
    extensible_trailer(bw)
    if is_global:
        return obu(OBU_ATLAS_SEGMENT, bw.to_bytes(), 0, 0, GLOBAL_XLAYER_ID)
    return obu(OBU_ATLAS_SEGMENT, bw.to_bytes())


def msdo_obu():
    # multistream_decoder_operation_obu() (Section 5.6)
    bw = BitWriter()
    bw.f(3, 0)  # num_streams_minus_2
    bw.f(5, 0)  # multistream_profile_idc
    bw.f(5, 1)  # multistream_level_idx
    bw.f(1, 0)  # multistream_tier
    bw.f(1, 0)  # multistream_even_allocation_flag
    bw.f(3, 1)  # multistream_large_picture_idc
    for i in range(2):
        bw.f(5, i)  # sub_xlayer_id
        bw.f(5, 0)  # sub_stream_max_profile
        bw.f(5, 0)  # sub_stream_max_level
        bw.f(1, 0)  # sub_stream_max_tier
    bw.f(1, 1)  # multistream_doh_constraint_flag
    bw.trailing_bits()
    return obu(OBU_MSDO, bw.to_bytes(), 0, 0, GLOBAL_XLAYER_ID)


def qm_scan_2d(w, h):
    # get_scan( txSz, TX_CLASS_2D ) (Section 5.20.7.30)
    out = []
    x = y = 0
    for _ in range(w * h):
        out.append(y * w + x)
        x += 1
        y -= 1
        if y < 0 or x >= w:
            x += 1
            s = min(x, h - 1 - y)
            x -= s
            y += s
    return out


def user_defined_qm(bw, t, plane, mode):
    """user_defined_qm( level, t, plane ) (Section 5.4.11). mode: "copy"
    (from the previous plane), "transpose" (t = 2), "symmetric" (t = 0), or
    "coded" (with a quant2 == 0 repeat after a few deltas)."""
    w, h = ((8, 8), (8, 4), (4, 8))[t]
    if plane > 0:
        bw.f(1, 1 if mode == "copy" else 0)  # qm_copy_from_previous_plane
        if mode == "copy":
            return
    if t == 0:
        bw.f(1, 1 if mode == "symmetric" else 0)  # qm_8x8_is_symmetric
    elif t == 2:
        bw.f(1, 1 if mode == "transpose" else 0)  # qm_4x8_is_transpose_of_8x4
        if mode == "transpose":
            return
    quant = 32
    for c, pos in enumerate(qm_scan_2d(w, h)):
        row, col = pos // w, pos % w
        if mode == "symmetric" and col > row:
            continue
        if mode == "coded" and c == 12:
            # quant2 == 0: repeat quant for the remaining coefficients
            bw.svlc(-quant)
            break
        delta = 1 if c % 3 else -1
        bw.svlc(delta)  # quant_delta
        quant = (quant + delta) & 255


def qm_obu():
    # quantizer_matrix_obu() (Section 5.13): level 0 with user defined
    # matrices, level 3 with the default ones
    bw = BitWriter()
    bw.f(15, (1 << 0) | (1 << 3))  # qm_bit_map
    bw.f(1, 1)  # qm_chroma_info_present_flag
    # level 0
    bw.f(1, 0)  # qm_is_default_flag
    modes = (("symmetric", "copy", "coded"),
             ("coded", "copy", "coded"),
             ("transpose", "coded", "copy"))
    for t in range(3):
        for plane in range(3):
            user_defined_qm(bw, t, plane, modes[t][plane])
    # level 3
    bw.f(1, 1)  # qm_is_default_flag
    bw.trailing_bits()
    return obu(OBU_QUANTIZATION_MATRIX, bw.to_bytes())


def padding_obu(length):
    # padding_obu() (Section 5.16): obu_padding_byte, then trailing bits
    return obu(OBU_PADDING, bytes([0xA5] * length) + b"\x80")


def unit_icc_profile():
    # metadata_icc_profile() (Section 5.17.9): a 128-byte header-sized blob
    return bytes(range(128))


def do_add_config(argv):
    infile, outfile = argv
    header, frames = read_ivf(open(infile, "rb").read())
    # Section 7.3.7 ("Temporal unit"): TD, MSDO, the global LCR, OPS, and
    # atlas, then (per extended layer) the local LCR, OPS, and atlas, the
    # sequence header, and the frame units (with their BRT, QM, and
    # metadata OBUs before the frame)
    inserts = [
        {
            "global": [msdo_obu(), global_lcr_obu(), ops_obu(True, 1),
                       atlas_obu(3, True)],
            "layer": [local_lcr_obu(), ops_obu(False, 2),
                      atlas_obu(0, False)],
            "frame": [buffer_removal_timing_obu(True), qm_obu(),
                      metadata_short_obu(7, unit_icc_profile()),
                      padding_obu(3)],
        },
        {
            "global": [atlas_obu(4, True)],
            "layer": [atlas_obu(1, False)],
            "frame": [padding_obu(0)],
        },
        {
            "global": [],
            "layer": [atlas_obu(2, False)],
            "frame": [],
        },
    ]
    out_frames = []
    for num, (pts, tu) in enumerate(frames):
        if num < len(inserts):
            obus = split_obus(tu)
            # after the temporal delimiter
            pos_global = obus[0][0] + obus[0][1]
            # the layer OBUs go before the sequence header (if any), and
            # the frame unit OBUs after it
            pos_layer = pos_global
            pos_frame = pos_global
            for offset, length, obu_type, _, _, _ in obus:
                if obu_type == OBU_SEQUENCE_HEADER:
                    pos_layer = offset
                    pos_frame = offset + length
            tu = (tu[:pos_global] + b"".join(inserts[num]["global"]) +
                  tu[pos_global:pos_layer] + b"".join(inserts[num]["layer"]) +
                  tu[pos_layer:pos_frame] + b"".join(inserts[num]["frame"]) +
                  tu[pos_frame:])
        out_frames.append((pts, tu))
    open(outfile, "wb").write(write_ivf(header, out_frames))


def do_extract_bits(argv):
    infile, frame_num, obu_num, start_bit = argv[:4]
    _, frames = read_ivf(open(infile, "rb").read())
    tu = frames[int(frame_num)][1]
    offset, length = split_obus(tu)[int(obu_num)][:2]
    data = tu[offset:offset + length]
    end_bit = int(argv[4]) if len(argv) > 4 else 8 * len(data)
    bits = []
    for pos in range(int(start_bit), end_bit):
        bits.append((data[pos // 8] >> (7 - (pos % 8))) & 1)
    bw = BitWriter()
    bw.bits = bits + [0] * ((8 - len(bits) % 8) % 8)
    out = bw.to_bytes()
    print("// %i bits" % len(bits))
    for i in range(0, len(out), 8):
        line = ", ".join("0x%02x" % b for b in out[i:i + 8])
        print(line + ("," if i + 8 < len(out) else ""))


def main(argv):
    commands = {
        "list": (do_list, 1),
        "to-obu": (do_to_obu, 2),
        "cut": (do_cut, 4),
        "make-av2c": (do_make_av2c, 2),
        "add-metadata": (do_add_metadata, 2),
        "add-config": (do_add_config, 2),
        "extract-bits": (do_extract_bits, 4),
    }
    if len(argv) < 2 or argv[1] not in commands:
        print(__doc__)
        return 1
    func, nargs = commands[argv[1]]
    if len(argv) - 2 < nargs:
        print(__doc__)
        return 1
    func(argv[2:])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
