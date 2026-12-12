/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out an OBU header (`obu_header()`, as defined in
// Section 5.2.2 of the AV2 spec).
class Av2ObuHeaderParser {
 public:
  // The parsed state of the OBU header.
  struct ObuHeaderState {
    ObuHeaderState() = default;
    ~ObuHeaderState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    ObuHeaderState(const ObuHeaderState&) = delete;
    ObuHeaderState(ObuHeaderState&&) = delete;
    ObuHeaderState& operator=(const ObuHeaderState&) = delete;
    ObuHeaderState& operator=(ObuHeaderState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t obu_header_extension_flag = 0;
    uint32_t obu_type = 0;
    uint32_t obu_tlayer_id = 0;
    // coded if obu_header_extension_flag is 1, inferred otherwise (0, and
    // GLOBAL_XLAYER_ID for OBU_MSDO and OBU_TEMPORAL_DELIMITER)
    uint32_t obu_mlayer_id = 0;
    uint32_t obu_xlayer_id = 0;
  };

  // Parse the OBU header from the supplied buffer.
  static std::unique_ptr<ObuHeaderState> ParseObuHeader(const uint8_t* data,
                                                        size_t length) noexcept;
  static std::unique_ptr<ObuHeaderState> ParseObuHeader(
      BitBuffer* bit_buffer) noexcept;
  // Get the OBU type from the first byte of an OBU (without a full parse).
  static bool GetObuType(const uint8_t* data, size_t length,
                         uint32_t& obu_type) noexcept;
};

}  // namespace av2obu
