/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_bitstream_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "av2_ivf_parser.h"
#include "av2_obu_parser.h"

namespace av2obu {

namespace {
std::unique_ptr<Av2BitstreamParser::BitstreamState> ParseBitstreamAtOffset(
    const uint8_t* data, size_t length, size_t base_offset,
    Av2BitstreamParserState* bitstream_parser_state,
    ParsingOptions parsing_options) noexcept {
  auto bitstream = std::make_unique<Av2BitstreamParser::BitstreamState>();

  // Annex B.2 ("Length delimited bitstream syntax"):
  // bitstream( ) {
  //   while ( more_data_in_bitstream() ) {
  //     leb128() num_bytes_in_obu;
  //     open_bitstream_unit( num_bytes_in_obu )
  //   }
  // }
  size_t offset = 0;
  while (offset < length) {
    // num_bytes_in_obu  leb128()
    BitBuffer bit_buffer(data + offset, length - offset);
    uint64_t num_bytes_in_obu;
    if (!ReadLeb128(&bit_buffer, num_bytes_in_obu)) {
      bitstream->unparsed_length = length - offset;
      break;
    }
    size_t leb128_length = get_current_offset(&bit_buffer);
    if (num_bytes_in_obu == 0 ||
        num_bytes_in_obu > length - offset - leb128_length) {
#ifdef FPRINT_ERRORS
      fprintf(stderr,
              "invalid num_bytes_in_obu: %" PRIu64
              " (only %zu bytes left in buffer)\n",
              num_bytes_in_obu, length - offset - leb128_length);
#endif  // FPRINT_ERRORS
      bitstream->unparsed_length = length - offset;
      break;
    }
    size_t obu_length = static_cast<size_t>(num_bytes_in_obu);
    auto obu = Av2ObuParser::ParseObu(data + offset + leb128_length, obu_length,
                                      bitstream_parser_state, parsing_options);
    if (obu == nullptr) {
      // cannot parse the OBU header: skip the OBU
      bitstream->unparsed_length += leb128_length + obu_length;
      offset += leb128_length + obu_length;
      continue;
    }
    obu->offset = base_offset + offset;
    obu->num_bytes_in_obu = num_bytes_in_obu;
    obu->length = leb128_length + obu_length;
    offset += leb128_length + obu_length;
    bitstream->obus.push_back(std::move(obu));
  }
  return bitstream;
}
}  // namespace

std::unique_ptr<Av2BitstreamParser::BitstreamState>
Av2BitstreamParser::ParseBitstream(
    const uint8_t* data, size_t length,
    Av2BitstreamParserState* bitstream_parser_state,
    ParsingOptions parsing_options) noexcept {
  return ParseBitstreamAtOffset(data, length, 0, bitstream_parser_state,
                                parsing_options);
}

std::unique_ptr<Av2BitstreamParser::BitstreamState>
Av2BitstreamParser::ParseBitstream(const uint8_t* data, size_t length,
                                   ParsingOptions parsing_options) noexcept {
  Av2BitstreamParserState bitstream_parser_state;
  return ParseBitstream(data, length, &bitstream_parser_state, parsing_options);
}

std::unique_ptr<Av2BitstreamParser::IvfBitstreamState>
Av2BitstreamParser::ParseIvfBitstream(
    const uint8_t* data, size_t length,
    Av2BitstreamParserState* bitstream_parser_state,
    ParsingOptions parsing_options) noexcept {
  auto ivf_bitstream = std::make_unique<IvfBitstreamState>();
  ivf_bitstream->ivf = Av2IvfParser::ParseIvf(data, length);
  if (ivf_bitstream->ivf == nullptr) {
    return nullptr;
  }
  for (const auto& frame : ivf_bitstream->ivf->frames) {
    ivf_bitstream->frames.push_back(ParseBitstreamAtOffset(
        data + frame.offset, frame.frame_size, frame.offset,
        bitstream_parser_state, parsing_options));
  }
  return ivf_bitstream;
}

std::unique_ptr<Av2BitstreamParser::IvfBitstreamState>
Av2BitstreamParser::ParseIvfBitstream(const uint8_t* data, size_t length,
                                      ParsingOptions parsing_options) noexcept {
  Av2BitstreamParserState bitstream_parser_state;
  return ParseIvfBitstream(data, length, &bitstream_parser_state,
                           parsing_options);
}

#ifdef FDUMP_DEFINE
void Av2BitstreamParser::BitstreamState::fdump(
    FILE* outfp, int indent_level, ParsingOptions parsing_options) const {
  for (const auto& obu : obus) {
    obu->fdump(outfp, indent_level, parsing_options);
    fprintf(outfp, "\n");
  }
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
