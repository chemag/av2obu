/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

// This file was auto-generated using fuzz/converter.py from
// av2_tile_info_parser_unittest.cc.
// Do not edit directly.

#include "av2_tile_info_parser.h"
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
  Av2TileInfoParser::TileParamsInput input;
  input.frame_width = 176;
  input.frame_height = 144;
  input.uniform_sb_size = BLOCK_64X64;
  input.sb_size = BLOCK_64X64;
  BitBuffer bit_buffer(data, size);
  auto tile_params = Av2TileInfoParser::ParseTileParams(&bit_buffer, input);
  }
  {
  const uint8_t seq_buffer[] = {
      // clang-format off
      0xd1
      // clang-format on
  };
  Av2TileInfoParser::TileParamsInput params_input;
  params_input.frame_width = 176;
  params_input.frame_height = 144;
  BitBuffer seq_bit_buffer(seq_buffer, sizeof(seq_buffer));
  auto seq_tile_params =
      Av2TileInfoParser::ParseTileParams(&seq_bit_buffer, params_input);
  Av2TileInfoParser::TileInfoInput input;
  input.frame_width = 176;
  input.frame_height = 144;
  input.mi_cols = 44;
  input.mi_rows = 36;
  input.enable_avg_cdf = 1;
  input.avg_cdf_type = 1;
  input.seq_tile_info_present_flag = 1;
  input.seq_tile_params = seq_tile_params.get();
  auto tile_info =
      Av2TileInfoParser::ParseTileInfo(data, size, input);
  }
  return 0;
}
