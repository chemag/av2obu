/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_multistream_decoder_operation_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

// Parse the MSDO OBU from the supplied buffer.
std::unique_ptr<
    Av2MultistreamDecoderOperationParser::MultistreamDecoderOperationState>
Av2MultistreamDecoderOperationParser::ParseMultistreamDecoderOperation(
    const uint8_t* data, size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseMultistreamDecoderOperation(&bit_buffer);
}

std::unique_ptr<
    Av2MultistreamDecoderOperationParser::MultistreamDecoderOperationState>
Av2MultistreamDecoderOperationParser::ParseMultistreamDecoderOperation(
    BitBuffer* bb) noexcept {
  // AV2 multistream_decoder_operation_obu() parser.
  // Section 5.6 ("Multi Stream Decoder Operation OBU syntax") of the AV2
  // spec.
  auto msdo = std::make_unique<MultistreamDecoderOperationState>();

  if (!ReadF(bb, 3, msdo->num_streams_minus_2) ||
      !ReadF(bb, 5, msdo->multistream_profile_idc) ||
      !ReadF(bb, 5, msdo->multistream_level_idx) ||
      !ReadF(bb, 1, msdo->multistream_tier) ||
      !ReadF(bb, 1, msdo->multistream_even_allocation_flag)) {
    return nullptr;
  }
  if (!msdo->multistream_even_allocation_flag) {
    if (!ReadF(bb, 3, msdo->multistream_large_picture_idc)) {
      return nullptr;
    }
  }
  for (uint32_t i = 0; i < msdo->num_streams_minus_2 + 2; i++) {
    SubStream sub_stream;
    if (!ReadF(bb, 5, sub_stream.sub_xlayer_id) ||
        !ReadF(bb, 5, sub_stream.sub_stream_max_profile) ||
        !ReadF(bb, 5, sub_stream.sub_stream_max_level) ||
        !ReadF(bb, 1, sub_stream.sub_stream_max_tier)) {
      return nullptr;
    }
    msdo->sub_streams.push_back(sub_stream);
  }
  if (!ReadF(bb, 1, msdo->multistream_doh_constraint_flag)) {
    return nullptr;
  }
  return msdo;
}

#ifdef FDUMP_DEFINE
void Av2MultistreamDecoderOperationParser::MultistreamDecoderOperationState::
    fdump(FILE* outfp, int indent_level) const {
  fprintf(outfp, "multistream_decoder_operation_obu {");
  indent_level = indent_level_incr(indent_level);
#define FDUMP_FIELD(prefix, field)                                            \
  do {                                                                        \
    fdump_indent_level(outfp, indent_level);                                  \
    fprintf(outfp, #field ": %" PRIu32, static_cast<uint32_t>(prefix field)); \
  } while (0)

  FDUMP_FIELD(, num_streams_minus_2);
  FDUMP_FIELD(, multistream_profile_idc);
  FDUMP_FIELD(, multistream_level_idx);
  FDUMP_FIELD(, multistream_tier);
  FDUMP_FIELD(, multistream_even_allocation_flag);
  if (!multistream_even_allocation_flag) {
    FDUMP_FIELD(, multistream_large_picture_idc);
  }
  for (const auto& s : sub_streams) {
    FDUMP_FIELD(s., sub_xlayer_id);
    FDUMP_FIELD(s., sub_stream_max_profile);
    FDUMP_FIELD(s., sub_stream_max_level);
    FDUMP_FIELD(s., sub_stream_max_tier);
  }
  FDUMP_FIELD(, multistream_doh_constraint_flag);
#undef FDUMP_FIELD

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
