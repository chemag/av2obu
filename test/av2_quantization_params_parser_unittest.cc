/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_quantization_params_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2QuantizationParamsParserTest : public ::testing::Test {
 public:
  Av2QuantizationParamsParserTest() {}
  ~Av2QuantizationParamsParserTest() override {}
};

TEST_F(Av2QuantizationParamsParserTest, TestSample10bit) {
  // quantization_params() of a key frame (av2.420.10bit.ivf:
  // avmenc, 10-bit, equal_ac_dc_q)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x24, 0x01, 0x14, 0xd2
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2QuantizationParamsParser::QuantizationParamsInput input;
  input.BitDepth = 10;
  input.NumPlanes = 3;
  input.equal_ac_dc_q = 1;
  auto quantization_params =
      Av2QuantizationParamsParser::ParseQuantizationParams(
          buffer, arraysize(buffer), input);
  // fuzzer::conv: end

  ASSERT_TRUE(quantization_params != nullptr);

  EXPECT_EQ(72, quantization_params->base_q_idx);
  EXPECT_FALSE(quantization_params->y_dc_read);
  EXPECT_FALSE(quantization_params->u_ac_read);
  EXPECT_EQ(0, quantization_params->DeltaQUAc);
}

TEST_F(Av2QuantizationParamsParserTest, TestDeltas) {
  // quantization_params() with all the delta quantizers coded
  // (hand-made: base_q_idx 100, then DeltaQYDc 3, diff_uv_delta 1,
  // DeltaQUDc -2, DeltaQUAc not coded, DeltaQVDc 5, DeltaQVAc -1)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x64, 0x83, 0xff, 0x21, 0x7f, 0xc0
      // clang-format on
  };

  // fuzzer::conv: begin
  Av2QuantizationParamsParser::QuantizationParamsInput input;
  input.BitDepth = 8;
  input.NumPlanes = 3;
  input.y_dc_delta_q_enabled = 1;
  input.uv_dc_delta_q_enabled = 1;
  input.uv_ac_delta_q_enabled = 1;
  input.separate_uv_delta_q = 1;
  auto quantization_params =
      Av2QuantizationParamsParser::ParseQuantizationParams(
          buffer, arraysize(buffer), input);
  // fuzzer::conv: end

  ASSERT_TRUE(quantization_params != nullptr);

  EXPECT_EQ(100, quantization_params->base_q_idx);
  EXPECT_EQ(3, quantization_params->DeltaQYDc);
  EXPECT_EQ(1, quantization_params->diff_uv_delta);
  EXPECT_EQ(-2, quantization_params->DeltaQUDc);
  EXPECT_EQ(0, quantization_params->delta_coded_u_ac);
  EXPECT_EQ(0, quantization_params->DeltaQUAc);
  EXPECT_EQ(5, quantization_params->DeltaQVDc);
  EXPECT_EQ(-1, quantization_params->DeltaQVAc);
}

}  // namespace av2obu
