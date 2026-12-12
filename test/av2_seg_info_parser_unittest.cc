/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_seg_info_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2SegInfoParserTest : public ::testing::Test {
 public:
  Av2SegInfoParserTest() {}
  ~Av2SegInfoParserTest() override {}
};

TEST_F(Av2SegInfoParserTest, TestSample) {
  // seg_info( 8 ) of an inter frame segmentation_params()
  // (av2.aq.ivf: avmenc --aq-mode=1, frame 1)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xfb, 0xc7, 0xe6, 0x3f, 0x81, 0xfe, 0x4f, 0xfa,
      0x40, 0x02, 0x02, 0x90, 0x2c, 0x1f, 0xb5, 0xfc
      // clang-format on
  };

  // fuzzer::conv: begin
  auto seg_info = Av2SegInfoParser::ParseSegInfo(buffer, arraysize(buffer), 8);
  // fuzzer::conv: end

  ASSERT_TRUE(seg_info != nullptr);

  EXPECT_EQ(8, seg_info->num_segments);
  const int32_t alt_q[8] = {-34, -26, -16, -7, -3, 0, 5, 11};
  for (uint32_t i = 0; i < 8; i++) {
    EXPECT_EQ(1, seg_info->feature_enabled[i][kSegLvlAltQ]);
    EXPECT_EQ(alt_q[i], seg_info->FeatureData[i][kSegLvlAltQ]);
    EXPECT_EQ(0, seg_info->feature_enabled[i][kSegLvlSkip]);
    EXPECT_EQ(0, seg_info->feature_enabled[i][kSegLvlGlobalMv]);
  }
}

}  // namespace av2obu
