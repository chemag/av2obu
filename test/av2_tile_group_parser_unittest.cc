/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_tile_group_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "av2_sequence_header_parser.h"
#include "rtc_common.h"

namespace av2obu {

class Av2TileGroupParserTest : public ::testing::Test {
 public:
  Av2TileGroupParserTest() {}
  ~Av2TileGroupParserTest() override {}
};

TEST_F(Av2TileGroupParserTest, TestClosedLoopKey) {
  // tile_group_obu( sz ) of a closed loop key frame (av2.tears.ivf:
  // 1920x800, the tile data is truncated)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xf0, 0x07, 0x28, 0x8f, 0xf7, 0xf7, 0xd7, 0xec,
      0x83, 0x4d, 0xa6, 0x70, 0x81, 0xc1, 0x0c, 0x2b,
      0x00, 0xfb, 0x54, 0x29, 0xb0, 0x02, 0xae, 0x89,
      0xaa, 0x1f, 0xd9, 0x1a, 0x49, 0x61, 0xb4, 0xbe,
      0x45, 0xa6, 0xdc, 0xbd, 0xa0, 0x3a, 0x6b, 0x76,
      0xd7, 0xbd, 0x5d, 0xbb, 0x4d, 0x6a, 0x41, 0x81,
      0x0a, 0x3d, 0xb0, 0x16, 0x4b, 0x3b, 0x93, 0x75,
      0xf1, 0xf6, 0xfe, 0xe0, 0x2b, 0x4b, 0x7c, 0xcb
      // clang-format on
  };

  // fuzzer::conv: begin
  const uint8_t seq_buffer[] = {
      // clang-format off
      0x80, 0x45, 0x00, 0x15, 0x3d, 0xff, 0x1f, 0x0f,
      0x98, 0x00, 0x00, 0x03, 0x9b, 0xb9, 0xa8, 0x26,
      0xaf, 0xc6, 0xef, 0xd4, 0x9b, 0x9a, 0xb4, 0x20
      // clang-format on
  };
  Av2XlayerContext context;
  context.sequence_headers[0] = Av2SequenceHeaderParser::ParseSequenceHeader(
      seq_buffer, sizeof(seq_buffer));
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  auto tile_group = Av2TileGroupParser::ParseTileGroup(
      &bit_buffer, bit_buffer.RemainingBitCount() / 8, OBU_CLOSED_LOOP_KEY, 0,
      0, 1, &context);
  // fuzzer::conv: end

  ASSERT_TRUE(tile_group != nullptr);

  EXPECT_EQ(1, tile_group->is_first_tile_group);
  EXPECT_EQ(1, tile_group->frame_header_present_flag);
  ASSERT_TRUE(tile_group->frame_header != nullptr);
  EXPECT_EQ(KEY_FRAME, tile_group->frame_header->FrameType);
  EXPECT_EQ(1, tile_group->NumTiles);
  EXPECT_EQ(0, tile_group->tg_start);
  EXPECT_EQ(0, tile_group->tg_end);
  EXPECT_THAT(tile_group->tile_size, ::testing::ElementsAreArray({47}));
  EXPECT_TRUE(tile_group->frame_complete);
  EXPECT_EQ(1, context.TileNum);
}

}  // namespace av2obu
