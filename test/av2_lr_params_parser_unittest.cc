/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_lr_params_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2LrParamsParserTest : public ::testing::Test {
 public:
  Av2LrParamsParserTest() {}
  ~Av2LrParamsParserTest() override {}
};

TEST_F(Av2LrParamsParserTest, TestSample) {
  // lr_params() of a key frame (av2.lr.ivf: avmenc, 128x128
  // superblocks, pixel classified and non separable Wiener filters)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x94, 0x18, 0xa9, 0x65
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2LrParamsParser::LrParamsInput input;
  input.enable_restoration = 1;
  input.lr_tools_disable = {{{0, 0, 0}, {0, 1, 0}}};
  input.NumPlanes = 3;
  input.SbSize = BLOCK_128X128;
  auto lr = Av2LrParamsParser::ParseLrParams(buffer, arraysize(buffer), input);
  // fuzzer::conv: end

  ASSERT_TRUE(lr != nullptr);

  EXPECT_THAT(lr->tool_index, ::testing::ElementsAreArray({2, 1, 1}));
  EXPECT_THAT(
      lr->FrameRestorationType,
      ::testing::ElementsAreArray({RESTORE_WIENER_NONSEP, RESTORE_WIENER_NONSEP,
                                   RESTORE_WIENER_NONSEP}));
  EXPECT_THAT(lr->frame_filters_on, ::testing::ElementsAreArray({0, 0, 0}));
  EXPECT_EQ(1, lr->UsesLr);
  EXPECT_EQ(0, lr->lr_luma_use_half_size);
  EXPECT_EQ(0, lr->lr_luma_use_max_size);
  EXPECT_EQ(0, lr->lr_chroma_use_half_size);
  EXPECT_EQ(0, lr->lr_chroma_use_max_size);
  EXPECT_THAT(lr->LoopRestorationSize,
              ::testing::ElementsAreArray({128, 64, 64}));
}

}  // namespace av2obu
