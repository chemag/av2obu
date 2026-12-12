/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_multi_frame_header_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2MultiFrameHeaderParserTest : public ::testing::Test {
 public:
  Av2MultiFrameHeaderParserTest() {}
  ~Av2MultiFrameHeaderParserTest() override {}
};

TEST_F(Av2MultiFrameHeaderParserTest, TestSample) {
  // multi_frame_header_obu (av2.mfh.ivf)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xc2
      // clang-format on
  };

  // fuzzer::conv: begin
  auto mfh = Av2MultiFrameHeaderParser::ParseMultiFrameHeader(
      buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(mfh != nullptr);

  EXPECT_EQ(0, mfh->mfh_seq_header_id);
  EXPECT_EQ(0, mfh->mfh_id_minus_1);
  EXPECT_EQ(0, mfh->mfh_frame_size_present_flag);
  EXPECT_EQ(0, mfh->mfh_deblocking_filter_update);
  EXPECT_EQ(0, mfh->mfh_seg_info_present_flag);
}

}  // namespace av2obu
