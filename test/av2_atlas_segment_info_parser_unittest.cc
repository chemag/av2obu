/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_atlas_segment_info_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2AtlasSegmentInfoParserTest : public ::testing::Test {
 public:
  Av2AtlasSegmentInfoParserTest() {}
  ~Av2AtlasSegmentInfoParserTest() override {}
};

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleMultistream) {
  // atlas_segment_info_obu, mode 3 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x04, 0x00, 0xb0, 0x80, 0x91, 0x51, 0x08, 0x08,
      0x00, 0x60, 0x2c, 0x40, 0x48, 0x84, 0x05, 0x8c,
      0x05, 0x88, 0x09, 0x18, 0x50, 0x5a
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), kGlobalXlayerId);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(3, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(352, ats->width);
  EXPECT_EQ(144, ats->height);
  EXPECT_EQ(1, ats->num_atlas_segments_minus_1);
  EXPECT_EQ(1, ats->ats_msi_background_info_present_flag);
  EXPECT_EQ(16, ats->ats_msi_background_red_value);
  EXPECT_EQ(128, ats->ats_msi_background_green_value);
  EXPECT_EQ(128, ats->ats_msi_background_blue_value);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleEnhanced) {
  // atlas_segment_info_obu, mode 0 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x15, 0x81, 0x60, 0x04, 0x86, 0x14, 0x16, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(0, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(1, ats->ats_num_region_columns_minus_1);
  EXPECT_EQ(0, ats->ats_num_region_rows_minus_1);
  EXPECT_EQ(1, ats->ats_uniform_spacing_flag);
  EXPECT_EQ(87, ats->ats_region_width_minus_1);
  EXPECT_EQ(143, ats->ats_region_height_minus_1);
  EXPECT_EQ(1, ats->ats_single_region_per_atlas_segment_flag);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleMultistreamAlpha) {
  // atlas_segment_info_obu, mode 4 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x05, 0x00, 0xb0, 0x80, 0x91, 0x58, 0x84, 0x04,
      0x00, 0x30, 0x16, 0x20, 0x24, 0x41, 0x01, 0x63,
      0x01, 0x62, 0x02, 0x46, 0x14, 0x16, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), kGlobalXlayerId);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(4, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(352, ats->width);
  EXPECT_EQ(144, ats->height);
  EXPECT_EQ(1, ats->num_atlas_segments_minus_1);
  EXPECT_EQ(1, ats->ats_msi_alpha_segments_present_flag);
  EXPECT_EQ(1, ats->ats_msi_background_info_present_flag);
  EXPECT_EQ(16, ats->ats_msi_background_red_value);
  EXPECT_EQ(128, ats->ats_msi_background_green_value);
  EXPECT_EQ(128, ats->ats_msi_background_blue_value);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleBasic) {
  // atlas_segment_info_obu, mode 1 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x0a, 0x02, 0xc4, 0x04, 0x8c, 0x18, 0x0b, 0x10,
      0x12, 0x30, 0xa4
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(1, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(1, ats->ats_stream_id_present);
  EXPECT_EQ(176, ats->width);
  EXPECT_EQ(144, ats->height);
  EXPECT_EQ(0, ats->num_atlas_segments_minus_1);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleSingle) {
  // atlas_segment_info_obu, mode 2 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x0c, 0x05, 0x80, 0x09, 0x08, 0x52
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(2, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(175, ats->ats_nominal_width_minus_1);
  EXPECT_EQ(143, ats->ats_nominal_height_minus_1);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

}  // namespace av2obu
