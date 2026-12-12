/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

// This file was auto-generated using fuzz/converter.py from
// av2_obu_parser_unittest.cc.
// Do not edit directly.

#include "av2_obu_parser.h"
#include "av2_bitstream_parser_state.h"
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
  Av2BitstreamParserState bitstream_parser_state;
  ParsingOptions parsing_options;
  auto obu = Av2ObuParser::ParseObu(data, size,
                                    &bitstream_parser_state, parsing_options);
  }
  {
  const uint8_t seq_buffer[] = {
      // clang-format off
      0x04, 0x80, 0x45, 0x00, 0x15, 0x3d, 0xff, 0x1f,
      0x0f, 0x98, 0x00, 0x00, 0x03, 0x9b, 0xb9, 0xa8,
      0x26, 0xaf, 0xc6, 0xef, 0xd4, 0x9b, 0x9a, 0xb4,
      0x20
      // clang-format on
  };
  Av2BitstreamParserState bitstream_parser_state;
  ParsingOptions parsing_options;
  auto seq_obu = Av2ObuParser::ParseObu(
      seq_buffer, sizeof(seq_buffer), &bitstream_parser_state, parsing_options);
  auto obu = Av2ObuParser::ParseObu(data, size,
                                    &bitstream_parser_state, parsing_options);
  }
  return 0;
}
