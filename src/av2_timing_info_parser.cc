/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_timing_info_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

// Parse the timing info from the supplied buffer.
std::unique_ptr<Av2TimingInfoParser::TimingInfoState>
Av2TimingInfoParser::ParseTimingInfo(const uint8_t* data,
                                     size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseTimingInfo(&bit_buffer);
}

std::unique_ptr<Av2TimingInfoParser::TimingInfoState>
Av2TimingInfoParser::ParseTimingInfo(BitBuffer* bit_buffer) noexcept {
  // AV2 timing_info() parser.
  // Section 5.4.12 ("Timing info syntax") of the AV2 spec.
  auto timing_info = std::make_unique<TimingInfoState>();

  // num_units_in_display_tick  f(32)
  if (!ReadF(bit_buffer, 32, timing_info->num_units_in_display_tick)) {
    return nullptr;
  }
  // Section 6.4.12: "It is a requirement of bitstream conformance that
  // num_units_in_display_tick is greater than 0."
  if (timing_info->num_units_in_display_tick == 0) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid num_units_in_display_tick: 0\n");
#endif  // FPRINT_ERRORS
    return nullptr;
  }

  // time_scale  f(32)
  if (!ReadF(bit_buffer, 32, timing_info->time_scale)) {
    return nullptr;
  }
  // Section 6.4.12: "It is a requirement of bitstream conformance that
  // time_scale is greater than 0."
  if (timing_info->time_scale == 0) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid time_scale: 0\n");
#endif  // FPRINT_ERRORS
    return nullptr;
  }

  // equal_picture_interval  f(1)
  if (!ReadF(bit_buffer, 1, timing_info->equal_picture_interval)) {
    return nullptr;
  }

  if (timing_info->equal_picture_interval) {
    // num_ticks_per_picture_minus_1  uvlc()
    if (!ReadUvlc(bit_buffer, timing_info->num_ticks_per_picture_minus_1)) {
      return nullptr;
    }
  }

  return timing_info;
}

#ifdef FDUMP_DEFINE
void Av2TimingInfoParser::TimingInfoState::fdump(FILE* outfp,
                                                 int indent_level) const {
  fprintf(outfp, "timing_info {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "num_units_in_display_tick: %" PRIu32,
          num_units_in_display_tick);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "time_scale: %" PRIu32, time_scale);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "equal_picture_interval: %" PRIu32, equal_picture_interval);

  if (equal_picture_interval) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "num_ticks_per_picture_minus_1: %" PRIu32,
            num_ticks_per_picture_minus_1);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
