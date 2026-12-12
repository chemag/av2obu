/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_bitstream_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2BitstreamParserTest : public ::testing::Test {
 public:
  Av2BitstreamParserTest() {}
  ~Av2BitstreamParserTest() override {}
};

TEST_F(Av2BitstreamParserTest, TestTemporalUnit) {
  // the first temporal unit of av2.tears.ivf (temporal delimiter,
  // sequence header, and closed loop key frame, with its tile data
  // truncated), in the length delimited bitstream format
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x01, 0x08, 0x19, 0x04, 0x80, 0x45, 0x00, 0x15,
      0x3d, 0xff, 0x1f, 0x0f, 0x98, 0x00, 0x00, 0x03,
      0x9b, 0xb9, 0xa8, 0x26, 0xaf, 0xc6, 0xef, 0xd4,
      0x9b, 0x9a, 0xb4, 0x20, 0xc1, 0x80, 0x00, 0x10,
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
  ParsingOptions parsing_options;
  auto bitstream = Av2BitstreamParser::ParseBitstream(buffer, arraysize(buffer),
                                                      parsing_options);
  // fuzzer::conv: end

  ASSERT_TRUE(bitstream != nullptr);

  ASSERT_EQ(3, bitstream->obus.size());
  EXPECT_EQ(0, bitstream->unparsed_length);
  EXPECT_EQ(OBU_TEMPORAL_DELIMITER, bitstream->obus[0]->obu_header->obu_type);
  EXPECT_EQ(OBU_SEQUENCE_HEADER, bitstream->obus[1]->obu_header->obu_type);
  EXPECT_EQ(OBU_CLOSED_LOOP_KEY, bitstream->obus[2]->obu_header->obu_type);
  EXPECT_EQ(0, bitstream->obus[0]->offset);
  EXPECT_EQ(2, bitstream->obus[1]->offset);
  EXPECT_EQ(28, bitstream->obus[2]->offset);
  EXPECT_EQ(25, bitstream->obus[1]->num_bytes_in_obu);
  for (const auto& obu : bitstream->obus) {
    EXPECT_TRUE(obu->payload_parsed);
  }
}

TEST_F(Av2BitstreamParserTest, TestInterFrameWithoutReferences) {
  // a temporal delimiter, the sequence header, and the first inter frame
  // of av2.420.8bit.obu, without the key frame before it, so that no
  // reference slot is valid when the inter frame derives its references
  // (an empty list of reference scores). bubble_sort_ref_scores() used to
  // decrement its loop bound past 0 on an empty list (an unsigned overflow
  // report in the fuzzers).
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x01, 0x08, 0x18, 0x04, 0x80, 0x0a, 0x00, 0x1d,
      0xeb, 0xe3, 0xc1, 0xe6, 0x00, 0x00, 0x00, 0xe6,
      0xee, 0x68, 0x09, 0xab, 0xf3, 0xbb, 0xf5, 0x26,
      0xe6, 0x56, 0x84, 0x0f, 0x1c, 0xf8, 0x00, 0xc8,
      0x50, 0x08, 0x60, 0xf0, 0x43, 0xc0, 0x20, 0x92,
      0xea, 0x3a, 0xa0
      // clang-format on
  };

  // fuzzer::conv: begin
  ParsingOptions parsing_options;
  auto bitstream = Av2BitstreamParser::ParseBitstream(buffer, arraysize(buffer),
                                                      parsing_options);
  // fuzzer::conv: end

  ASSERT_TRUE(bitstream != nullptr);

  ASSERT_EQ(3, bitstream->obus.size());
  EXPECT_EQ(0, bitstream->unparsed_length);
  EXPECT_EQ(OBU_TEMPORAL_DELIMITER, bitstream->obus[0]->obu_header->obu_type);
  EXPECT_EQ(OBU_SEQUENCE_HEADER, bitstream->obus[1]->obu_header->obu_type);
  EXPECT_EQ(OBU_REGULAR_TILE_GROUP, bitstream->obus[2]->obu_header->obu_type);
  ASSERT_TRUE(bitstream->obus[2]->tile_group != nullptr);
  const auto& frame_header = bitstream->obus[2]->tile_group->frame_header;
  ASSERT_TRUE(frame_header != nullptr);
  EXPECT_EQ(INTER_FRAME, frame_header->FrameType);
  EXPECT_EQ(176, frame_header->FrameWidth);
  EXPECT_EQ(144, frame_header->FrameHeight);
  // no valid reference slot, so no reference
  EXPECT_EQ(0, frame_header->NumTotalRefs);
}

