/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_content_interpretation_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"
#include "av2_timing_info_parser.h"

namespace av2obu {

namespace {
// Section 5.15: Aspect_Ratio_Width[] and Aspect_Ratio_Height[]
const uint32_t kAspectRatioWidth[17] = {0,  1,  12, 10, 16,  40, 24, 20, 32,
                                        80, 18, 15, 64, 160, 4,  3,  2};
const uint32_t kAspectRatioHeight[17] = {0,  1,  11, 11, 11, 33, 11, 11, 11,
                                         33, 11, 11, 33, 99, 3,  2,  1};
}  // namespace

// Parse the content interpretation OBU from the supplied buffer.
std::unique_ptr<Av2ContentInterpretationParser::ContentInterpretationState>
Av2ContentInterpretationParser::ParseContentInterpretation(
    const uint8_t* data, size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseContentInterpretation(&bit_buffer);
}

std::unique_ptr<Av2ContentInterpretationParser::ContentInterpretationState>
Av2ContentInterpretationParser::ParseContentInterpretation(
    BitBuffer* bb) noexcept {
  // AV2 content_interpretation_obu() parser.
  // Section 5.15 ("Content interpretation OBU syntax") of the AV2 spec.
  auto ci = std::make_unique<ContentInterpretationState>();

  if (!ReadF(bb, 2, ci->ci_scan_type_idc) ||
      !ReadF(bb, 1, ci->ci_color_description_present_flag) ||
      !ReadF(bb, 1, ci->ci_chroma_sample_position_present_flag) ||
      !ReadF(bb, 1, ci->ci_aspect_ratio_info_present_flag) ||
      !ReadF(bb, 1, ci->ci_timing_info_present_flag) ||
      !ReadF(bb, 2, ci->ci_reserved_2bit)) {
    return nullptr;
  }
  if (ci->ci_color_description_present_flag) {
    // ci_color_description_idc  rg(2)
    if (!ReadRg(bb, 2, ci->ci_color_description_idc)) {
      return nullptr;
    }
    if (ci->ci_color_description_idc == 0) {
      if (!ReadF(bb, 8, ci->ci_color_primaries) ||
          !ReadF(bb, 8, ci->ci_transfer_characteristics) ||
          !ReadF(bb, 8, ci->ci_matrix_coefficients)) {
        return nullptr;
      }
    }
    if (!ReadF(bb, 1, ci->ci_full_range_flag)) {
      return nullptr;
    }
  }
  if (ci->ci_chroma_sample_position_present_flag) {
    if (!ReadUvlc(bb, ci->ci_chroma_sample_position_top)) {
      return nullptr;
    }
    if (ci->ci_scan_type_idc != 1) {
      if (!ReadUvlc(bb, ci->ci_chroma_sample_position_bottom)) {
        return nullptr;
      }
    } else {
      ci->ci_chroma_sample_position_bottom = ci->ci_chroma_sample_position_top;
    }
  }
  if (ci->ci_aspect_ratio_info_present_flag) {
    if (!ReadF(bb, 8, ci->ci_aspect_ratio_idc)) {
      return nullptr;
    }
    if (ci->ci_aspect_ratio_idc == 255) {
      if (!ReadUvlc(bb, ci->ci_sar_width) || !ReadUvlc(bb, ci->ci_sar_height)) {
        return nullptr;
      }
    } else if (ci->ci_aspect_ratio_idc < 17) {
      ci->ci_sar_width = kAspectRatioWidth[ci->ci_aspect_ratio_idc];
      ci->ci_sar_height = kAspectRatioHeight[ci->ci_aspect_ratio_idc];
    }
  }
  if (ci->ci_timing_info_present_flag) {
    // timing_info() (Section 5.4.12)
    ci->timing_info = Av2TimingInfoParser::ParseTimingInfo(bb);
    if (ci->timing_info == nullptr) {
      return nullptr;
    }
  }
  return ci;
}

#ifdef FDUMP_DEFINE
void Av2ContentInterpretationParser::ContentInterpretationState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "content_interpretation_obu {");
  indent_level = indent_level_incr(indent_level);
#define FDUMP_FIELD(field)                                             \
  do {                                                                 \
    fdump_indent_level(outfp, indent_level);                           \
    fprintf(outfp, #field ": %" PRIu32, static_cast<uint32_t>(field)); \
  } while (0)

  FDUMP_FIELD(ci_scan_type_idc);
  FDUMP_FIELD(ci_color_description_present_flag);
  FDUMP_FIELD(ci_chroma_sample_position_present_flag);
  FDUMP_FIELD(ci_aspect_ratio_info_present_flag);
  FDUMP_FIELD(ci_timing_info_present_flag);
  FDUMP_FIELD(ci_reserved_2bit);
  if (ci_color_description_present_flag) {
    FDUMP_FIELD(ci_color_description_idc);
    if (ci_color_description_idc == 0) {
      FDUMP_FIELD(ci_color_primaries);
      FDUMP_FIELD(ci_transfer_characteristics);
      FDUMP_FIELD(ci_matrix_coefficients);
    }
    FDUMP_FIELD(ci_full_range_flag);
  }
  if (ci_chroma_sample_position_present_flag) {
    FDUMP_FIELD(ci_chroma_sample_position_top);
    if (ci_scan_type_idc != 1) {
      FDUMP_FIELD(ci_chroma_sample_position_bottom);
    }
  }
  if (ci_aspect_ratio_info_present_flag) {
    FDUMP_FIELD(ci_aspect_ratio_idc);
    if (ci_aspect_ratio_idc == 255) {
      FDUMP_FIELD(ci_sar_width);
      FDUMP_FIELD(ci_sar_height);
    }
  }
  if (timing_info != nullptr) {
    fdump_indent_level(outfp, indent_level);
    timing_info->fdump(outfp, indent_level);
  }
#undef FDUMP_FIELD

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
