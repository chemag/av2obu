/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_tile_info_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2TileInfoParserTest : public ::testing::Test {
 public:
  Av2TileInfoParserTest() {}
  ~Av2TileInfoParserTest() override {}
};

TEST_F(Av2TileInfoParserTest, TestTileParams) {
  // tile_params() of a sequence header (av2.tiles.ivf: avmenc
  // --tile-columns=1 --tile-rows=1)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xd1
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2TileInfoParser::TileParamsInput input;
  input.frame_width = 176;
  input.frame_height = 144;
  input.uniform_sb_size = BLOCK_64X64;
  input.sb_size = BLOCK_64X64;
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  auto tile_params = Av2TileInfoParser::ParseTileParams(&bit_buffer, input);
  // fuzzer::conv: end

  ASSERT_TRUE(tile_params != nullptr);

  EXPECT_EQ(1, tile_params->uniform_tile_spacing_flag);
  EXPECT_EQ(1, tile_params->increment_tile_cols_log2_count);
  EXPECT_EQ(1, tile_params->increment_tile_rows_log2_count);
  EXPECT_EQ(2, tile_params->TileCols);
  EXPECT_EQ(2, tile_params->TileRows);
  EXPECT_THAT(tile_params->SbColStarts, ::testing::ElementsAreArray({0, 1}));
  EXPECT_THAT(tile_params->SbRowStarts, ::testing::ElementsAreArray({0, 1}));
}

TEST_F(Av2TileInfoParserTest, TestTileInfoReuse) {
  // tile_info() of a key frame (av2.tiles.ivf: avmenc
  // --tile-columns=1 --tile-rows=1), reusing the sequence tile
  // params (TestTileParams)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xcc
      // clang-format on
  };

  // fuzzer::conv: begin
  const uint8_t seq_buffer[] = {
      // clang-format off
      0xd1
      // clang-format on
  };
  Av2TileInfoParser::TileParamsInput params_input;
  params_input.frame_width = 176;
  params_input.frame_height = 144;
  BitBuffer seq_bit_buffer(seq_buffer, sizeof(seq_buffer));
  auto seq_tile_params =
      Av2TileInfoParser::ParseTileParams(&seq_bit_buffer, params_input);
  Av2TileInfoParser::TileInfoInput input;
  input.frame_width = 176;
  input.frame_height = 144;
  input.mi_cols = 44;
  input.mi_rows = 36;
  input.enable_avg_cdf = 1;
  input.avg_cdf_type = 1;
  input.seq_tile_info_present_flag = 1;
  input.seq_tile_params = seq_tile_params.get();
  auto tile_info =
      Av2TileInfoParser::ParseTileInfo(buffer, arraysize(buffer), input);
  // fuzzer::conv: end

  ASSERT_TRUE(tile_info != nullptr);

  EXPECT_EQ(1, tile_info->reuse_tile_info);
  EXPECT_EQ(2, tile_info->TileCols);
  EXPECT_EQ(2, tile_info->TileRows);
  EXPECT_EQ(3, tile_info->tile_size_bytes_minus_1);
  EXPECT_EQ(4, tile_info->TileSizeBytes);
  EXPECT_THAT(tile_info->MiColStarts, ::testing::ElementsAreArray({0, 16, 44}));
  EXPECT_THAT(tile_info->MiRowStarts, ::testing::ElementsAreArray({0, 16, 36}));
}

}  // namespace av2obu
