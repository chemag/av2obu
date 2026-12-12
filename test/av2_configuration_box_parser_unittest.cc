/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_configuration_box_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2ConfigurationBoxParserTest : public ::testing::Test {
 public:
  Av2ConfigurationBoxParserTest() {}
  ~Av2ConfigurationBoxParserTest() override {}
};

TEST_F(Av2ConfigurationBoxParserTest, TestTears) {
  // av2C payload of tears_400_avm.mp4 (extracted with extract_box.py)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x00, 0x00, 0x19, 0x04, 0x80, 0x45, 0x00, 0x15,
      0x3d, 0xff, 0x1f, 0x0f, 0x98, 0x00, 0x00, 0x03,
      0x9b, 0xb9, 0xa8, 0x26, 0xaf, 0xc6, 0xef, 0xd4,
      0x9b, 0x9a, 0xb4, 0x20
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2BitstreamParserState bitstream_parser_state;
  ParsingOptions parsing_options;
  auto configuration_box = Av2ConfigurationBoxParser::ParseConfigurationBox(
      buffer, arraysize(buffer), &bitstream_parser_state, parsing_options);
  // fuzzer::conv: end

  ASSERT_TRUE(configuration_box != nullptr);

  EXPECT_EQ(0, configuration_box->reserved1);
  EXPECT_EQ(0, configuration_box->version);
  EXPECT_EQ(0, configuration_box->config_obus_count_minus1);
  ASSERT_EQ(1, configuration_box->config_obus.size());
  const auto& obu = configuration_box->config_obus[0];
  EXPECT_EQ(OBU_SEQUENCE_HEADER, obu->obu_header->obu_type);
  ASSERT_TRUE(obu->sequence_header != nullptr);
  EXPECT_EQ(1919, obu->sequence_header->max_frame_width_minus_1);
  EXPECT_EQ(799, obu->sequence_header->max_frame_height_minus_1);
  // the sequence header is in the bitstream parser state
  ASSERT_TRUE(bitstream_parser_state.sequence_header != nullptr);
}

TEST_F(Av2ConfigurationBoxParserTest, TestBadVersion) {
  // an av2C with version 1 (the av2.420.8bit.av2c payload, edited)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x01, 0x00, 0x18, 0x04, 0x80, 0x0a, 0x00, 0x1d,
      0xeb, 0xe3, 0xc1, 0xe6, 0x00, 0x00, 0x00, 0xe6,
      0xee, 0x68, 0x09, 0xab, 0xf3, 0xbb, 0xf5, 0x26,
      0xe6, 0x56, 0x84
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2BitstreamParserState bitstream_parser_state;
  ParsingOptions parsing_options;
  auto configuration_box = Av2ConfigurationBoxParser::ParseConfigurationBox(
      buffer, arraysize(buffer), &bitstream_parser_state, parsing_options);
  // fuzzer::conv: end

  EXPECT_TRUE(configuration_box == nullptr);
}

}  // namespace av2obu
