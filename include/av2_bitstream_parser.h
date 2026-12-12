/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>
#include <vector>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "av2_ivf_parser.h"
#include "av2_obu_parser.h"

namespace av2obu {

// A class for parsing out an AV2 bitstream.
class Av2BitstreamParser {
 public:
  // The parsed state of a length delimited bitstream (a list of parsed
  // OBUs).
  struct BitstreamState {
    BitstreamState() = default;
    ~BitstreamState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    BitstreamState(const BitstreamState&) = delete;
    BitstreamState(BitstreamState&&) = delete;
    BitstreamState& operator=(const BitstreamState&) = delete;
    BitstreamState& operator=(BitstreamState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level,
               ParsingOptions parsing_options) const;
#endif  // FDUMP_DEFINE

    // OBUs
    std::vector<std::unique_ptr<struct Av2ObuParser::ObuState>> obus;
    // bytes at the end of the buffer that could not be parsed as an OBU
    size_t unparsed_length = 0;
  };

  // The parsed state of an IVF file: the IVF headers, plus one parsed
  // length delimited bitstream per IVF frame.
  struct IvfBitstreamState {
    IvfBitstreamState() = default;
    ~IvfBitstreamState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    IvfBitstreamState(const IvfBitstreamState&) = delete;
    IvfBitstreamState(IvfBitstreamState&&) = delete;
    IvfBitstreamState& operator=(const IvfBitstreamState&) = delete;
    IvfBitstreamState& operator=(IvfBitstreamState&&) = delete;

    std::unique_ptr<struct Av2IvfParser::IvfState> ivf;
    // one entry per ivf->frames entry. OBU offsets are file offsets.
    std::vector<std::unique_ptr<BitstreamState>> frames;
  };

  // Parse a length delimited bitstream (Annex B of the AV2 spec: a
  // sequence of OBUs, each preceded by a leb128() num_bytes_in_obu), e.g.
  // an IVF frame, an MP4 sample, or a ".obu" file.
  static std::unique_ptr<BitstreamState> ParseBitstream(
      const uint8_t* data, size_t length,
      Av2BitstreamParserState* bitstream_parser_state,
      ParsingOptions parsing_options) noexcept;
  // Same, with an internal bitstream parser state.
  static std::unique_ptr<BitstreamState> ParseBitstream(
      const uint8_t* data, size_t length,
      ParsingOptions parsing_options) noexcept;

  // Parse an IVF file containing an AV2 stream.
  static std::unique_ptr<IvfBitstreamState> ParseIvfBitstream(
      const uint8_t* data, size_t length,
      Av2BitstreamParserState* bitstream_parser_state,
      ParsingOptions parsing_options) noexcept;
  static std::unique_ptr<IvfBitstreamState> ParseIvfBitstream(
      const uint8_t* data, size_t length,
      ParsingOptions parsing_options) noexcept;
};

}  // namespace av2obu
