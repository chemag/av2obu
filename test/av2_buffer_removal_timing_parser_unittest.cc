/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_buffer_removal_timing_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2BufferRemovalTimingParserTest : public ::testing::Test {
 public:
  Av2BufferRemovalTimingParserTest() {}
  ~Av2BufferRemovalTimingParserTest() override {}
};

TEST_F(Av2BufferRemovalTimingParserTest, TestSampleOpsDependent) {
  // buffer_removal_timing_obu, operating point dependent (av2.config.ivf:
  // hand-made) fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x91, 0xe5, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto brt = Av2BufferRemovalTimingParser::ParseBufferRemovalTiming(
      buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(brt != nullptr);

  EXPECT_EQ(1, brt->br_ops_dependent_flag);
  EXPECT_EQ(2, brt->br_ops_id);
  EXPECT_EQ(1, brt->br_ops_cnt);
  EXPECT_THAT(brt->br_decoder_model_present_op_flag,
              ::testing::ElementsAreArray({1}));
  EXPECT_THAT(brt->br_time_op, ::testing::ElementsAreArray({37}));
}

TEST_F(Av2BufferRemovalTimingParserTest, TestSampleIndependent) {
  // buffer_removal_timing_obu (av2.metadata.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x4b
      // clang-format on
  };

  // fuzzer::conv: begin
  auto brt = Av2BufferRemovalTimingParser::ParseBufferRemovalTiming(
      buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(brt != nullptr);

  EXPECT_EQ(0, brt->br_ops_dependent_flag);
  EXPECT_EQ(21, brt->br_time);
}

}  // namespace av2obu
