/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>

#include "av2_common.h"
#include "av2_timing_info_parser.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out a content interpretation OBU
// (`content_interpretation_obu()`, as defined in Section 5.15 of the AV2
// spec).
class Av2ContentInterpretationParser {
 public:
  // The parsed state of the content interpretation OBU.
  struct ContentInterpretationState {
    ContentInterpretationState() = default;
    ~ContentInterpretationState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    ContentInterpretationState(const ContentInterpretationState&) = delete;
    ContentInterpretationState(ContentInterpretationState&&) = delete;
    ContentInterpretationState& operator=(const ContentInterpretationState&) =
        delete;
    ContentInterpretationState& operator=(ContentInterpretationState&&) =
        delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t ci_scan_type_idc = 0;
    uint32_t ci_color_description_present_flag = 0;
    uint32_t ci_chroma_sample_position_present_flag = 0;
    uint32_t ci_aspect_ratio_info_present_flag = 0;
    uint32_t ci_timing_info_present_flag = 0;
    uint32_t ci_reserved_2bit = 0;
    uint32_t ci_color_description_idc = 0;
    // CP_UNSPECIFIED, TC_UNSPECIFIED, and MC_UNSPECIFIED (2) by default
    uint32_t ci_color_primaries = 2;
    uint32_t ci_transfer_characteristics = 2;
    uint32_t ci_matrix_coefficients = 2;
    uint32_t ci_full_range_flag = 0;
    // CSP_UNSPECIFIED (6) by default
    uint32_t ci_chroma_sample_position_top = 6;
    uint32_t ci_chroma_sample_position_bottom = 6;
    uint32_t ci_aspect_ratio_idc = 0;
    uint32_t ci_sar_width = 0;
    uint32_t ci_sar_height = 0;
    std::unique_ptr<struct Av2TimingInfoParser::TimingInfoState> timing_info;
  };

  // Parse the content interpretation OBU from the supplied buffer.
  static std::unique_ptr<ContentInterpretationState> ParseContentInterpretation(
      const uint8_t* data, size_t length) noexcept;
  static std::unique_ptr<ContentInterpretationState> ParseContentInterpretation(
      BitBuffer* bit_buffer) noexcept;
};

}  // namespace av2obu
