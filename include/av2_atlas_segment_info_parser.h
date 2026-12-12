/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>
#include <vector>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out an atlas segment info OBU
// (`atlas_segment_info_obu()`, as defined in Section 5.9 of the AV2 spec).
class Av2AtlasSegmentInfoParser {
 public:
  // ats_atlas_segment_mode_idc values (Section 6.9)
  enum AtlasSegmentMode : uint32_t {
    ENHANCED_ATLAS = 0,
    BASIC_ATLAS = 1,
    SINGLE_ATLAS = 2,
    MULTISTREAM_ATLAS = 3,
    MULTISTREAM_ALPHA_ATLAS = 4,
  };

  // one segment of ats_basic_info(), ats_multistream_info(), or
  // ats_multistream_with_alpha_info()
  struct Segment {
    uint32_t input_stream_id = 0;
    uint32_t top_left_pos_x = 0;
    uint32_t top_left_pos_y = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t alpha_segment_flag = 0;
  };

  // one segment of ats_region_to_segment_mapping()
  struct RegionSegment {
    uint32_t ats_top_left_region_column = 0;
    uint32_t ats_top_left_region_row = 0;
    uint32_t ats_bottom_right_region_column_off = 0;
    uint32_t ats_bottom_right_region_row_off = 0;
  };

  // The parsed state of the atlas segment info OBU.
  struct AtlasSegmentInfoState {
    AtlasSegmentInfoState() = default;
    ~AtlasSegmentInfoState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    AtlasSegmentInfoState(const AtlasSegmentInfoState&) = delete;
    AtlasSegmentInfoState(AtlasSegmentInfoState&&) = delete;
    AtlasSegmentInfoState& operator=(const AtlasSegmentInfoState&) = delete;
    AtlasSegmentInfoState& operator=(AtlasSegmentInfoState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t atlas_segment_id = 0;
    uint32_t ats_atlas_segment_mode_idc = 0;
    // ats_region_info() (Section 5.9.2.1)
    uint32_t ats_num_region_columns_minus_1 = 0;
    uint32_t ats_num_region_rows_minus_1 = 0;
    uint32_t ats_uniform_spacing_flag = 0;
    std::vector<uint32_t> ats_column_width_minus_1;
    std::vector<uint32_t> ats_row_height_minus_1;
    uint32_t ats_region_width_minus_1 = 0;
    uint32_t ats_region_height_minus_1 = 0;
    // ats_region_to_segment_mapping() (Section 5.9.2.2)
    uint32_t ats_single_region_per_atlas_segment_flag = 0;
    std::vector<RegionSegment> region_segments;
    // ats_basic_info() (Section 5.9.5), ats_multistream_info() (Section
    // 5.9.3), and ats_multistream_with_alpha_info() (Section 5.9.4)
    uint32_t ats_stream_id_present = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t num_atlas_segments_minus_1 = 0;
    uint32_t ats_msi_alpha_segments_present_flag = 0;
    uint32_t ats_msi_background_info_present_flag = 0;
    uint32_t ats_msi_background_red_value = 0;
    uint32_t ats_msi_background_green_value = 0;
    uint32_t ats_msi_background_blue_value = 0;
    std::vector<Segment> segments;
    // SINGLE_ATLAS
    uint32_t ats_nominal_width_minus_1 = 0;
    uint32_t ats_nominal_height_minus_1 = 0;
    // ats_label_segment_info() (Section 5.9.1)
    uint32_t ats_signaled_atlas_segment_ids_flag = 0;
    std::vector<uint32_t> ats_atlas_segment_id;

    // derived
    uint32_t NumSegments = 0;
    uint64_t AtlasWidth = 0;
    uint64_t AtlasHeight = 0;
  };

  // Parse the atlas segment info OBU from the supplied buffer.
  static std::unique_ptr<AtlasSegmentInfoState> ParseAtlasSegmentInfo(
      const uint8_t* data, size_t length, uint32_t obu_xlayer_id) noexcept;
  static std::unique_ptr<AtlasSegmentInfoState> ParseAtlasSegmentInfo(
      BitBuffer* bit_buffer, uint32_t obu_xlayer_id) noexcept;
};

}  // namespace av2obu
