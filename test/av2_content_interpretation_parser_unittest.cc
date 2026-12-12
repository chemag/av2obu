/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_content_interpretation_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2ContentInterpretationParserTest : public ::testing::Test {
 public:
  Av2ContentInterpretationParserTest() {}
  ~Av2ContentInterpretationParserTest() override {}
};

TEST_F(Av2ContentInterpretationParserTest, TestSampleAvmenc) {
  // content_interpretation_obu (av2.timing.ivf: avmenc)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
      0x1e, 0xd0
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ci = Av2ContentInterpretationParser::ParseContentInterpretation(
      buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(ci != nullptr);

  EXPECT_EQ(0, ci->ci_scan_type_idc);
  EXPECT_EQ(0, ci->ci_color_description_present_flag);
  EXPECT_EQ(0, ci->ci_chroma_sample_position_present_flag);
  EXPECT_EQ(0, ci->ci_aspect_ratio_info_present_flag);
  EXPECT_EQ(1, ci->ci_timing_info_present_flag);
  EXPECT_EQ(0, ci->ci_reserved_2bit);
}

TEST_F(Av2ContentInterpretationParserTest, TestSampleFull) {
  // content_interpretation_obu (av2.metadata.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x3c, 0x00, 0x20, 0x20, 0x2f, 0xfc, 0x22, 0x10,
      0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x1e,
      0xd0
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ci = Av2ContentInterpretationParser::ParseContentInterpretation(
      buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(ci != nullptr);

  EXPECT_EQ(0, ci->ci_scan_type_idc);
  EXPECT_EQ(1, ci->ci_color_description_present_flag);
  EXPECT_EQ(1, ci->ci_chroma_sample_position_present_flag);
  EXPECT_EQ(1, ci->ci_aspect_ratio_info_present_flag);
  EXPECT_EQ(1, ci->ci_timing_info_present_flag);
  EXPECT_EQ(0, ci->ci_reserved_2bit);
  EXPECT_EQ(0, ci->ci_color_description_idc);
  EXPECT_EQ(1, ci->ci_color_primaries);
  EXPECT_EQ(1, ci->ci_transfer_characteristics);
  EXPECT_EQ(1, ci->ci_matrix_coefficients);
  EXPECT_EQ(0, ci->ci_full_range_flag);
  EXPECT_EQ(0, ci->ci_chroma_sample_position_top);
  EXPECT_EQ(0, ci->ci_chroma_sample_position_bottom);
  EXPECT_EQ(255, ci->ci_aspect_ratio_idc);
  EXPECT_EQ(16, ci->ci_sar_width);
  EXPECT_EQ(15, ci->ci_sar_height);
  ASSERT_TRUE(ci->timing_info != nullptr);
  EXPECT_EQ(30, ci->timing_info->time_scale);
}

}  // namespace av2obu
