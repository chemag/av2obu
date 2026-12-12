/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_obu_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2ObuParserTest : public ::testing::Test {
 public:
  Av2ObuParserTest() {}
  ~Av2ObuParserTest() override {}
};

TEST_F(Av2ObuParserTest, TestTemporalDelimiter) {
  // a temporal delimiter OBU (av2.tears.ivf)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x08
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2BitstreamParserState bitstream_parser_state;
  ParsingOptions parsing_options;
  auto obu = Av2ObuParser::ParseObu(buffer, arraysize(buffer),
                                    &bitstream_parser_state, parsing_options);
  // fuzzer::conv: end

  ASSERT_TRUE(obu != nullptr);

  EXPECT_EQ(OBU_TEMPORAL_DELIMITER, obu->obu_header->obu_type);
  EXPECT_EQ(0, obu->obu_payload_size);
  EXPECT_TRUE(obu->payload_parsed);
}

TEST_F(Av2ObuParserTest, TestSequenceHeaderAndKeyFrame) {
  // a sequence header OBU, then a closed loop key frame OBU (with its
  // tile data truncated) (av2.tears.ivf)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x10, 0xf0, 0x07, 0x28, 0x8f, 0xf7, 0xf7, 0xd7,
      0xec, 0x83, 0x4d, 0xa6, 0x70, 0x81, 0xc1, 0x0c,
      0x2b, 0x00, 0xfb, 0x54, 0x29, 0xb0, 0x02, 0xae,
      0x89, 0xaa, 0x1f, 0xd9, 0x1a, 0x49, 0x61, 0xb4,
      0xbe, 0x45, 0xa6, 0xdc, 0xbd, 0xa0, 0x3a, 0x6b,
      0x76, 0xd7, 0xbd, 0x5d, 0xbb, 0x4d, 0x6a, 0x41,
      0x81, 0x0a, 0x3d, 0xb0, 0x16, 0x4b, 0x3b, 0x93,
      0x75, 0xf1, 0xf6, 0xfe, 0xe0, 0x2b, 0x4b, 0x7c,
      0xcb
      // clang-format on
  };

  // fuzzer::conv: begin
  const uint8_t seq_buffer[] = {
      // clang-format off
      0x04, 0x80, 0x45, 0x00, 0x15, 0x3d, 0xff, 0x1f,
      0x0f, 0x98, 0x00, 0x00, 0x03, 0x9b, 0xb9, 0xa8,
      0x26, 0xaf, 0xc6, 0xef, 0xd4, 0x9b, 0x9a, 0xb4,
      0x20
      // clang-format on
  };
  Av2BitstreamParserState bitstream_parser_state;
  ParsingOptions parsing_options;
  auto seq_obu = Av2ObuParser::ParseObu(
      seq_buffer, sizeof(seq_buffer), &bitstream_parser_state, parsing_options);
  auto obu = Av2ObuParser::ParseObu(buffer, arraysize(buffer),
                                    &bitstream_parser_state, parsing_options);
  // fuzzer::conv: end

  ASSERT_TRUE(obu != nullptr);

  ASSERT_TRUE(seq_obu != nullptr);
  EXPECT_TRUE(seq_obu->payload_parsed);
  ASSERT_TRUE(seq_obu->sequence_header != nullptr);
  EXPECT_EQ(1919, seq_obu->sequence_header->max_frame_width_minus_1);
  EXPECT_EQ(0, seq_obu->obu_extension_flag);
  EXPECT_EQ(OBU_CLOSED_LOOP_KEY, obu->obu_header->obu_type);
  EXPECT_TRUE(obu->payload_parsed);
  ASSERT_TRUE(obu->tile_group != nullptr);
  ASSERT_TRUE(obu->tile_group->frame_header != nullptr);
  EXPECT_EQ(1920, obu->tile_group->frame_header->FrameWidth);
  EXPECT_TRUE(obu->tile_group->frame_complete);
  EXPECT_EQ(0, bitstream_parser_state.FirstPictureInTU);
}

TEST_F(Av2ObuParserTest, TestPadding) {
  // a padding OBU (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x64, 0xa5, 0xa5, 0xa5, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2BitstreamParserState bitstream_parser_state;
  ParsingOptions parsing_options;
  auto obu = Av2ObuParser::ParseObu(buffer, arraysize(buffer),
                                    &bitstream_parser_state, parsing_options);
  // fuzzer::conv: end

  ASSERT_TRUE(obu != nullptr);

  EXPECT_EQ(OBU_PADDING, obu->obu_header->obu_type);
  EXPECT_EQ(3, obu->obu_padding_length);
  EXPECT_TRUE(obu->payload_parsed);
}

TEST_F(Av2ObuParserTest, TestGlobalLayerConfigRecord) {
  // a global layer configuration record OBU (av2.config.ivf:
  // hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xc0, 0x1f, 0x20, 0x00, 0x00, 0x00, 0x7a, 0x00,
      0x00, 0x00, 0x20, 0x00, 0x04, 0x10, 0xe0, 0x16,
      0x20, 0x24, 0x75, 0xb9, 0x42, 0x80, 0x10, 0xd0,
      0x10, 0x00, 0x02, 0x01, 0x00, 0x00, 0x40
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2BitstreamParserState bitstream_parser_state;
  ParsingOptions parsing_options;
  auto obu = Av2ObuParser::ParseObu(buffer, arraysize(buffer),
                                    &bitstream_parser_state, parsing_options);
  // fuzzer::conv: end

  ASSERT_TRUE(obu != nullptr);

  EXPECT_EQ(OBU_LAYER_CONFIGURATION_RECORD, obu->obu_header->obu_type);
  EXPECT_EQ(kGlobalXlayerId, obu->obu_header->obu_xlayer_id);
  ASSERT_TRUE(obu->layer_config_record != nullptr);
  EXPECT_EQ(1, obu->layer_config_record->is_global);
  EXPECT_EQ(0, obu->obu_extension_flag);
  EXPECT_TRUE(obu->payload_parsed);
}

}  // namespace av2obu
