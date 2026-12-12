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
#include "av2_obu_parser.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out an AV2 codec configuration record (the contents
// of the ISOBMFF `av2C` box, OutOfBandAV2CodecConfigurationBox, as defined
// in the "AV2 Codec Configuration Box" section of the AV2 ISOBMFF binding
// spec). The input is the box payload, without the box header (size and
// type). Each config_obu is an OBU preceded by its leb128() num_bytes_in_obu
// (the length delimited bitstream format of Annex B of the AV2 spec), and
// the configOBUs are parsed as such: the sequence header they carry is
// stored in the bitstream parser state.
class Av2ConfigurationBoxParser {
 public:
  // The parsed state of the av2C.
  struct ConfigurationBoxState {
    ConfigurationBoxState() = default;
    ~ConfigurationBoxState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    ConfigurationBoxState(const ConfigurationBoxState&) = delete;
    ConfigurationBoxState(ConfigurationBoxState&&) = delete;
    ConfigurationBoxState& operator=(const ConfigurationBoxState&) = delete;
    ConfigurationBoxState& operator=(ConfigurationBoxState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level,
               ParsingOptions parsing_options) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t reserved1 = 0;
    uint32_t version = 0;
    uint32_t config_obus_count_minus1 = 0;
    // config_obu[] (sequence headers and other possibly out-of-band OBUs)
    std::vector<std::unique_ptr<struct Av2ObuParser::ObuState>> config_obus;
  };

  // Parse the av2C payload from the supplied buffer.
  static std::unique_ptr<ConfigurationBoxState> ParseConfigurationBox(
      const uint8_t* data, size_t length,
      Av2BitstreamParserState* bitstream_parser_state,
      ParsingOptions parsing_options) noexcept;
};

}  // namespace av2obu
