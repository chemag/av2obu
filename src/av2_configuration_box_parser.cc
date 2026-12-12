/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_configuration_box_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "av2_bitstream_parser.h"
#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "av2_obu_parser.h"

namespace av2obu {

std::unique_ptr<Av2ConfigurationBoxParser::ConfigurationBoxState>
Av2ConfigurationBoxParser::ParseConfigurationBox(
    const uint8_t* data, size_t length,
    Av2BitstreamParserState* bitstream_parser_state,
    ParsingOptions parsing_options) noexcept {
  BitBuffer bit_buffer(data, length);

  // OutOfBandAV2CodecConfigurationBox parser.
  // "AV2 Codec Configuration Box" section of the AV2 ISOBMFF binding spec.
  auto configuration_box = std::make_unique<ConfigurationBoxState>();

  // reserved1  bit(4)
  if (!ReadF(&bit_buffer, 4, configuration_box->reserved1)) {
    return nullptr;
  }
  // "reserved1 SHALL be set to 0. Readers SHALL ignore the value of
  // reserved1."

  // version  unsigned int(4)
  if (!ReadF(&bit_buffer, 4, configuration_box->version)) {
    return nullptr;
  }
  // "version SHALL be set to 0. Readers SHALL reject the AV2SampleEntry if
  // version is not set to 0."
  if (configuration_box->version != 0) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid av2C version: %" PRIu32 "\n",
            configuration_box->version);
#endif  // FPRINT_ERRORS
    return nullptr;
  }

  // config_obus_count_minus1  unsigned int(8)
  if (!ReadF(&bit_buffer, 8, configuration_box->config_obus_count_minus1)) {
    return nullptr;
  }

  // config_obu[]: config_obus_count_minus1 + 1 length delimited OBUs
  size_t config_obus_offset = get_current_offset(&bit_buffer);
  auto bitstream = Av2BitstreamParser::ParseBitstream(
      data + config_obus_offset, length - config_obus_offset,
      bitstream_parser_state, parsing_options);
  if (bitstream == nullptr || bitstream->unparsed_length > 0 ||
      bitstream->obus.size() !=
          configuration_box->config_obus_count_minus1 + 1) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "error: cannot parse the av2C config_obus\n");
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  for (auto& obu : bitstream->obus) {
    obu->offset += config_obus_offset;
    configuration_box->config_obus.push_back(std::move(obu));
  }

  return configuration_box;
}

#ifdef FDUMP_DEFINE
void Av2ConfigurationBoxParser::ConfigurationBoxState::fdump(
    FILE* outfp, int indent_level, ParsingOptions parsing_options) const {
  fprintf(outfp, "av2C {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "reserved1: %" PRIu32, reserved1);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "version: %" PRIu32, version);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "config_obus_count_minus1: %" PRIu32,
          config_obus_count_minus1);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "config_obus {");
  indent_level = indent_level_incr(indent_level);
  for (const auto& obu : config_obus) {
    fdump_indent_level(outfp, indent_level);
    obu->fdump(outfp, indent_level, parsing_options);
  }
  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
