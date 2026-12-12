/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>

#include "av2_common.h"
#include "av2_seg_info_parser.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out the segmentation params (`segmentation_params()`,
// as defined in Section 5.18.7.1 of the AV2 spec).
class Av2SegmentationParamsParser {
 public:
  // The sequence, multi frame header, and frame state that
  // segmentation_params() depends on.
  struct SegmentationParamsInput {
    uint32_t cur_mfh_id = 0;
    // the multi frame header cur_mfh_id: mfh_seg_info_present_flag,
    // mfh_ext_seg_flag, mfh_allow_seg_info_change, and its seg_info()
    uint32_t mfh_seg_info_present_flag = 0;
    uint32_t mfh_ext_seg_flag = 0;
    uint32_t mfh_allow_seg_info_change = 0;
    const Av2SegInfoParser::SegInfoState* mfh_seg_info = nullptr;
    // the sequence header: enable_ext_seg, seq_seg_info_present_flag,
    // seq_allow_seg_info_change, and its seg_info()
    uint32_t enable_ext_seg = 0;
    uint32_t seq_seg_info_present_flag = 0;
    uint32_t seq_allow_seg_info_change = 0;
    const Av2SegInfoParser::SegInfoState* seq_seg_info = nullptr;
    // MaxSegments, and the frame values
    uint32_t MaxSegments = 8;
    uint32_t DerivedPrimaryRefFrame = kPrimaryRefNone;
    uint32_t FrameType = KEY_FRAME;
  };

  // The parsed state of the segmentation params.
  struct SegmentationParamsState {
    SegmentationParamsState() = default;
    ~SegmentationParamsState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    SegmentationParamsState(const SegmentationParamsState&) = delete;
    SegmentationParamsState(SegmentationParamsState&&) = delete;
    SegmentationParamsState& operator=(const SegmentationParamsState&) = delete;
    SegmentationParamsState& operator=(SegmentationParamsState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t segmentation_enabled = 0;
    // allowChange (whether reuse_seg_info was coded)
    uint32_t allow_change = 0;
    uint32_t reuse_seg_info = 0;
    // seg_info( MaxSegments ), if not reused
    std::unique_ptr<struct Av2SegInfoParser::SegInfoState> seg_info;
    // whether segmentation_update_map (segmentation_temporal_update) was
    // coded
    bool update_map_coded = false;
    bool temporal_update_coded = false;
    uint32_t segmentation_update_map = 0;
    uint32_t segmentation_temporal_update = 0;

    // derived
    SegFeatureArray FeatureEnabled = {};
    SegFeatureArray FeatureData = {};
    uint32_t SegIdPreSkip = 0;
    uint32_t LastActiveSegId = 0;
  };

  // Parse the segmentation params from the supplied buffer.
  static std::unique_ptr<SegmentationParamsState> ParseSegmentationParams(
      const uint8_t* data, size_t length,
      const SegmentationParamsInput& input) noexcept;
  static std::unique_ptr<SegmentationParamsState> ParseSegmentationParams(
      BitBuffer* bit_buffer, const SegmentationParamsInput& input) noexcept;
};

}  // namespace av2obu
