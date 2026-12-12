/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <array>
#include <memory>

#include "av2_common.h"
#include "av2_seg_info_parser.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out a multi frame header OBU
// (`multi_frame_header_obu()`, as defined in Section 5.7 of the AV2 spec).
class Av2MultiFrameHeaderParser {
 public:
  // The parsed state of the multi frame header OBU. It is kept by mfhId,
  // for the frame headers that reference it (cur_mfh_id).
  struct MultiFrameHeaderState {
    MultiFrameHeaderState() = default;
    ~MultiFrameHeaderState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    MultiFrameHeaderState(const MultiFrameHeaderState&) = delete;
    MultiFrameHeaderState(MultiFrameHeaderState&&) = delete;
    MultiFrameHeaderState& operator=(const MultiFrameHeaderState&) = delete;
    MultiFrameHeaderState& operator=(MultiFrameHeaderState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t mfh_seq_header_id = 0;
    uint32_t mfh_id_minus_1 = 0;
    uint32_t mfh_frame_size_present_flag = 0;
    uint32_t mfh_frame_width_bits_minus_1 = 0;
    uint32_t mfh_frame_height_bits_minus_1 = 0;
    uint32_t mfh_frame_width_minus_1 = 0;
    uint32_t mfh_frame_height_minus_1 = 0;
    uint32_t mfh_deblocking_filter_update = 0;
    std::array<uint32_t, 4> mfh_apply_deblocking_filter = {};
    uint32_t mfh_seg_info_present_flag = 0;
    uint32_t mfh_ext_seg_flag = 0;
    uint32_t mfh_allow_seg_info_change = 0;
    // seg_info( mfh_ext_seg_flag ? 16 : 8 ) (MfhFeatureEnabled,
    // MfhFeatureData)
    std::unique_ptr<struct Av2SegInfoParser::SegInfoState> seg_info;

    // derived (the OBU header layer ids are set by the OBU parser)
    uint32_t mfhId = 0;
    uint32_t MfhTLayerId = 0;
    uint32_t MfhMLayerId = 0;
  };

  // Parse the multi frame header OBU from the supplied buffer.
  static std::unique_ptr<MultiFrameHeaderState> ParseMultiFrameHeader(
      const uint8_t* data, size_t length) noexcept;
  static std::unique_ptr<MultiFrameHeaderState> ParseMultiFrameHeader(
      BitBuffer* bit_buffer) noexcept;
};

}  // namespace av2obu
