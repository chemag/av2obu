/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_filter_params_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2FilterParamsParserTest : public ::testing::Test {
 public:
  Av2FilterParamsParserTest() {}
  ~Av2FilterParamsParserTest() override {}
};

TEST_F(Av2FilterParamsParserTest, TestDeblockingFilterParams) {
  // deblocking_filter_params() of an inter frame (av2.420.8bit.ivf:
  // avmenc, frame 1)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x7c, 0xbf, 0x98, 0x12
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2FilterParamsParser::FilterParamsInput input;
  input.FrameType = INTER_FRAME;
  input.NumPlanes = 3;
  input.enable_df_sub_pu = 1;
  input.df_par_bits_minus_2 = 1;
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  auto df =
      Av2FilterParamsParser::ParseDeblockingFilterParams(&bit_buffer, input);
  // fuzzer::conv: end

  ASSERT_TRUE(df != nullptr);

  EXPECT_EQ(1, df->allow_df_sub_pu_coded);
  EXPECT_EQ(0, df->allow_df_sub_pu);
  EXPECT_THAT(df->apply_deblocking_filter,
              ::testing::ElementsAreArray({1, 1, 1, 1}));
  EXPECT_THAT(df->df_delta_q_present,
              ::testing::ElementsAreArray({1, 0, 1, 1}));
  EXPECT_THAT(df->df_delta_q, ::testing::ElementsAreArray({1, 0, 7, 6}));
  EXPECT_THAT(df->DfDeltaQ, ::testing::ElementsAreArray({-3, -3, 3, 2}));
}

TEST_F(Av2FilterParamsParserTest, TestCdefParams) {
  // cdef_params() of a key frame (av2.420.8bit.ivf: avmenc)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x8a, 0x08, 0x82, 0xa6, 0x01, 0xeb
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2FilterParamsParser::FilterParamsInput input;
  input.FrameType = KEY_FRAME;
  input.NumPlanes = 3;
  input.enable_cdef = 1;
  input.CdefOnSkipTxfm = CDEF_ON_SKIP_TXFM_ALWAYS_ON;
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  auto cdef = Av2FilterParamsParser::ParseCdefParams(&bit_buffer, input);
  // fuzzer::conv: end

  ASSERT_TRUE(cdef != nullptr);

  EXPECT_EQ(1, cdef->cdef_frame_enable);
  EXPECT_EQ(3, cdef->CdefDamping);
  EXPECT_EQ(3, cdef->CdefStrengths);
  EXPECT_EQ(1, cdef->cdef_on_skip_txfm_frame_enable);
  EXPECT_THAT(cdef->cdef_y_pri_zero, ::testing::ElementsAreArray({1, 1, 1}));
  EXPECT_THAT(cdef->cdef_y_sec_strength,
              ::testing::ElementsAreArray({0, 0, 0}));
  EXPECT_THAT(cdef->cdef_uv_pri_zero, ::testing::ElementsAreArray({0, 0, 1}));
  EXPECT_THAT(cdef->cdef_uv_pri_strength,
              ::testing::ElementsAreArray({2, 2, 0}));
  EXPECT_THAT(cdef->cdef_uv_sec_strength,
              ::testing::ElementsAreArray({0, 2, 2}));
}

TEST_F(Av2FilterParamsParserTest, TestGdfParams) {
  // gdf_params() of a key frame (av2.lr.ivf: avmenc, 128x128
  // superblocks)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xf2, 0xb7
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2FilterParamsParser::FilterParamsInput input;
  input.FrameType = KEY_FRAME;
  input.enable_gdf = 1;
  input.SbSize = BLOCK_128X128;
  input.MiCols = 44;
  input.MiRows = 36;
  input.MiColStarts = {0, 44};
  input.MiRowStarts = {0, 36};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  auto gdf = Av2FilterParamsParser::ParseGdfParams(&bit_buffer, input);
  // fuzzer::conv: end

  ASSERT_TRUE(gdf != nullptr);

  EXPECT_EQ(1, gdf->gdf_frame_enable);
  EXPECT_EQ(128, gdf->GdfBlkSize);
  EXPECT_TRUE(gdf->gdf_per_block_coded);
  EXPECT_EQ(1, gdf->gdf_per_block);
  EXPECT_EQ(3, gdf->gdf_pic_qc_idx);
  EXPECT_EQ(0, gdf->gdf_pic_scale_idx);
  EXPECT_EQ(1, gdf->GdfPixScale);
}

}  // namespace av2obu
