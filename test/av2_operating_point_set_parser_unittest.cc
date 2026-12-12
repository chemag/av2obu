/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_operating_point_set_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2OperatingPointSetParserTest : public ::testing::Test {
 public:
  Av2OperatingPointSetParserTest() {}
  ~Av2OperatingPointSetParserTest() override {}
};

TEST_F(Av2OperatingPointSetParserTest, TestSampleGlobal) {
  // operating_point_set_obu, global (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x0a, 0x10, 0x5e, 0x0e, 0x06, 0x00, 0x40, 0x71,
      0x61, 0x54, 0xc0, 0x00, 0x00, 0x00, 0x80, 0x02,
      0x40, 0x44, 0x0e, 0x06, 0x00, 0x40, 0x71, 0x61,
      0x54, 0xc0, 0x00, 0x00, 0x00, 0x80, 0x02, 0x04,
      0x00, 0x40
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ops = Av2OperatingPointSetParser::ParseOperatingPointSet(
      buffer, arraysize(buffer), kGlobalXlayerId);
  // fuzzer::conv: end

  ASSERT_TRUE(ops != nullptr);

  EXPECT_EQ(0, ops->ops_reset_flag);
  EXPECT_EQ(1, ops->ops_id);
  EXPECT_EQ(2, ops->ops_cnt);
  EXPECT_EQ(1, ops->ops_priority);
  EXPECT_EQ(2, ops->ops_intent);
  EXPECT_EQ(1, ops->ops_intent_present_flag);
  EXPECT_EQ(1, ops->ops_ptl_present_flag);
  EXPECT_EQ(1, ops->ops_color_info_present_flag);
  EXPECT_EQ(2, ops->ops_mlayer_info_idc);
  ASSERT_EQ(2, ops->operating_points.size());
  EXPECT_EQ(1, ops->operating_points[0].xlayers.size());
  EXPECT_EQ(1,
            ops->operating_points[0].xlayers[0].ops_mlayer_explicit_info_flag);
  EXPECT_EQ(0,
            ops->operating_points[1].xlayers[0].ops_mlayer_explicit_info_flag);
  EXPECT_EQ(1, ops->operating_points[1].xlayers[0].ops_embedded_ops_id);
  EXPECT_EQ(20, ops->operating_points[0].ops_encoder_buffer_delay);
}

TEST_F(Av2OperatingPointSetParserTest, TestSampleLocal) {
  // operating_point_set_obu, local (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x11, 0x10, 0x5c, 0x08, 0x06, 0x00, 0x08, 0x71,
      0x61, 0x54, 0xc0, 0x44, 0x40
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ops = Av2OperatingPointSetParser::ParseOperatingPointSet(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(ops != nullptr);

  EXPECT_EQ(0, ops->ops_reset_flag);
  EXPECT_EQ(2, ops->ops_id);
  EXPECT_EQ(1, ops->ops_cnt);
  EXPECT_EQ(1, ops->ops_priority);
  EXPECT_EQ(2, ops->ops_intent);
  EXPECT_EQ(1, ops->ops_intent_present_flag);
  EXPECT_EQ(1, ops->ops_ptl_present_flag);
  EXPECT_EQ(1, ops->ops_color_info_present_flag);
  ASSERT_EQ(1, ops->operating_points.size());
  EXPECT_EQ(1, ops->operating_points[0].mlayer_info.ops_mlayer_map);
  EXPECT_EQ(3, ops->operating_points[0].ops_initial_display_delay_minus_1);
}

TEST_F(Av2OperatingPointSetParserTest, TestSampleAvmenc) {
  // operating_point_set_obu (av2.ops.ivf: avmenc)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x01, 0x00, 0x00, 0x02, 0x00, 0x44, 0x40
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ops = Av2OperatingPointSetParser::ParseOperatingPointSet(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(ops != nullptr);

  EXPECT_EQ(0, ops->ops_reset_flag);
  EXPECT_EQ(0, ops->ops_id);
  EXPECT_EQ(1, ops->ops_cnt);
  EXPECT_EQ(0, ops->ops_priority);
  EXPECT_EQ(0, ops->ops_intent);
  EXPECT_EQ(0, ops->ops_intent_present_flag);
  EXPECT_EQ(0, ops->ops_ptl_present_flag);
  EXPECT_EQ(0, ops->ops_color_info_present_flag);
}

}  // namespace av2obu
