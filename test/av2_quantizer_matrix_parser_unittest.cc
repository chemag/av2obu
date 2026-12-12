/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_quantizer_matrix_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2QuantizerMatrixParserTest : public ::testing::Test {
 public:
  Av2QuantizerMatrixParserTest() {}
  ~Av2QuantizerMatrixParserTest() override {}
};

TEST_F(Av2QuantizerMatrixParserTest, TestSample) {
  // quantizer_matrix_obu (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x00, 0x13, 0x5a, 0x69, 0xa4, 0x9b, 0x49, 0xa4,
      0xd2, 0x69, 0xa4, 0xd2, 0x69, 0x36, 0x92, 0x4e,
      0x34, 0x9a, 0x4d, 0x26, 0x90, 0x12, 0x5a, 0x4d,
      0x26, 0x93, 0x48, 0x09, 0x33, 0x49, 0xa4, 0xd2,
      0x69, 0x01, 0x26, 0x34, 0x9a, 0x4d, 0x26, 0x90,
      0x12, 0x78
      // clang-format on
  };

  // fuzzer::conv: begin
  auto qm =
      Av2QuantizerMatrixParser::ParseQuantizerMatrix(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(qm != nullptr);

  EXPECT_EQ(9, qm->qm_bit_map);
  EXPECT_EQ(1, qm->qm_chroma_info_present_flag);
  ASSERT_EQ(2, qm->levels.size());
  EXPECT_EQ(0, qm->levels[0].qm_is_default_flag);
  EXPECT_EQ(1, qm->levels[1].qm_is_default_flag);
  ASSERT_EQ(9, qm->levels[0].user_defined_qms.size());
  const auto& sym = qm->levels[0].user_defined_qms[0];
  EXPECT_EQ(1, sym.qm_8x8_is_symmetric);
  // the 8x8 matrix is symmetric
  for (uint32_t i = 0; i < 8; i++) {
    for (uint32_t j = 0; j < 8; j++) {
      EXPECT_EQ(sym.UserQm[i][j], sym.UserQm[j][i]);
    }
  }
  // the 4x8 luma matrix is the transpose of the 8x4 one
  const auto& qm8x4 = qm->levels[0].user_defined_qms[3];
  const auto& qm4x8 = qm->levels[0].user_defined_qms[6];
  EXPECT_EQ(1, qm4x8.qm_4x8_is_transpose_of_8x4);
  for (uint32_t i = 0; i < 8; i++) {
    for (uint32_t j = 0; j < 4; j++) {
      EXPECT_EQ(qm8x4.UserQm[j][i], qm4x8.UserQm[i][j]);
    }
  }
}

}  // namespace av2obu
