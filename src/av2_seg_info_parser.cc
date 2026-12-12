/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_seg_info_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

namespace {
// Section 5.18.7.1 ("Segmentation params syntax"): the constant lookup
// tables used by seg_info().
const uint32_t kSegmentationFeatureBits[kSegLvlMax] = {9, 0, 0};
const uint32_t kSegmentationFeatureSigned[kSegLvlMax] = {1, 0, 0};
const int32_t kSegmentationFeatureMax[kSegLvlMax] = {kMaxqBits, 0, 0};
}  // namespace

// Parse the segment information from the supplied buffer.
std::unique_ptr<Av2SegInfoParser::SegInfoState> Av2SegInfoParser::ParseSegInfo(
    const uint8_t* data, size_t length, uint32_t num_segments) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseSegInfo(&bit_buffer, num_segments);
}

std::unique_ptr<Av2SegInfoParser::SegInfoState> Av2SegInfoParser::ParseSegInfo(
    BitBuffer* bit_buffer, uint32_t num_segments) noexcept {
  // AV2 seg_info() parser.
  // Section 5.4.9 ("Segment information syntax") of the AV2 spec.
  if (num_segments > kMaxSegments) {
    return nullptr;
  }
  auto seg_info = std::make_unique<SegInfoState>();
  seg_info->num_segments = num_segments;

  for (uint32_t i = 0; i < num_segments; i++) {
    for (uint32_t j = 0; j < kSegLvlMax; j++) {
      // feature_enabled  f(1)
      uint32_t feature_enabled;
      if (!ReadF(bit_buffer, 1, feature_enabled)) {
        return nullptr;
      }
      seg_info->feature_enabled[i][j] = static_cast<int32_t>(feature_enabled);
      int32_t clipped_value = 0;
      if (feature_enabled == 1) {
        uint32_t bits_to_read = kSegmentationFeatureBits[j];
        int32_t limit = kSegmentationFeatureMax[j];
        if (kSegmentationFeatureSigned[j] == 1) {
          // feature_value  su(1 + bitsToRead)
          int32_t feature_value;
          if (!ReadSu(bit_buffer, 1 + bits_to_read, feature_value)) {
            return nullptr;
          }
          seg_info->feature_value[i][j] = feature_value;
          clipped_value = Clip3(-limit, limit, feature_value);
        } else {
          // feature_value  f(bitsToRead)
          uint32_t feature_value;
          if (!ReadF(bit_buffer, bits_to_read, feature_value)) {
            return nullptr;
          }
          seg_info->feature_value[i][j] = static_cast<int32_t>(feature_value);
          clipped_value = Clip3(0, limit, static_cast<int32_t>(feature_value));
        }
      }
      seg_info->FeatureData[i][j] = clipped_value;
    }
  }

  return seg_info;
}

#ifdef FDUMP_DEFINE
void Av2SegInfoParser::SegInfoState::fdump(FILE* outfp,
                                           int indent_level) const {
  fprintf(outfp, "seg_info {");
  indent_level = indent_level_incr(indent_level);

  for (uint32_t i = 0; i < num_segments; i++) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "feature_enabled[%" PRIu32 "] {", i);
    for (uint32_t j = 0; j < kSegLvlMax; j++) {
      fprintf(outfp, " %" PRId32, feature_enabled[i][j]);
    }
    fprintf(outfp, " }");
  }

  for (uint32_t i = 0; i < num_segments; i++) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "feature_value[%" PRIu32 "] {", i);
    for (uint32_t j = 0; j < kSegLvlMax; j++) {
      fprintf(outfp, " %" PRId32, feature_value[i][j]);
    }
    fprintf(outfp, " }");
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