TEST_F(Av2BitstreamParserTest, TestInvalidCroppingWindow) {
  // the first temporal unit of av2.crop.ivf (with the key frame tile data
  // truncated), with the sequence cropping window offsets changed to 100
  // (left and right, for a maximum width of 176) and 80 (top and bottom,
  // for a maximum height of 144). Each offset is valid (Section 6.4.1),
  // but the window is inverted, and Section 6.17.4.4 requires CropWidth and
  // CropHeight to be greater than 0. compute_image_size() used to compute
  // them in uint64_t, which wrapped (an unsigned overflow report in the
  // fuzzers): the frame header must now be rejected.
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x01, 0x08, 0x1f, 0x04, 0x80, 0x0a, 0x00, 0x1d,
      0xeb, 0xe3, 0xe0, 0x65, 0x03, 0x28, 0x14, 0x40,
      0xa2, 0x1e, 0x60, 0x00, 0x00, 0x0e, 0x6e, 0xe6,
      0x80, 0x9a, 0xbf, 0x3b, 0xbf, 0x52, 0x6e, 0x65,
      0x68, 0x40, 0xb1, 0x80, 0x00, 0x10, 0xe0, 0x05,
      0xc6, 0x00, 0x45, 0x04, 0x41, 0x53, 0x00, 0xf5,
      0x88, 0x77, 0xe6, 0xc5, 0x4c, 0x07, 0x37, 0xf2,
      0xc8, 0xcc, 0x9e, 0x1f, 0xd2, 0xd8, 0xf2, 0xb4,
      0x38, 0xa2, 0x33, 0x96, 0xc2, 0x0b, 0x96, 0x41,
      0xe0, 0x3c, 0x9e, 0x6b, 0x0a, 0x77, 0xae, 0x5e,
      0xef, 0xc6, 0x29, 0x6b, 0xdc, 0x4c
      // clang-format on
  };

  // fuzzer::conv: begin
  ParsingOptions parsing_options;
  auto bitstream = Av2BitstreamParser::ParseBitstream(buffer, arraysize(buffer),
                                                      parsing_options);
  // fuzzer::conv: end

  ASSERT_TRUE(bitstream != nullptr);

  ASSERT_EQ(3, bitstream->obus.size());
  EXPECT_EQ(OBU_SEQUENCE_HEADER, bitstream->obus[1]->obu_header->obu_type);
  ASSERT_TRUE(bitstream->obus[1]->payload_parsed);
  const auto& sequence_header = bitstream->obus[1]->sequence_header;
  ASSERT_TRUE(sequence_header != nullptr);
  EXPECT_EQ(175, sequence_header->max_frame_width_minus_1);
  EXPECT_EQ(143, sequence_header->max_frame_height_minus_1);
  EXPECT_EQ(1, sequence_header->seq_cropping_window_present_flag);
  EXPECT_EQ(100, sequence_header->seq_cropping_win_left_offset);
  EXPECT_EQ(100, sequence_header->seq_cropping_win_right_offset);
  EXPECT_EQ(80, sequence_header->seq_cropping_win_top_offset);
  EXPECT_EQ(80, sequence_header->seq_cropping_win_bottom_offset);
  EXPECT_EQ(OBU_CLOSED_LOOP_KEY, bitstream->obus[2]->obu_header->obu_type);
  EXPECT_FALSE(bitstream->obus[2]->payload_parsed);
}

}  // namespace av2obu
