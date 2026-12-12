/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_frame_header_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "av2_sequence_header_parser.h"
#include "rtc_common.h"

namespace av2obu {

class Av2FrameHeaderParserTest : public ::testing::Test {
 public:
  Av2FrameHeaderParserTest() {}
  ~Av2FrameHeaderParserTest() override {}
};

TEST_F(Av2FrameHeaderParserTest, TestClosedLoopKey) {
  // frame_header( 1 ) of a closed loop key frame tile group, after
  // is_first_tile_group (av2.tears.ivf: 1920x800, the tile data is
  // truncated)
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
  bit_buffer.ConsumeBits(1);
  auto frame_header = Av2FrameHeaderParser::ParseFrameHeader(
      &bit_buffer, OBU_CLOSED_LOOP_KEY, 0, 0, 1, &context);
  // fuzzer::conv: end

  ASSERT_TRUE(frame_header != nullptr);

  EXPECT_EQ(0, frame_header->cur_mfh_id);
  EXPECT_EQ(0, frame_header->seq_header_id_in_frame_header);
  EXPECT_EQ(KEY_FRAME, frame_header->FrameType);
  EXPECT_EQ(1, frame_header->FrameIsIntra);
  EXPECT_EQ(1, frame_header->immediate_output_frame);
  EXPECT_EQ(0, frame_header->frame_size_override_flag);
  EXPECT_EQ(0, frame_header->OrderHint);
  EXPECT_EQ(255, frame_header->refresh_frame_flags);
  EXPECT_EQ(1920, frame_header->FrameWidth);
  EXPECT_EQ(800, frame_header->FrameHeight);
  EXPECT_EQ(480, frame_header->MiCols);
  EXPECT_EQ(200, frame_header->MiRows);
  EXPECT_EQ(1, frame_header->allow_intrabc);
  EXPECT_EQ(1, frame_header->allow_global_intrabc);
  EXPECT_EQ(1, frame_header->allow_local_intrabc);
  ASSERT_TRUE(frame_header->quantization_params != nullptr);
  EXPECT_EQ(81, frame_header->quantization_params->base_q_idx);
  ASSERT_TRUE(frame_header->cdef_params != nullptr);
  EXPECT_EQ(8, frame_header->cdef_params->CdefStrengths);
  ASSERT_TRUE(frame_header->gdf_params != nullptr);
  EXPECT_EQ(2, frame_header->gdf_params->gdf_pic_scale_idx);
  EXPECT_EQ(0, frame_header->CodedLossless);
  EXPECT_EQ(TX_MODE_LARGEST, frame_header->TxMode);
  EXPECT_EQ(0, frame_header->NumTotalRefs);
  // the closed loop key frame invalidates the reference slots
  EXPECT_EQ(0, context.refs[0].RefValid);
}

}  // namespace av2obu
