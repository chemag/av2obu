/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_segmentation_params_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"
#include "av2_seg_info_parser.h"

namespace av2obu {

// Parse the segmentation params from the supplied buffer.
std::unique_ptr<Av2SegmentationParamsParser::SegmentationParamsState>
Av2SegmentationParamsParser::ParseSegmentationParams(
    const uint8_t* data, size_t length,
    const SegmentationParamsInput& input) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseSegmentationParams(&bit_buffer, input);
}

std::unique_ptr<Av2SegmentationParamsParser::SegmentationParamsState>
Av2SegmentationParamsParser::ParseSegmentationParams(
    BitBuffer* bit_buffer, const SegmentationParamsInput& input) noexcept {
  // AV2 segmentation_params() parser.
  // Section 5.18.7.1 ("Segmentation params syntax") of the AV2 spec.
  auto sp = std::make_unique<SegmentationParamsState>();

  // segmentation_enabled  f(1)
  if (!ReadF(bit_buffer, 1, sp->segmentation_enabled)) {
    return nullptr;
  }

  if (sp->segmentation_enabled == 1) {
    uint32_t have_seg_params;
    uint32_t mfh_id = 0;
    if (input.cur_mfh_id > 0 && input.mfh_seg_info_present_flag) {
      have_seg_params = (input.mfh_ext_seg_flag == input.enable_ext_seg);
      sp->allow_change = have_seg_params && input.mfh_allow_seg_info_change;
      mfh_id = input.cur_mfh_id;
    } else if (input.seq_seg_info_present_flag) {
      have_seg_params = 1;
      sp->allow_change = input.seq_allow_seg_info_change;
      mfh_id = 0;
    } else {
      have_seg_params = 0;
      sp->allow_change = 0;
    }
    if (sp->allow_change) {
      // reuse_seg_info  f(1)
      if (!ReadF(bit_buffer, 1, sp->reuse_seg_info)) {
        return nullptr;
      }
    } else {
      sp->reuse_seg_info = have_seg_params;
    }
    if (sp->reuse_seg_info) {
      const Av2SegInfoParser::SegInfoState* reused =
          (mfh_id == 0) ? input.seq_seg_info : input.mfh_seg_info;
      if (reused == nullptr) {
        return nullptr;
      }
      sp->FeatureEnabled = reused->feature_enabled;
      sp->FeatureData = reused->FeatureData;
    } else {
      // seg_info( MaxSegments )
      sp->seg_info =
          Av2SegInfoParser::ParseSegInfo(bit_buffer, input.MaxSegments);
      if (sp->seg_info == nullptr) {
        return nullptr;
      }
      sp->FeatureEnabled = sp->seg_info->feature_enabled;
      sp->FeatureData = sp->seg_info->FeatureData;
    }
    if (input.DerivedPrimaryRefFrame == kPrimaryRefNone) {
      sp->segmentation_update_map = 1;
      sp->segmentation_temporal_update = 0;
    } else {
      sp->update_map_coded = true;
      // segmentation_update_map  f(1)
      if (!ReadF(bit_buffer, 1, sp->segmentation_update_map)) {
        return nullptr;
      }
      if (sp->segmentation_update_map == 1 && input.FrameType != SWITCH_FRAME) {
        sp->temporal_update_coded = true;
        // segmentation_temporal_update  f(1)
        if (!ReadF(bit_buffer, 1, sp->segmentation_temporal_update)) {
          return nullptr;
        }
      } else {
        sp->segmentation_temporal_update = 0;
      }
    }
  }
  // (FeatureEnabled and FeatureData are 0 otherwise)

  sp->SegIdPreSkip = 0;
  sp->LastActiveSegId = 0;
  for (uint32_t i = 0; i < input.MaxSegments && i < kMaxSegments; i++) {
    for (uint32_t j = 0; j < kSegLvlMax; j++) {
      if (sp->FeatureEnabled[i][j]) {
        sp->LastActiveSegId = i;
        if (j >= kSegLvlSkip) {
          sp->SegIdPreSkip = 1;
        }
      }
    }
  }

  return sp;
}

#ifdef FDUMP_DEFINE
void Av2SegmentationParamsParser::SegmentationParamsState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "segmentation_params {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "segmentation_enabled: %" PRIu32, segmentation_enabled);

  if (segmentation_enabled) {
    if (allow_change) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "reuse_seg_info: %" PRIu32, reuse_seg_info);
    }
    if (seg_info != nullptr) {
      fdump_indent_level(outfp, indent_level);
      seg_info->fdump(outfp, indent_level);
    }
    if (update_map_coded) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "segmentation_update_map: %" PRIu32,
              segmentation_update_map);
    }
    if (temporal_update_coded) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "segmentation_temporal_update: %" PRIu32,
              segmentation_temporal_update);
    }
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
