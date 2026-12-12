---
type: readme
title: "av2obu test media"
description: "Small AV2 test streams used by the av2obu unit tests, the
  fuzzing corpus, and the AVM trace checker, and how to regenerate them."
tags: [av2, test-media]
author: "Chema Gonzalez"
generated_by: "Metamate"
date: "2026-12-11"
---


# Summary

Tiny AV2 streams (up to 10 frames of 176x144 `testsrc`, all under 11 KB)
used to get the byte buffers in the unit tests, and to cross-check the
parser against the AVM decoder. Run `make` to regenerate them. It needs
avmenc (the AVM encoder, research-v15.0.0 build), and ffmpeg (only to
generate the `testsrc` Y4M input). The cut of the AVM-encoded specimen
needs `tears_400_avm.ivf` and `tears_400_avm.mp4` (set `TEARS` and
`TEARS_MP4`).


# 1. Streams

| File                    | Source            | Contents                                                                |
|-------------------------|-------------------|-------------------------------------------------------------------------|
| `av2.420.8bit.ivf`      | avmenc            | 8-bit 4:2:0 (the base stream)                                           |
| `av2.420.10bit.ivf`     | avmenc            | 10-bit 4:2:0                                                            |
| `av2.444.8bit.ivf`      | avmenc            | 8-bit 4:4:4                                                             |
| `av2.422.8bit.ivf`      | avmenc            | 8-bit 4:2:2                                                             |
| `av2.mono.ivf`          | avmenc            | monochrome                                                              |
| `av2.still.ivf`         | avmenc            | a single frame, `single_picture_header_flag`                            |
| `av2.still.full.ivf`    | avmenc            | a single frame, full sequence header                                    |
| `av2.tiles.ivf`         | avmenc            | 2x2 tiles in 2 tile groups                                              |
| `av2.errres.ivf`        | avmenc            | error resilient: switch frames (`OBU_SWITCH`)                           |
| `av2.sframe.ivf`        | avmenc            | a switch frame                                                          |
| `av2.ras.ivf`           | avmenc            | a random access switch frame (`OBU_RAS_FRAME`)                          |
| `av2.fwdkf.ivf`         | avmenc            | an open loop key frame, leading tile group and TIP frames               |
| `av2.sef.ivf`           | avmenc            | show existing frames (`OBU_REGULAR_SEF`)                                |
| `av2.bridge.ivf`        | avmenc            | a bridge frame (`OBU_BRIDGE_FRAME`)                                     |
| `av2.explicit.ivf`      | avmenc            | explicit reference frame map                                            |
| `av2.dpb.ivf`           | avmenc            | explicit reference frame map with a 4-slot DPB                          |
| `av2.crop.ivf`          | avmenc            | sequence cropping window                                                |
| `av2.resize.ivf`        | avmenc            | `frame_size_override_flag`, `frame_size_with_refs()`                    |
| `av2.sb256.ivf`         | avmenc            | 256x256 superblocks                                                     |
| `av2.lossless.ivf`      | avmenc            | coded lossless                                                          |
| `av2.aq.ivf`            | avmenc            | `segmentation_params()`                                                 |
| `av2.screen.ivf`        | avmenc            | screen content tools, intra block copy                                  |
| `av2.lr.ivf`            | avmenc            | loop restoration, GDF                                                   |
| `av2.qm.ivf`            | avmenc            | quantizer matrices, parity hiding                                       |
| `av2.deltaq.ivf`        | avmenc            | `delta_q_params()`                                                      |
| `av2.opfl.ivf`          | avmenc            | `frame_opfl_refine_type()`                                              |
| `av2.gm.ivf`            | avmenc            | `global_motion_params()`                                                |
| `av2.bru.ivf`           | avmenc            | backward reference update: `use_bru`, `bru_inactive`, `bru_tile_active` |
| `av2.filmgrain.ivf`     | avmenc            | film grain OBU and `film_grain_config()`                                |
| `av2.mfh.ivf`           | avmenc            | multi frame header OBU                                                  |
| `av2.lcr.ivf`           | avmenc            | layer configuration record, operating point set, atlas segment info     |
| `av2.ops.ivf`           | avmenc            | 2 operating point sets                                                  |
| `av2.timing.ivf`        | avmenc            | content interpretation OBU with timing info                             |
| `av2.color.ivf`         | avmenc            | content interpretation OBU with color description                       |
| `av2.banding.ivf`       | avmenc            | scan type metadata in group metadata OBUs                               |
| `av2.banding.short.ivf` | avmenc            | scan type metadata in short metadata OBUs                               |
| `av2.hash.ivf`          | avmenc            | decoded frame hash metadata                                             |
| `av2.metadata.ivf`      | ivf_utils.py      | all the metadata types, content interpretation, buffer removal timing   |
| `av2.config.ivf`        | ivf_utils.py      | MSDO, global and local LCR/OPS, all atlas modes, BRT, QM, padding, ICC  |
| `av2.tears.ivf`         | tears_400_avm.ivf | the first 8 temporal units, tile groups truncated to 64 payload bytes   |
| `av2.420.8bit.obu`      | ivf_utils.py      | `av2.420.8bit.ivf` in the length delimited format (Annex B)             |
| `av2.420.8bit.av2c`     | ivf_utils.py      | `av2C` payload with the sequence header of `av2.420.8bit.ivf`           |
| `av2.tears.av2c`        | tears_400_avm.mp4 | the `av2C` payload of the specimen MP4 file (extract_box.py)            |

The streams marked ivf_utils.py are built from the base stream by
inserting OBUs that avmenc does not write, built bit by bit from the spec
syntax, at the positions Section 7.3 of the AV2 spec gives them (e.g. the
global extended layer OBUs right after the temporal delimiter, and the
suffix metadata after the frame). The AVM decoder decodes all of them.
`av2.config.ivf` announces 2 streams in its MSDO OBU, but carries one.

`av2.tears.ivf` is not decodable (its tile data is truncated). Each
truncated OBU keeps the size of its `num_bytes_in_obu` field, so the bit
offsets of its headers are the ones of the original file, and its trace is
taken from the original file.


# 2. Traces

Each `.avmtrace` file is the trace of the instrumented AVM decoder for a
stream (`make avmdec-trace` builds the decoder from an AVM checkout,
`AVM_SRC`, with `avm_rb_trace.patch`, in `AVM_TRACE_DIR`). Each line is one
read: `tu,bit_offset,num_bits,value,kind,file:line`, where `tu` is the IVF
frame, and `bit_offset` is relative to its start.

`make check` runs `check_trace.py` on every stream: it compares the reads
of `av2obu --dump-reads` with the trace, field by field, both ways (see
the script documentation).


# 3. Tools

* `ivf_utils.py`: list the OBUs of an IVF file, convert it to the length
  delimited format, cut it, build an `av2C` payload, insert spec-built
  OBUs, and extract bit ranges as C arrays for the unit tests.
* `extract_box.py`: extract an ISOBMFF box payload (e.g. `av2C`) from an
  MP4 file.
* `check_trace.py`: the AVM trace checker.
* `avm_rb_trace.patch`: the AVM decoder instrumentation.
