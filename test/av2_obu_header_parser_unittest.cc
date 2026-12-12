/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_obu_header_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2ObuHeaderParserTest : public ::testing::Test {
 public:
  Av2ObuHeaderParserTest() {}
  ~Av2ObuHeaderParserTest() override {}
};

TEST_F(Av2ObuHeaderParserTest, TestTemporalDelimiter) {
  // obu_header() of a temporal delimiter (av2.420.8bit.ivf)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x08
      // clang-format on
  };

  // fuzzer::conv: begin
  auto obu_header =
      Av2ObuHeaderParser::ParseObuHeader(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(obu_header != nullptr);

  EXPECT_EQ(0, obu_header->obu_header_extension_flag);
  EXPECT_EQ(OBU_TEMPORAL_DELIMITER, obu_header->obu_type);
  EXPECT_EQ(0, obu_header->obu_tlayer_id);
  // inferred: the temporal delimiter is in the global extended layer
  EXPECT_EQ(0, obu_header->obu_mlayer_id);
  EXPECT_EQ(kGlobalXlayerId, obu_header->obu_xlayer_id);
}

TEST_F(Av2ObuHeaderParserTest, TestSequenceHeader) {
  // obu_header() of a sequence header (av2.420.8bit.ivf)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x04
      // clang-format on
  };

  // fuzzer::conv: begin
  auto obu_header =
      Av2ObuHeaderParser::ParseObuHeader(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(obu_header != nullptr);

  EXPECT_EQ(0, obu_header->obu_header_extension_flag);
  EXPECT_EQ(OBU_SEQUENCE_HEADER, obu_header->obu_type);
  EXPECT_EQ(0, obu_header->obu_tlayer_id);
  EXPECT_EQ(0, obu_header->obu_mlayer_id);
  EXPECT_EQ(0, obu_header->obu_xlayer_id);
}

TEST_F(Av2ObuHeaderParserTest, TestExtension) {
  // obu_header() with obu_header_extension_flag: a global layer
  // configuration record (av2.config.ivf)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xc0, 0x1f
      // clang-format on
  };

  // fuzzer::conv: begin
  auto obu_header =
      Av2ObuHeaderParser::ParseObuHeader(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(obu_header != nullptr);

  EXPECT_EQ(1, obu_header->obu_header_extension_flag);
  EXPECT_EQ(OBU_LAYER_CONFIGURATION_RECORD, obu_header->obu_type);
  EXPECT_EQ(0, obu_header->obu_tlayer_id);
  EXPECT_EQ(0, obu_header->obu_mlayer_id);
  EXPECT_EQ(kGlobalXlayerId, obu_header->obu_xlayer_id);
}

}  // namespace av2obu
