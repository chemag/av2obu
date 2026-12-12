/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_buffer_removal_timing_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

// Parse the buffer removal timing OBU from the supplied buffer.
std::unique_ptr<Av2BufferRemovalTimingParser::BufferRemovalTimingState>
Av2BufferRemovalTimingParser::ParseBufferRemovalTiming(const uint8_t* data,
                                                       size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseBufferRemovalTiming(&bit_buffer);
}

std::unique_ptr<Av2BufferRemovalTimingParser::BufferRemovalTimingState>
Av2BufferRemovalTimingParser::ParseBufferRemovalTiming(BitBuffer* bb) noexcept {
  // AV2 buffer_removal_timing_obu() parser.
  // Section 5.12 ("Buffer removal timing OBU syntax") of the AV2 spec.
  auto brt = std::make_unique<BufferRemovalTimingState>();

  // br_ops_dependent_flag  f(1)
  if (!ReadF(bb, 1, brt->br_ops_dependent_flag)) {
    return nullptr;
  }
  if (brt->br_ops_dependent_flag) {
    // br_ops_id  f(4)
    // br_ops_cnt[ br_ops_id ]  f(3)
    if (!ReadF(bb, 4, brt->br_ops_id) || !ReadF(bb, 3, brt->br_ops_cnt)) {
      return nullptr;
    }
    for (uint32_t i = 0; i < brt->br_ops_cnt; i++) {
      // br_decoder_model_present_op_flag[ br_ops_id ][ i ]  f(1)
      uint32_t present;
      uint32_t time_op = 0;
      if (!ReadF(bb, 1, present)) {
        return nullptr;
      }
      if (present) {
        // br_time_op[ br_ops_id ][ i ]  rg(4)
        if (!ReadRg(bb, 4, time_op)) {
          return nullptr;
        }
      }
      brt->br_decoder_model_present_op_flag.push_back(present);
      brt->br_time_op.push_back(time_op);
    }
  } else {
    // br_time  rg(4)
    if (!ReadRg(bb, 4, brt->br_time)) {
      return nullptr;
    }
  }
  return brt;
}

#ifdef FDUMP_DEFINE
void Av2BufferRemovalTimingParser::BufferRemovalTimingState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "buffer_removal_timing_obu {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "br_ops_dependent_flag: %" PRIu32, br_ops_dependent_flag);
  if (br_ops_dependent_flag) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "br_ops_id: %" PRIu32, br_ops_id);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "br_ops_cnt: %" PRIu32, br_ops_cnt);
    fdump_uint32_vector(outfp, indent_level, "br_decoder_model_present_op_flag",
                        br_decoder_model_present_op_flag);
    fdump_uint32_vector(outfp, indent_level, "br_time_op", br_time_op);
  } else {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "br_time: %" PRIu32, br_time);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
