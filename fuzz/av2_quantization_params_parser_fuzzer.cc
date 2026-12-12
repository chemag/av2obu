/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

// This file was auto-generated using fuzz/converter.py from
// av2_quantization_params_parser_unittest.cc.
// Do not edit directly.

#include "av2_quantization_params_parser.h"
#include "av2_common.h"
#include "rtc_common.h"


// libfuzzer infra to test the fuzz target
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  // the code below is copied verbatim out of a unit test, where it sits
  // inside "namespace av2obu", and so refers to the project's types
  // unqualified. This entry point cannot: it has to be extern "C" at
  // global scope. Pull the namespace in rather than qualifying each name,
  // which would mean keeping a list of them here.
  using namespace av2obu;  // NOLINT(build/namespaces)
  // a test with no fuzzer::conv markers converts to an empty body
  (void)data;
  (void)size;
  {
  Av2QuantizationParamsParser::QuantizationParamsInput input;
  input.BitDepth = 10;
  input.NumPlanes = 3;
  input.equal_ac_dc_q = 1;
  auto quantization_params =
      Av2QuantizationParamsParser::ParseQuantizationParams(
          data, size, input);
  }
  {
  Av2QuantizationParamsParser::QuantizationParamsInput input;
  input.BitDepth = 8;
  input.NumPlanes = 3;
  input.y_dc_delta_q_enabled = 1;
  input.uv_dc_delta_q_enabled = 1;
  input.uv_ac_delta_q_enabled = 1;
  input.separate_uv_delta_q = 1;
  auto quantization_params =
      Av2QuantizationParamsParser::ParseQuantizationParams(
          data, size, input);
  }
  return 0;
}
