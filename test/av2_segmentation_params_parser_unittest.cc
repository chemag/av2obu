/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_segmentation_params_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2SegmentationParamsParserTest : public ::testing::Test {
 public:
  Av2SegmentationParamsParserTest() {}
  ~Av2SegmentationParamsParserTest() override {}
};

TEST_F(Av2SegmentationParamsParserTest, TestSample) {
  // segmentation_params() of an inter frame (av2.aq.ivf: avmenc
  // --aq-mode=1, frame 1), with a new seg_info()
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xbe, 0xf1, 0xf9, 0x8f, 0xe0, 0x7f, 0x93, 0xfe,
      0x90, 0x00, 0x80, 0xa4, 0x0b, 0x07, 0xed, 0x7f
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2SegmentationParamsParser::SegmentationParamsInput input;
  input.seq_seg_info_present_flag = 1;
  input.seq_allow_seg_info_change = 1;
  input.MaxSegments = 8;
  input.DerivedPrimaryRefFrame = kPrimaryRefNone;
  input.FrameType = INTER_FRAME;
  auto segmentation_params =
      Av2SegmentationParamsParser::ParseSegmentationParams(
          buffer, arraysize(buffer), input);
  // fuzzer::conv: end

  ASSERT_TRUE(segmentation_params != nullptr);

  EXPECT_EQ(1, segmentation_params->segmentation_enabled);
  EXPECT_EQ(0, segmentation_params->reuse_seg_info);
  ASSERT_TRUE(segmentation_params->seg_info != nullptr);
  const int32_t alt_q[8] = {-34, -26, -16, -7, -3, 0, 5, 11};
  for (uint32_t i = 0; i < 8; i++) {
    EXPECT_EQ(1, segmentation_params->FeatureEnabled[i][kSegLvlAltQ]);
    EXPECT_EQ(alt_q[i], segmentation_params->FeatureData[i][kSegLvlAltQ]);
  }
  EXPECT_EQ(1, segmentation_params->segmentation_update_map);
  EXPECT_EQ(7, segmentation_params->LastActiveSegId);
  EXPECT_EQ(0, segmentation_params->SegIdPreSkip);
}

}  // namespace av2obu
