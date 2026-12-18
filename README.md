# av2obu: A Library and Tool to Parse AV2 OBUs

# Summary

av2obu is an AV2 OBU (Open Bitstream Unit) parser. It is a C++ library plus
a CLI tool that accepts an AV2 stream and dumps the contents of the parsed
OBUs. It follows the design of [h264nal](https://github.com/chemag/h264nal),
[h265nal](https://github.com/chemag/h265nal), and its sibling av1obu: one
parser class per syntax structure, immutable parsed states, optional
`fdump()` text output, unit tests built from real encodes, and fuzzers
auto-generated from the unit tests.

The parser follows the AV2 Bitstream and Decoding Process Specification
v1.0.0 (<https://av2.aomedia.org/v1.0.0/index.html>), and the AV2 ISOBMFF
binding (AOMediaCodec/av2-isobmff) for the `av2C` box. Code comments cite
the spec sections. The reference implementation used for validation is AVM
(the AV2 reference software): its decoder, instrumented to log every
header syntax element it reads, is the field-by-field reference of the
media checker (Section 5).

Similar projects include [h264nal](https://github.com/chemag/h264nal),
[h265nal](https://github.com/chemag/h265nal),
[h266nal](https://github.com/chemag/h266nal),
[vp9hdr](https://github.com/chemag/vp9hdr), and
[av1obu](https://github.com/chemag/av1obu).


# 1. Supported Syntax

| Syntax structure                                           | Spec section         | Status                | Validation          |
|------------------------------------------------------------|----------------------|-----------------------|---------------------|
| `open_bitstream_unit()`, trailing bits, extension flag     | 5.2.1, 5.2.3         | full                  | AVM trace           |
| `obu_header()`                                             | 5.2.2                | full                  | AVM trace           |
| length delimited bitstream (`num_bytes_in_obu`)            | Annex B              | full                  | AVM trace           |
| `sequence_header_obu()` and its configs                    | 5.4.1 to 5.4.10      | full                  | AVM trace           |
| `timing_info()`, `seq_decoder_model_info()`                | 5.4.12, 5.4.13       | full                  | AVM trace (timing)  |
| `user_defined_qm()`                                        | 5.4.11               | full                  | AVM trace           |
| `temporal_delimiter_obu()`                                 | 5.5                  | full                  | AVM trace           |
| `multistream_decoder_operation_obu()`                      | 5.6                  | full                  | AVM trace           |
| `multi_frame_header_obu()`                                 | 5.7                  | full                  | AVM trace           |
| `layer_config_record_obu()` (global and local)             | 5.8                  | full                  | AVM trace           |
| `atlas_segment_info_obu()` (all 5 modes)                   | 5.9                  | full                  | AVM trace           |
| `operating_point_set_obu()` (global and local)             | 5.10, 5.11           | full                  | AVM trace           |
| `buffer_removal_timing_obu()`                              | 5.12                 | full                  | AVM trace           |
| `quantizer_matrix_obu()`                                   | 5.13                 | full                  | AVM trace           |
| `film_grain_obu()`, `film_grain_model()`                   | 5.14, 5.18.10.2      | full                  | AVM trace           |
| `content_interpretation_obu()`                             | 5.15                 | full                  | AVM trace           |
| `padding_obu()`                                            | 5.16                 | full                  | unit test           |
| `metadata_short_obu()`, `metadata_group_obu()`             | 5.17.1 to 5.17.3     | full                  | AVM trace           |
| metadata: timecode, decoded frame hash, scan type, TPI     | 5.17.7 to 5.17.12    | full                  | AVM trace           |
| metadata: ITU-T T.35, HDR CLL/MDCV, banding, ICC, UDU      | 5.17.4 to 5.17.13    | full                  | AVM span, unit test |
| `frame_header()`, `frame_header_info()`                    | 5.18.1, 5.18.2       | full                  | AVM trace           |
| frame size, screen content, intra block copy params        | 5.18.3, 5.18.4       | full                  | AVM trace           |
| `deblocking_filter_params()`, `quantization_params()`      | 5.18.5, 5.18.6       | full                  | AVM trace           |
| `segmentation_params()`, `tile_info()`, `delta_q_params()` | 5.18.7.1 to 5.18.7.8 | full                  | AVM trace           |
| `gdf_params()`, `cdef_params()`                            | 5.18.7.9, 5.18.7.10  | full                  | AVM trace           |
| `lr_params()`                                              | 5.18.7.11            | full (see below)      | AVM trace           |
| `ccso_params()`                                            | 5.18.7.12            | full                  | AVM trace           |
| `read_tx_mode()` to `skip_mode_params()`                   | 5.18.8               | full                  | AVM trace           |
| `global_motion_params()`                                   | 5.18.9               | full                  | AVM trace           |
| `film_grain_config()`                                      | 5.18.10.1            | full                  | AVM trace           |
| `tile_group_obu()`                                         | 5.19                 | header and tile sizes | AVM trace           |
| `OutOfBandAV2CodecConfigurationBox` (`av2C`)               | av2-isobmff          | full                  | unit test           |

The frame headers of every frame OBU type are parsed: closed loop key, open
loop key, leading and regular tile groups, switch, RAS, leading and regular
show existing frames, leading and regular TIP frames, and bridge frames.

The frame header parsing keeps the state that the frame headers depend on
in `Av2BitstreamParserState`, with one context per extended layer
(Section 7.6): the sequence headers (by `seq_header_id`), the multi frame
headers (by `mfhId`), and the reference frame slots (Section 7.23: order
hints, frame sizes, frame types, layer ids, base quantizer, the global
motion, loop restoration, and CCSO params a later frame can reuse, and the
long term ids), plus the open loop key frame state. The reference frame
selection (`get_ref_frames()`, Section 7.7), the past and future reference
lists (Section 7.8), the display order hint derivation, and the primary
reference frame choice are implemented, since the frame header syntax
depends on them.

Not parsed: the tile data (`decode_tile()`, entropy coded), and the payload
bytes that the spec leaves opaque (the ITU-T T.35 and ICC profile payloads,
and the user data unregistered payload bytes, which are kept as bytes). The
frame level non separable Wiener filters (`read_wienerns_filter()` with
`readFrameFilters` equal to 1) are parsed, including the reference filter
search, but no available AVM encoder setting writes them, so they have no
AVM trace (spec walkthrough only).

Input formats:

* IVF files (detected by their "DKIF" signature). An AV2 IVF frame holds
  one or more temporal units.
* The length delimited bitstream format (Annex B of the AV2 spec): a
  sequence of OBUs, each preceded by its `leb128()` `num_bytes_in_obu`.
  AV2 OBUs have no size field. This is the format of an MP4 sample, of the
  `av2C` config OBUs, and of `avmenc --obu` output.
* `av2C` box payloads (without the box header), via `--av2c-file`.


# 2. Build Instructions

Build with cmake:

```
$ cd av2obu
$ mkdir build
$ cd build
$ cmake ..
$ make
```

Some cmake options:

* `-DCMAKE_BUILD_TYPE=Debug`: strict warnings, with `-Werror`.
* `-DBUILD_AV2_TESTS=OFF`: do not build the unit tests.
* `-DBUILD_CLANG_FUZZER=ON`: build the fuzzers (requires clang).

`make check-debug` (in the top directory) builds in Debug mode with both gcc
and clang, and runs the unit tests.

The unit tests need gtest and gmock (`gtest-devel` and `gmock-devel` in
Fedora, `libgtest-dev` and `libgmock-dev` in Debian/Ubuntu).


# 3. Usage

```
$ ./tools/av2obu ../media/av2.420.8bit.ivf --no-as-one-line
ivf_header {
  signature: DKIF
  ...
}
frame { frame_num: 0 pts: 0 size: 2047 }
obu {
  num_bytes_in_obu: 1
  obu_header {
    obu_header_extension_flag: 0
    obu_type: 2
    ...
```

Some options:

* `--no-as-one-line`: one field per line (the default is one OBU per line).
* `--add-offset`, `--add-length`, `--add-parsed-length`: add OBU offsets
  (file offsets) and lengths.
* `--dump-length`: dump one CSV line per OBU, including the frame type,
  `show_existing_frame`, the immediate and implicit output flags, the order
  hint, the frame size, and `refresh_frame_flags` of the OBUs that carry a
  frame header.
* `--dump-reads`: dump one CSV line per syntax element read (the frame
  number, the bit offset in the frame, the number of bits, the value, and
  the descriptor). This is what the media checker compares with the AVM
  decoder trace.
* `--av2c-file <file>`: parse an `av2C` payload first. Its sequence header
  is used to parse the frame headers of a stream that has none.
* `--ivf`, `--obu`: force the input format.
* `--version`: print the version.

The exit code is 0 if every OBU was parsed, 1 if any OBU (or trailing data)
could not be parsed, and 2 if the stream uses syntax that the parser does
not support yet.


# 4. Library Usage

There are 3 integration levels, like in h264nal:

* `Av2BitstreamParser::ParseBitstream()` and
  `Av2BitstreamParser::ParseIvfBitstream()`: parse a full length delimited
  bitstream or IVF file.
* `Av2ObuParser::ParseObu()`: parse a single OBU (without its
  `num_bytes_in_obu`).
* `Av2ConfigurationBoxParser::ParseConfigurationBox()`: parse an `av2C`
  payload.

An `Av2BitstreamParserState` keeps the sequence headers, the multi frame
headers, and the reference frame state across calls, so that frame headers
(and tile groups) can be parsed.

```
av2obu::Av2BitstreamParserState state;
av2obu::ParsingOptions parsing_options;
auto av2c = av2obu::Av2ConfigurationBoxParser::ParseConfigurationBox(
    data, length, &state, parsing_options);
if (av2c != nullptr && state.sequence_header != nullptr) {
  // state.sequence_header->BitDepth, ->chroma_format_idc, ...
}
```


# 5. Testing and Validation

Every parser has a unit test (`test/`), using byte buffers taken from the
streams in `media/` (avmenc encodes, OBUs built from the spec syntax by
`media/ivf_utils.py`, and a cut of an AVM-encoded specimen), and the `av2C`
box of that specimen's MP4 file. See [media/README.md](media/README.md).

`media/check_trace.py` checks every syntax element read of every stream in
`media/` against an AVM decoder trace, both ways. The AVM decoder is built
from an AVM checkout with `media/avm_rb_trace.patch`, which logs every
bit reader call (`avm_rb_read_*()`), every `leb128()` read
(`avm_uleb_decode()`), and the byte blocks the decoder copies without
parsing (some metadata payloads, and the metadata header extension
bytes), each with its bit offset in the IVF frame, its size, and its value.
The checker runs `av2obu --dump-reads`, and requires the same reads at the
same bit offsets with the same sizes and values. It accepts a span that the
two sides read in different steps only if both give the same bits (AVM
reads the byte alignment bit by bit, the CCSO offsets unary code bit by
bit, and the CDEF primary and secondary strengths as one literal). Run
`make check` in `media/` (set `AV2OBU` to the tool binary, and
`AVMDEC_TRACE` to the instrumented decoder, which `make avmdec-trace`
builds out of `AVM_SRC`).

The fuzzers (`fuzz/`) are auto-generated from the unit tests with
`fuzz/converter.py` (run `make` in `fuzz/`): the code between the
`fuzzer::conv: begin` and `fuzzer::conv: end` markers becomes the fuzzer,
and the `fuzzer::conv: data` buffers become the seed corpus (`fuzz/corpus/`).
See the h264nal `fuzz/README.md` for details.
The corpus (the seeds plus the coverage the fuzzing campaigns found) lives
in the [av2obu-fuzzcorpus](https://github.com/chemag/av2obu-fuzzcorpus) repo,
as the `fuzz/corpus` submodule, not checked out by default: get it with
`git submodule update --init --checkout --depth 1 -- fuzz/corpus`.

The fuzz build (`-DBUILD_CLANG_FUZZER=ON`) enables UBSan's
unsigned-integer-overflow and implicit-conversion checks, which are
recoverable: a report is printed, and the run goes on. libstdc++ has some
unsigned arithmetic that wraps on purpose, and the checks flag it inside
its own headers, e.g. `std::__do_uninit_fill_n()` (`stl_uninitialized.h`),
which every `std::vector(n, value)` and `assign(n, value)` reaches. These
are not av2obu bugs. `fuzz/ubsan.supp` suppresses them (one entry per
libstdc++ header, with the reason). Run the fuzzers, and the instrumented
unit tests, with it (the path is relative to the current directory):

```
$ UBSAN_OPTIONS=suppressions=fuzz/ubsan.supp build/fuzz/<name>_fuzzer ...
```

UBSan applies suppressions to recoverable checks only. Add a header to the
file only after checking that the report is inside the library's own code,
not a wrap in av2obu passed in.


# 6. License

av2obu is BSD licensed, as found in the [LICENSE](LICENSE) file. The bit
buffer (`rtc_common`) comes from WebRTC, under its own BSD license.
