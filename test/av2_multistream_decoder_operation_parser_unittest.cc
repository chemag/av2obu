/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_multistream_decoder_operation_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2MultistreamDecoderOperationParserTest : public ::testing::Test {
 public:
  Av2MultistreamDecoderOperationParserTest() {}
  ~Av2MultistreamDecoderOperationParserTest() override {}
};

TEST_F(Av2MultistreamDecoderOperationParserTest, TestSample) {
  // multistream_decoder_operation_obu (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x00, 0x08, 0x40, 0x00, 0x02, 0x00, 0x30
      // clang-format on
  };

  // fuzzer::conv: begin
  auto msdo =
      Av2MultistreamDecoderOperationParser::ParseMultistreamDecoderOperation(
          buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(msdo != nullptr);

  EXPECT_EQ(0, msdo->num_streams_minus_2);
  EXPECT_EQ(0, msdo->multistream_profile_idc);
  EXPECT_EQ(1, msdo->multistream_level_idx);
  EXPECT_EQ(0, msdo->multistream_tier);
  EXPECT_EQ(0, msdo->multistream_even_allocation_flag);
  EXPECT_EQ(1, msdo->multistream_large_picture_idc);
  EXPECT_EQ(1, msdo->multistream_doh_constraint_flag);
  ASSERT_EQ(2, msdo->sub_streams.size());
  EXPECT_EQ(0, msdo->sub_streams[0].sub_xlayer_id);
  EXPECT_EQ(1, msdo->sub_streams[1].sub_xlayer_id);
}

}  // namespace av2obu
