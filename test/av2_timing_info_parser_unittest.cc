/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_timing_info_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2TimingInfoParserTest : public ::testing::Test {
 public:
  Av2TimingInfoParserTest() {}
  ~Av2TimingInfoParserTest() override {}
};

TEST_F(Av2TimingInfoParserTest, TestSample) {
  // timing_info() of a content_interpretation_obu (av2.timing.ivf:
  // avmenc --timebase=1/30)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x1e,
      0xd0
      // clang-format on
  };

  // fuzzer::conv: begin
  auto timing_info =
      Av2TimingInfoParser::ParseTimingInfo(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(timing_info != nullptr);

  EXPECT_EQ(1, timing_info->num_units_in_display_tick);
  EXPECT_EQ(30, timing_info->time_scale);
  EXPECT_EQ(1, timing_info->equal_picture_interval);
  EXPECT_EQ(0, timing_info->num_ticks_per_picture_minus_1);
}

}  // namespace av2obu
