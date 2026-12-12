/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

// This file was auto-generated using fuzz/converter.py from
// av2_filter_params_parser_unittest.cc.
// Do not edit directly.

#include "av2_filter_params_parser.h"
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
  Av2FilterParamsParser::FilterParamsInput input;
  input.FrameType = INTER_FRAME;
  input.NumPlanes = 3;
  input.enable_df_sub_pu = 1;
  input.df_par_bits_minus_2 = 1;
  BitBuffer bit_buffer(data, size);
  auto df =
      Av2FilterParamsParser::ParseDeblockingFilterParams(&bit_buffer, input);
  }
  {
  Av2FilterParamsParser::FilterParamsInput input;
  input.FrameType = KEY_FRAME;
  input.NumPlanes = 3;
  input.enable_cdef = 1;
  input.CdefOnSkipTxfm = CDEF_ON_SKIP_TXFM_ALWAYS_ON;
  BitBuffer bit_buffer(data, size);
  auto cdef = Av2FilterParamsParser::ParseCdefParams(&bit_buffer, input);
  }
  {
  Av2FilterParamsParser::FilterParamsInput input;
  input.FrameType = KEY_FRAME;
  input.enable_gdf = 1;
  input.SbSize = BLOCK_128X128;
  input.MiCols = 44;
  input.MiRows = 36;
  input.MiColStarts = {0, 44};
  input.MiRowStarts = {0, 36};
  BitBuffer bit_buffer(data, size);
  auto gdf = Av2FilterParamsParser::ParseGdfParams(&bit_buffer, input);
  }
  return 0;
}
