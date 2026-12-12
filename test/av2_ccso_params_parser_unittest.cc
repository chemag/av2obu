/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_ccso_params_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2CcsoParamsParserTest : public ::testing::Test {
 public:
  Av2CcsoParamsParserTest() {}
  ~Av2CcsoParamsParserTest() override {}
};

TEST_F(Av2CcsoParamsParserTest, TestSample) {
  // ccso_params() of an inter frame (av2.420.8bit.ivf: avmenc, the
  // tile group of frame 0)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xc1, 0xe0, 0x87, 0x80, 0x41, 0x25, 0xd4, 0x75
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2CcsoParamsParser::CcsoParamsInput input;
  input.enable_ccso = 1;
  input.NumPlanes = 3;
  input.FrameIsIntra = 0;
  input.FrameType = INTER_FRAME;
  input.MiColStarts = {0, 44};
  input.MiRowStarts = {0, 36};
  input.NumTotalRefs = 1;
  auto ccso =
      Av2CcsoParamsParser::ParseCcsoParams(buffer, arraysize(buffer), input);
  // fuzzer::conv: end

  ASSERT_TRUE(ccso != nullptr);

  EXPECT_EQ(8, ccso->CcsoLumaSizeLog2);
  EXPECT_EQ(1, ccso->ccso_frame_flag);
  EXPECT_THAT(ccso->ccso_planes, ::testing::ElementsAreArray({1, 0, 0}));
  EXPECT_EQ(0, ccso->reuse_ccso[0]);
  EXPECT_EQ(0, ccso->sb_reuse_ccso[0]);
  EXPECT_EQ(0, ccso->params[0].ccso_bo_only);
  EXPECT_EQ(0, ccso->params[0].ccso_scale_idx);
  EXPECT_EQ(3, ccso->params[0].ccso_quant_idx);
  EXPECT_EQ(6, ccso->params[0].ccso_ext_filter);
  EXPECT_EQ(0, ccso->params[0].ccso_edge_clf);
  EXPECT_EQ(0, ccso->params[0].ccso_max_band_log2);
  EXPECT_THAT(ccso->ccso_offset_idx[0],
              ::testing::ElementsAreArray({0, 0, 1, 0, 0, 0, 4, 0, 0}));
  // Ccso_Offset[ 1 ] = 1, Ccso_Offset[ 4 ] = -3
  EXPECT_EQ(1, ccso->params[0].CcsoFilterOffset[0][0][2]);
  EXPECT_EQ(-3, ccso->params[0].CcsoFilterOffset[0][2][0]);
}

}  // namespace av2obu
