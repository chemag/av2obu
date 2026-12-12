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

}  // namespace av2obu
