/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_global_motion_params_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2GlobalMotionParamsParserTest : public ::testing::Test {
 public:
  Av2GlobalMotionParamsParserTest() {}
  ~Av2GlobalMotionParamsParserTest() override {}
};

TEST_F(Av2GlobalMotionParamsParserTest, TestSample) {
  // global_motion_params() of an inter frame (av2.gm.ivf: avmenc
  // --enable-global-motion=1, frame 1): a ROTZOOM model
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xf2, 0x4f, 0xba, 0x7a, 0x05, 0xa1, 0xdb, 0xc1,
      0x1e, 0xf2, 0x11, 0x71
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2GlobalMotionParamsParser::GmRefState ref_state;
  Av2GlobalMotionParamsParser::GlobalMotionParamsInput input;
  input.FrameIsIntra = 0;
  input.enable_global_motion = 1;
  input.FrameType = INTER_FRAME;
  input.NumTotalRefs = 1;
  input.OrderHint = 9;
  input.OrderHints = {0};
  input.refs = {&ref_state};
  auto gm = Av2GlobalMotionParamsParser::ParseGlobalMotionParams(
      buffer, arraysize(buffer), input);
  // fuzzer::conv: end

  ASSERT_TRUE(gm != nullptr);

  EXPECT_EQ(1, gm->use_global_motion);
  EXPECT_EQ(1, gm->our_ref);
  EXPECT_FALSE(gm->their_ref_coded);
  EXPECT_EQ(1, gm->is_global[0]);
  EXPECT_EQ(1, gm->is_rot_zoom[0]);
  EXPECT_EQ(ROTZOOM, gm->GmType[0]);
  EXPECT_THAT(gm->gm_params[0], ::testing::ElementsAreArray(
                                    {999424, 393216, 65600, 128, -128, 65600}));
}

}  // namespace av2obu
