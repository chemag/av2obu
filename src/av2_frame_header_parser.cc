/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_frame_header_parser.h"

#include <stdio.h>

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <vector>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"

namespace av2obu {

namespace {
using SH = Av2SequenceHeaderParser::SequenceHeaderState;
using FH = Av2FrameHeaderParser::FrameHeaderState;

const uint32_t kNone = 0xffffffff;
// Section 7.7: Dist_Score_Lookup[]
const int32_t kDistScoreLookup[kDecayDistCap + 1] = {0,   64,  96, 112,
                                                     120, 124, 126};

// get_relative_dist( a, b ) (Section 5.18.3.1)
int32_t GetRelativeDist(int32_t a, int32_t b) {
  if (a == kRestrictedOh && b == kRestrictedOh) {
    return 0;
  } else if (a == kRestrictedOh) {
    return 127;
  } else if (b == kRestrictedOh) {
    return -127;
  }
  return Clip3(-127, 127, a - b);
}

// The frame header parsing state that is not part of the parsed output.
struct Parse {
  BitBuffer* bb;
  FH* fh;
  const SH* sh;
  Av2XlayerContext* ctx;
  uint32_t first_picture_in_tu;
  uint32_t NumRefFrames;
  // a bit mask of the reference slots that can be used (all, by default)
  uint64_t AllowedFrames = ~uint64_t{0};
  uint32_t explicitRefFrameMap = 0;
  // ScoresDistance[] (Section 7.7)
  std::array<int32_t, kNumRefFrames> ScoresDistance = {};
  uint32_t ClosestPast = kNone;
  uint32_t ClosestFuture = kNone;

  bool f(size_t n, uint32_t& v) { return ReadF(bb, n, v); }
  Av2RefFrameState& ref(uint32_t i) { return ctx->refs[i]; }
  bool TLDep(uint32_t i) {
    return sh->TLayerDependencyMap[fh->obu_mlayer_id][fh->obu_tlayer_id]
                                  [ref(i).RefTLayerId] != 0;
  }
  bool MLDep(uint32_t i) {
    return sh->MLayerDependencyMap[fh->obu_mlayer_id][ref(i).RefMLayerId] != 0;
  }

  // get_max_disp_order_hint( onlyShowable ) (Section 5.18.2)
  int32_t GetMaxDispOrderHint(bool only_showable) {
    int32_t max_disp = 0;
    for (uint32_t i = 0; i < NumRefFrames; i++) {
      if (ref(i).RefValid && TLDep(i) && MLDep(i) &&
          (!only_showable || ref(i).RefImplicitOutputFrame ||
           ref(i).RefImmediateOutputFrame)) {
        max_disp = std::max(max_disp, ref(i).RefOrderHint);
      }
    }
    return max_disp;
  }

  // get_disp_order_hint() (Section 5.18.2)
  int32_t GetDispOrderHint() {
    if (fh->obu_type == OBU_CLOSED_LOOP_KEY ||
        (!IsSef(fh->obu_type) && fh->FrameType == SWITCH_FRAME &&
         fh->restricted_prediction_switch)) {
      return static_cast<int32_t>(fh->OrderHintLsbs);
    }
    int64_t max_disp = GetMaxDispOrderHint(true);
    int64_t disp = fh->OrderHintLsbs;
    uint32_t bits = sh->OrderHintBits;
    int64_t offset = max_disp -
                     static_cast<int64_t>((uint64_t{1} << bits) >> 1U) -
                     fh->OrderHintLsbs;
    if (offset >= 0) {
      // offset is not negative here: shift it as a uint64_t
      disp += static_cast<int64_t>(
          ((static_cast<uint64_t>(offset) >> bits) + 1U) << bits);
    }
    return static_cast<int32_t>(disp);
  }

  // first_slot_with_ref( i ) (Section 7.7)
  bool FirstSlotWithRef(uint32_t i) {
    if (!ref(i).RefValid) {
      return false;
    }
    for (uint32_t j = 0; j < i; j++) {
      if (ref(j).RefValid && ref(j).RefCounter == ref(i).RefCounter) {
        return false;
      }
    }
    return true;
  }

  // get_ref_frames( checkRes ) (Section 7.7)
  void GetRefFrames(bool check_res) {
    std::array<int32_t, kNumRefFrames> map_order_hint;
    std::array<uint32_t, kNumRefFrames> map_base_q_idx = {};
    int32_t max_disp = 0;
    for (uint32_t i = 0; i < NumRefFrames; i++) {
      map_order_hint[i] = -1;
      if (FirstSlotWithRef(i) && ref(i).RefOrderHint != kRestrictedOh &&
          (!fh->IsBridge || i == fh->bridge_frame_ref_idx) &&
          (AllowedFrames & (uint64_t{1} << i)) != 0 && TLDep(i) && MLDep(i)) {
        bool valid = true;
        if (check_res) {
          uint64_t w = fh->FrameWidth, h = fh->FrameHeight;
          uint64_t rw = ref(i).RefFrameWidth, rh = ref(i).RefFrameHeight;
          valid = 2 * w >= rw && 2 * h >= rh && w <= 16 * rw && h <= 16 * rh;
        }
        if (valid) {
          map_order_hint[i] = ref(i).RefOrderHint;
        }
        map_base_q_idx[i] = ref(i).RefBaseQIdx;
        max_disp = std::max(max_disp, ref(i).RefOrderHint);
      }
    }
    struct Score {
      uint32_t index;
      int64_t score;
      int32_t order_hint;
      int32_t distance;
      uint32_t base_q_idx;
      uint32_t layer;
    };
    std::vector<Score> scores;
    uint32_t max_q = 0, min_q = 0;
    for (uint32_t i = 0; i < NumRefFrames; i++) {
      int32_t d = map_order_hint[i];
      if (d == -1) {
        continue;
      }
      uint32_t q = map_base_q_idx[i];
      int32_t disp_diff = GetRelativeDist(fh->OrderHint, d);
      int64_t t_dist = std::abs(disp_diff) +
                       static_cast<int64_t>(fh->obu_mlayer_id) -
                       static_cast<int64_t>(ref(i).RefMLayerId);
      int64_t score;
      if (max_disp > fh->OrderHint) {
        score = t_dist * static_cast<int64_t>(1U << kDistWeightBits) + q;
      } else {
        int64_t capped = std::min<int64_t>(t_dist, kDecayDistCap);
        score = kDistScoreLookup[std::max<int64_t>(capped, 0)] +
                std::max<int64_t>(t_dist - kDecayDistCap, 0) + q;
      }
      uint64_t area =
          static_cast<uint64_t>(ref(i).RefFrameWidth) * ref(i).RefFrameHeight;
      int64_t ref_ratio = (area > 0) ? FloorLog2(area) : 0;
      score -= ref_ratio * 32;
      bool is_new = true;
      for (const auto& s : scores) {
        if (s.order_hint == d && s.score == score &&
            s.layer == ref(i).RefMLayerId) {
          is_new = false;
          break;
        }
      }
      if (is_new) {
        if (scores.empty()) {
          min_q = max_q = q;
        } else {
          min_q = std::min(q, min_q);
          max_q = std::max(q, max_q);
        }
        scores.push_back({i, score, d, disp_diff, q, ref(i).RefMLayerId});
      }
    }
    if (scores.size() > kRefsPerFrame) {
      // get_unmapped_ref( qThresh )
      uint32_t q_thresh = (max_q + min_q + 1) / 2;
      uint32_t n_past = 0, n_future = 0;
      int32_t max_past = 0, max_future = 0;
      size_t past_idx = 0, future_idx = 0;
      for (size_t i = 0; i < scores.size(); i++) {
        if (scores[i].base_q_idx >= q_thresh) {
          int32_t d = scores[i].distance;
          if (d > 0) {
            if (d > max_past) {
              max_past = d;
              past_idx = i;
            }
            n_past++;
          } else if (d < 0) {
            if (-d > max_future) {
              max_future = -d;
              future_idx = i;
            }
            n_future++;
          }
        }
      }
      int64_t unmapped = -1;
      if (n_past > n_future) {
        unmapped = static_cast<int64_t>(past_idx);
      } else if (n_past < n_future) {
        unmapped = static_cast<int64_t>(future_idx);
      } else if (n_past > 0) {
        unmapped = static_cast<int64_t>(max_past >= max_future ? past_idx
                                                               : future_idx);
      }
      if (unmapped >= 0) {
        scores[static_cast<size_t>(unmapped)].score = 0x7fffffff;
      }
    }
    // bubble_sort_ref_scores(): pass i bubbles the largest of the first i
    // scores to scores[i - 1]. The bound is tested before it is decremented,
    // so an empty list (no valid reference) does not wrap.
    for (size_t i = scores.size(); i > 1; i--) {
      for (size_t j = 0; j + 1 < i; j++) {
        if (scores[j].score > scores[j + 1].score) {
          std::swap(scores[j], scores[j + 1]);
        }
      }
    }
    fh->NumTotalRefs =
        std::min(static_cast<uint32_t>(scores.size()), sh->ActiveNumRefFrames);
    for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
      fh->ref_frame_idx[i] = scores[i].index;
      ScoresDistance[i] = scores[i].distance;
    }
    if (check_res && !fh->IsBridge) {
      for (uint32_t i = 0; i < NumRefFrames; i++) {
        if (ref(i).RefValid && ref(i).RefOrderHint == kRestrictedOh &&
            TLDep(i) && MLDep(i) && (AllowedFrames & (uint64_t{1} << i)) != 0 &&
            fh->NumTotalRefs < sh->ActiveNumRefFrames) {
          fh->ref_frame_idx[fh->NumTotalRefs] = i;
          fh->NumTotalRefs++;
        }
      }
    }
  }

  // get_past_future_cur_ref_lists() (Section 7.8)
  void GetPastFutureCurRefLists() {
    fh->NumPastRefs = 0;
    fh->NumFutureRefs = 0;
    ClosestPast = kNone;
    ClosestFuture = kNone;
    for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
      int32_t hint = ref(fh->ref_frame_idx[i]).RefOrderHint;
      if (hint == kRestrictedOh) {
        continue;
      }
      if (ScoresDistance[i] > 0) {
        fh->NumPastRefs++;
        if (ClosestPast == kNone ||
            ScoresDistance[i] < ScoresDistance[ClosestPast]) {
          ClosestPast = i;
        }
      } else if (ScoresDistance[i] < 0) {
        fh->NumFutureRefs++;
        if (ClosestFuture == kNone ||
            hint < ref(fh->ref_frame_idx[ClosestFuture]).RefOrderHint) {
          ClosestFuture = i;
        }
      }
    }
  }

  // is_ref_better() (Section 5.18.2)
  bool IsRefBetter(int32_t ref_disp, int32_t best_disp, int32_t ref_ratio,
                   int32_t best_ratio) {
    int32_t d0 =
        std::abs(GetRelativeDist(fh->OrderHint, ref_disp)) - ref_ratio * 2;
    int32_t d1 =
        std::abs(GetRelativeDist(fh->OrderHint, best_disp)) - best_ratio * 2;
    return d0 < d1 || (d0 == d1 && GetRelativeDist(ref_disp, best_disp) > 0);
  }

  // set_primary_ref_frame_and_ctx() (Section 5.18.2), with
  // choose_primary_secondary_ref_frame(): only the parts that affect
  // parsing (DerivedPrimaryRefFrame, primary_ref_frame, and
  // disable_cross_frame_cdf_init)
  void SetPrimaryRefFrame(uint32_t base_q_idx) {
    uint32_t primary = kPrimaryRefNone;
    if (!fh->FrameIsIntra && fh->FrameType != SWITCH_FRAME) {
      int32_t primary_qp_diff = 512, secondary_qp_diff = 512;
      int32_t primary_d = 0, secondary_d = 0;
      int32_t primary_ratio = 0, secondary_ratio = 0;
      uint32_t secondary = kPrimaryRefNone;
      for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
        uint32_t idx = fh->ref_frame_idx[i];
        if (ref(idx).RefFrameType == INTER_FRAME && FirstSlotWithRef(idx) &&
            ref(idx).RefOrderHint != kRestrictedOh) {
          int32_t q = static_cast<int32_t>(ref(idx).RefBaseQIdx);
          int32_t d = ref(idx).RefOrderHint;
          uint64_t area = static_cast<uint64_t>(ref(idx).RefFrameWidth) *
                          ref(idx).RefFrameHeight;
          int32_t ratio =
              (area > 0) ? static_cast<int32_t>(FloorLog2(area)) : 0;
          int32_t qp_diff = std::abs(q - static_cast<int32_t>(base_q_idx));
          if (qp_diff < primary_qp_diff ||
              (qp_diff == primary_qp_diff &&
               IsRefBetter(d, primary_d, ratio, primary_ratio))) {
            secondary = primary;
            secondary_qp_diff = primary_qp_diff;
            secondary_d = primary_d;
            secondary_ratio = primary_ratio;
            primary = i;
            primary_qp_diff = qp_diff;
            primary_d = d;
            primary_ratio = ratio;
          } else if (qp_diff < secondary_qp_diff ||
                     (qp_diff == secondary_qp_diff &&
                      IsRefBetter(d, secondary_d, ratio, secondary_ratio))) {
            secondary = i;
            secondary_qp_diff = qp_diff;
            secondary_d = d;
            secondary_ratio = ratio;
          }
        }
      }
      (void)secondary;
      if (fh->signal_primary_ref_frame) {
        if (fh->primary_ref_frame == kPrimaryRefNone) {
          primary = kPrimaryRefNone;
        } else if (fh->primary_ref_frame != primary) {
          primary = fh->primary_ref_frame;
        }
      }
    }
    fh->DerivedPrimaryRefFrame = primary;
    if (fh->primary_ref_frame == kPrimaryRefChoose) {
      fh->primary_ref_frame = primary;
    }
    if (fh->DerivedPrimaryRefFrame == kPrimaryRefNone ||
        fh->primary_ref_frame == kPrimaryRefNone) {
      fh->primary_ref_frame = kPrimaryRefNone;
      fh->DerivedPrimaryRefFrame = kPrimaryRefNone;
      fh->disable_cross_frame_cdf_init = 1;
    }
  }

  // compute_image_size() (Section 5.18.4.4)
  bool ComputeImageSize() {
    fh->MiCols = 2 * ((fh->FrameWidth + 7) >> 3U);
    fh->MiRows = 2 * ((fh->FrameHeight + 7) >> 3U);
    // The products are taken in uint64_t, and the differences in int64_t:
    // each offset is at most the maximum frame size minus 1 (Section
    // 6.4.1), but nothing bounds their sum, so the cropping window can be
    // empty or inverted (e.g. left and right offsets of 100 with a maximum
    // width of 176).
    const uint64_t max_w = uint64_t{sh->max_frame_width_minus_1} + 1;
    const uint64_t max_h = uint64_t{sh->max_frame_height_minus_1} + 1;
    const uint64_t width = fh->FrameWidth;
    const uint64_t height = fh->FrameHeight;
    const int64_t crop_left = static_cast<int64_t>(
        uint64_t{sh->seq_cropping_win_left_offset} * width / max_w);
    const int64_t crop_right =
        static_cast<int64_t>(width) -
        static_cast<int64_t>(uint64_t{sh->seq_cropping_win_right_offset} *
                             width / max_w);
    const int64_t crop_top = static_cast<int64_t>(
        uint64_t{sh->seq_cropping_win_top_offset} * height / max_h);
    const int64_t crop_bottom =
        static_cast<int64_t>(height) -
        static_cast<int64_t>(uint64_t{sh->seq_cropping_win_bottom_offset} *
                             height / max_h);
    const int64_t crop_width = crop_right - crop_left;
    const int64_t crop_height = crop_bottom - crop_top;
    // Section 6.17.4.4: "It is a requirement of bitstream conformance that:
    // CropWidth is greater than 0. CropHeight is greater than 0."
    if (crop_width <= 0 || crop_height <= 0) {
#ifdef FPRINT_ERRORS
      fprintf(stderr,
              "invalid cropping window: CropWidth %" PRId64
              ", CropHeight %" PRId64 "\n",
              crop_width, crop_height);
#endif  // FPRINT_ERRORS
      return false;
    }
    fh->CropWidth = static_cast<uint32_t>(crop_width);
    fh->CropHeight = static_cast<uint32_t>(crop_height);
    return true;
  }

  // frame_size() (Section 5.18.4.1)
  bool FrameSize() {
    if (fh->frame_size_override_flag) {
      fh->frame_size_coded = true;
      if (!f(sh->frame_width_bits_minus_1 + 1, fh->frame_width_minus_1) ||
          !f(sh->frame_height_bits_minus_1 + 1, fh->frame_height_minus_1)) {
        return false;
      }
      fh->FrameWidth = fh->frame_width_minus_1 + 1;
      fh->FrameHeight = fh->frame_height_minus_1 + 1;
    } else {
      const auto* mfh = fh->multi_frame_header.get();
      if (mfh != nullptr && mfh->mfh_frame_size_present_flag) {
        fh->FrameWidth = mfh->mfh_frame_width_minus_1 + 1;
        fh->FrameHeight = mfh->mfh_frame_height_minus_1 + 1;
      } else {
        fh->FrameWidth = sh->max_frame_width_minus_1 + 1;
        fh->FrameHeight = sh->max_frame_height_minus_1 + 1;
      }
    }
    return ComputeImageSize();
  }

  // screen_content_params() (Section 5.18.3.3)
  bool ScreenContentParams() {
    if (sh->seq_force_screen_content_tools == kSelectScreenContentTools) {
      fh->allow_screen_content_tools_coded = true;
      if (!f(1, fh->allow_screen_content_tools)) {
        return false;
      }
    } else {
      fh->allow_screen_content_tools = sh->seq_force_screen_content_tools;
    }
    if (fh->allow_screen_content_tools) {
      if (sh->seq_force_integer_mv == kSelectIntegerMv) {
        fh->force_integer_mv_coded = true;
        if (!f(1, fh->force_integer_mv)) {
          return false;
        }
      } else {
        fh->force_integer_mv = sh->seq_force_integer_mv;
      }
    } else {
      fh->force_integer_mv = 0;
    }
    return true;
  }

  // intrabc_params() (Section 5.18.3.4)
  bool IntrabcParams() {
    fh->intrabc_params_read = true;
    if (!f(1, fh->allow_intrabc)) {
      return false;
    }
    if (!fh->allow_intrabc) {
      return true;
    }
    if (fh->FrameIsIntra) {
      if (!f(1, fh->allow_global_intrabc)) {
        return false;
      }
      if (fh->allow_global_intrabc) {
        if (!f(1, fh->allow_local_intrabc)) {
          return false;
        }
      } else {
        fh->allow_local_intrabc = 1;
      }
    } else {
      fh->allow_global_intrabc = 0;
      fh->allow_local_intrabc = 1;
    }
    fh->max_bvp_drl_bits_minus_1 = sh->seq_max_bvp_drl_bits_minus_1;
    if (sh->allow_frame_max_bvp_drl_bits) {
      if (!f(1, fh->change_bvp_drl)) {
        return false;
      }
      if (fh->change_bvp_drl) {
        if (!ReadNs(bb, 2, fh->max_bvp_drl_bits_minus_1)) {
          return false;
        }
        if (fh->max_bvp_drl_bits_minus_1 >= sh->seq_max_bvp_drl_bits_minus_1) {
          fh->max_bvp_drl_bits_minus_1 += 1;
        }
      }
    }
    return true;
  }

  // frame_opfl_refine_type() (Section 5.18.3.2)
  bool FrameOpflRefineType() {
    if (fh->TipFrameMode == TIP_FRAME_AS_OUTPUT) {
      fh->opfl_refine_type =
          (!sh->enable_tip_refinemv || sh->enable_opfl_refine == REFINE_NONE)
              ? REFINE_NONE
              : REFINE_ALL;
    } else if (sh->enable_opfl_refine == REFINE_AUTO) {
      fh->opfl_refine_type_coded = true;
      if (!f(1, fh->opfl_refine_type)) {
        return false;
      }
      if (fh->opfl_refine_type != REFINE_SWITCHABLE) {
        fh->opfl_refine_all_coded = true;
        if (!f(1, fh->opfl_refine_all)) {
          return false;
        }
        fh->opfl_refine_type = fh->opfl_refine_all ? REFINE_ALL : REFINE_NONE;
      }
    } else {
      fh->opfl_refine_type = sh->enable_opfl_refine;
    }
    return true;
  }

  // film_grain_config() (Section 5.18.10.1)
  bool FilmGrainConfig() {
    if (!sh->film_grain_params_present ||
        (!fh->immediate_output_frame && !fh->implicit_output_frame)) {
      fh->apply_grain = 0;
    } else if (sh->single_picture_header_flag) {
      fh->apply_grain = 1;
    } else {
      fh->apply_grain_coded = true;
      if (!f(1, fh->apply_grain)) {
        return false;
      }
    }
    if (fh->apply_grain) {
      if (!f(3, fh->fgm_id) || !f(16, fh->grain_seed)) {
        return false;
      }
    }
    return true;
  }

  Av2TileInfoParser::TileInfoInput TileInput() {
    Av2TileInfoParser::TileInfoInput input;
    input.frame_width = fh->FrameWidth;
    input.frame_height = fh->FrameHeight;
    input.mi_cols = fh->MiCols;
    input.mi_rows = fh->MiRows;
    input.sb_size = fh->SbSize;
    input.seq_sb_size = sh->GetSeqSbSize();
    input.is_bridge = fh->IsBridge;
    input.tip_frame_mode = fh->TipFrameMode;
    input.enable_avg_cdf = sh->enable_avg_cdf;
    input.avg_cdf_type = sh->avg_cdf_type;
    input.seq_level_idx = sh->seq_level_idx;
    input.seq_tier = sh->seq_tier;
    input.seq_tile_info_present_flag = sh->seq_tile_info_present_flag;
    input.allow_tile_info_change = sh->allow_tile_info_change;
    input.seq_tile_params = sh->tile_params.get();
    return input;
  }

  bool TileInfo() {
    fh->tile_info = Av2TileInfoParser::ParseTileInfo(bb, TileInput());
    return fh->tile_info != nullptr;
  }

  Av2QuantizationParamsParser::QuantizationParamsInput QuantInput() {
    Av2QuantizationParamsParser::QuantizationParamsInput input;
    input.BitDepth = sh->BitDepth;
    input.NumPlanes = sh->NumPlanes;
    input.TipFrameMode = fh->TipFrameMode;
    input.y_dc_delta_q_enabled = sh->y_dc_delta_q_enabled;
    input.uv_dc_delta_q_enabled = sh->uv_dc_delta_q_enabled;
    input.uv_ac_delta_q_enabled = sh->uv_ac_delta_q_enabled;
    input.separate_uv_delta_q = sh->separate_uv_delta_q;
    input.equal_ac_dc_q = sh->equal_ac_dc_q;
    return input;
  }

  bool ParseInfo();
  bool ParseRest();
};

bool Parse::ParseInfo() {
  // frame_header_info() (Section 5.18.2)
  uint32_t obu_type = fh->obu_type;
  bool key_frame =
      obu_type == OBU_CLOSED_LOOP_KEY || obu_type == OBU_OPEN_LOOP_KEY;
  fh->IsRegular =
      (obu_type == OBU_OPEN_LOOP_KEY || obu_type == OBU_REGULAR_TILE_GROUP ||
       obu_type == OBU_REGULAR_TIP || obu_type == OBU_REGULAR_SEF ||
       obu_type == OBU_SWITCH || obu_type == OBU_RAS_FRAME ||
       obu_type == OBU_BRIDGE_FRAME)
          ? 1
          : 0;
  bool start_cvs = obu_type == OBU_CLOSED_LOOP_KEY && first_picture_in_tu;
  if (start_cvs) {
    ctx->OlkEncountered = 0;
    ctx->OlkRefresh.fill(0);
  }
  if (ctx->OlkEncountered && fh->IsRegular && first_picture_in_tu) {
    ctx->OlkEncountered = 0;
    uint32_t allowed_frames = 0;
    for (uint32_t i = 0; i < kMaxNumMlayers; i++) {
      allowed_frames |= ctx->OlkRefresh[i];
      ctx->OlkRefresh[i] = 0;
    }
    for (uint32_t i = 0; i < kNumRefFrames; i++) {
      if ((allowed_frames & (1u << i)) == 0 && ref(i).RefLongTermId == -1) {
        ref(i).RefValid = 0;
      }
    }
  }
  fh->IsBridge = (obu_type == OBU_BRIDGE_FRAME) ? 1 : 0;
  if (fh->IsBridge) {
    fh->cur_mfh_id = 0;
  } else {
    fh->cur_mfh_id_coded = true;
    if (!ReadUvlc(bb, fh->cur_mfh_id)) {
      return false;
    }
  }
  uint32_t seq_header_id;
  if (fh->cur_mfh_id == 0) {
    fh->seq_header_id_coded = true;
    if (!ReadUvlc(bb, fh->seq_header_id_in_frame_header)) {
      return false;
    }
    seq_header_id = fh->seq_header_id_in_frame_header;
  } else {
    if (fh->cur_mfh_id >= kMaxMfhNum ||
        ctx->multi_frame_headers[fh->cur_mfh_id] == nullptr) {
#ifdef FPRINT_ERRORS
      fprintf(stderr, "error: unknown cur_mfh_id: %" PRIu32 "\n",
              fh->cur_mfh_id);
#endif  // FPRINT_ERRORS
      return false;
    }
    fh->multi_frame_header = ctx->multi_frame_headers[fh->cur_mfh_id];
    seq_header_id = fh->multi_frame_header->mfh_seq_header_id;
  }
  // load_sequence_header( id )
  if (seq_header_id >= kMaxSeqNum ||
      ctx->sequence_headers[seq_header_id] == nullptr) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "error: unknown sequence header id: %" PRIu32 "\n",
            seq_header_id);
#endif  // FPRINT_ERRORS
    return false;
  }
  fh->sequence_header = ctx->sequence_headers[seq_header_id];
  sh = fh->sequence_header.get();
  NumRefFrames = sh->NumRefFrames;
  if (fh->IsBridge) {
    if (!f(CeilLog2(NumRefFrames), fh->bridge_frame_ref_idx)) {
      return false;
    }
  }
  uint32_t all_frames = (1u << NumRefFrames) - 1;
  fh->use_bru = 0;
  fh->bru_inactive = 0;
  if (sh->single_picture_header_flag) {
    fh->ShowExistingFrame = 0;
    fh->FrameType = KEY_FRAME;
    fh->FrameIsIntra = 1;
    fh->immediate_output_frame = 1;
    fh->implicit_output_frame = 0;
  } else {
    fh->ShowExistingFrame = IsSef(obu_type) ? 1 : 0;
    if (fh->ShowExistingFrame) {
      if (!f(CeilLog2(NumRefFrames), fh->frame_to_show_map_idx) ||
          !f(1, fh->derive_sef_order_hint)) {
        return false;
      }
      const auto& shown = ref(fh->frame_to_show_map_idx);
      if (fh->derive_sef_order_hint == 0) {
        if (!f(sh->OrderHintBits, fh->sef_order_hint)) {
          return false;
        }
        fh->OrderHintLsbs = fh->sef_order_hint;
        fh->OrderHint = GetDispOrderHint();
      } else {
        fh->OrderHint = shown.RefOrderHint;
      }
      if (fh->IsRegular && ctx->OlkEncountered && !first_picture_in_tu) {
        ctx->OlkTUOrderHint =
            fh->derive_sef_order_hint ? shown.RefOrderHint : fh->OrderHint;
      }
      fh->refresh_frame_flags = 0;
      fh->FrameType = shown.RefFrameType;
      fh->FrameIsIntra =
          (fh->FrameType == INTRA_ONLY_FRAME || fh->FrameType == KEY_FRAME);
      fh->immediate_output_frame = 1;
      if (!FilmGrainConfig()) {
        return false;
      }
      fh->TipFrameMode = TIP_FRAME_DISABLED;
      fh->header_only = true;
      return true;
    }
    if (fh->IsBridge) {
      fh->FrameType = INTER_FRAME;
    } else if (obu_type == OBU_SWITCH || obu_type == OBU_RAS_FRAME) {
      fh->restricted_prediction_switch_coded = true;
      if (!f(1, fh->restricted_prediction_switch)) {
        return false;
      }
      fh->FrameType = SWITCH_FRAME;
    } else if (IsTipFrame(obu_type)) {
      fh->FrameType = INTER_FRAME;
    } else if (key_frame) {
      fh->FrameType = KEY_FRAME;
    } else {
      fh->frame_is_inter_coded = true;
      if (!f(1, fh->frame_is_inter)) {
        return false;
      }
      fh->FrameType = fh->frame_is_inter ? INTER_FRAME : INTRA_ONLY_FRAME;
    }
    fh->LongTermId = -1;
    if (fh->FrameType == KEY_FRAME) {
      fh->long_term_id_plus_1_coded = true;
      if (!f(sh->long_term_frame_id_bits, fh->long_term_id_plus_1)) {
        return false;
      }
      fh->LongTermId = static_cast<int32_t>(fh->long_term_id_plus_1) - 1;
    }
    fh->num_key_ref_frames = 0;
    if ((obu_type == OBU_RAS_FRAME || obu_type == OBU_OPEN_LOOP_KEY) &&
        sh->long_term_frame_id_bits != 0) {
      fh->num_key_ref_frames_coded = true;
      if (!f(3, fh->num_key_ref_frames)) {
        return false;
      }
      for (uint32_t i = 0; i < fh->num_key_ref_frames; i++) {
        uint32_t ref_long_term_id;
        if (!f(sh->long_term_frame_id_bits, ref_long_term_id)) {
          return false;
        }
        fh->ref_long_term_id.push_back(ref_long_term_id);
      }
    }
    if (fh->FrameType == SWITCH_FRAME && fh->restricted_prediction_switch) {
      for (uint32_t i = 0; i < kNumRefFrames; i++) {
        if (sh->MLayerPresenceMap[ref(i).RefMLayerId][fh->obu_mlayer_id]) {
          ref(i).RefOrderHint = kRestrictedOh;
        }
      }
    }
    fh->FrameIsIntra =
        (fh->FrameType == INTRA_ONLY_FRAME || fh->FrameType == KEY_FRAME);
    if (fh->IsBridge || obu_type == OBU_OPEN_LOOP_KEY) {
      fh->immediate_output_frame = 0;
    } else {
      fh->immediate_output_frame_coded = true;
      if (!f(1, fh->immediate_output_frame)) {
        return false;
      }
    }
    if (fh->IsBridge || fh->immediate_output_frame ||
        sh->monotonic_output_order_flag) {
      fh->implicit_output_frame = 0;
    } else {
      fh->implicit_output_frame_coded = true;
      if (!f(1, fh->implicit_output_frame)) {
        return false;
      }
    }
  }
  if (sh->use_256x256_superblock) {
    fh->SbSize = fh->FrameIsIntra ? BLOCK_128X128 : BLOCK_256X256;
  } else if (sh->use_128x128_superblock) {
    fh->SbSize = BLOCK_128X128;
  } else {
    fh->SbSize = BLOCK_64X64;
  }
  fh->disable_cross_frame_cdf_init = 0;
  if (fh->IsBridge) {
    fh->primary_ref_frame = kPrimaryRefNone;
    fh->OrderHintLsbs = ref(fh->bridge_frame_ref_idx).RefOrderHintLsbs;
    fh->OrderHint = ref(fh->bridge_frame_ref_idx).RefOrderHint;
  } else {
    if (fh->FrameType == SWITCH_FRAME) {
      fh->frame_size_override_flag = 1;
    } else if (sh->single_picture_header_flag) {
      fh->frame_size_override_flag = 0;
    } else {
      fh->frame_size_override_flag_coded = true;
      if (!f(1, fh->frame_size_override_flag)) {
        return false;
      }
    }
    fh->order_hint_coded = true;
    if (!f(sh->OrderHintBits, fh->order_hint)) {
      return false;
    }
    fh->OrderHintLsbs = fh->order_hint;
    fh->OrderHint = GetDispOrderHint();
    if (fh->FrameIsIntra || fh->FrameType == SWITCH_FRAME) {
      fh->primary_ref_frame = kPrimaryRefNone;
    } else {
      fh->signal_primary_ref_frame_coded = true;
      if (!f(1, fh->signal_primary_ref_frame)) {
        return false;
      }
      if (!IsTipFrame(obu_type)) {
        fh->disable_cross_frame_cdf_init_coded = true;
        if (!f(1, fh->disable_cross_frame_cdf_init)) {
          return false;
        }
      }
      if (fh->signal_primary_ref_frame) {
        if (!f(3, fh->primary_ref_frame_coded)) {
          return false;
        }
        fh->primary_ref_frame = fh->primary_ref_frame_coded;
      } else {
        fh->primary_ref_frame = kPrimaryRefChoose;
      }
    }
  }
  if (fh->IsBridge) {
    if (!f(1, fh->bridge_frame_overwrite_flag)) {
      return false;
    }
  }
  uint32_t n = CeilLog2(NumRefFrames);
  if (fh->FrameType == KEY_FRAME) {
    if (obu_type == OBU_CLOSED_LOOP_KEY && sh->max_mlayer_id == 0) {
      fh->refresh_frame_flags = all_frames;
    } else if (sh->enable_short_refresh_frame_flags) {
      fh->frame_to_refresh_coded = true;
      if (!f(n, fh->frame_to_refresh)) {
        return false;
      }
      fh->refresh_frame_flags = 1u << fh->frame_to_refresh;
    } else {
      fh->refresh_frame_flags_coded = true;
      if (!f(NumRefFrames, fh->refresh_frame_flags)) {
        return false;
      }
    }
    if (obu_type == OBU_CLOSED_LOOP_KEY && first_picture_in_tu) {
      for (uint32_t i = 0; i < NumRefFrames; i++) {
        ref(i).RefValid = 0;
      }
    }
    if (obu_type == OBU_CLOSED_LOOP_KEY) {
      ctx->OlkEncountered = 0;
      ctx->OlkRefresh.fill(0);
    }
    if (obu_type == OBU_OPEN_LOOP_KEY) {
      ctx->OlkEncountered = 1;
      ctx->OlkRefresh[fh->obu_mlayer_id] = fh->refresh_frame_flags;
      if (fh->implicit_output_frame) {
        ctx->OlkTUOrderHint = fh->OrderHint;
      }
    }
  } else if (fh->IsBridge && !fh->bridge_frame_overwrite_flag) {
    fh->refresh_frame_flags = 1u << fh->bridge_frame_ref_idx;
  } else if (obu_type == OBU_RAS_FRAME && sh->max_mlayer_id == 0) {
    fh->refresh_frame_flags = 0;
    for (uint32_t i = 0; i < NumRefFrames; i++) {
      bool in_use = false;
      for (uint32_t id : fh->ref_long_term_id) {
        if (ref(i).RefLongTermId == static_cast<int32_t>(id)) {
          in_use = true;
        }
      }
      if (!ref(i).RefValid || !in_use) {
        fh->refresh_frame_flags |= (1u << i);
      }
    }
  } else if (fh->FrameType == SWITCH_FRAME) {
    fh->refresh_frame_flags_coded = true;
    if (!f(NumRefFrames, fh->refresh_frame_flags)) {
      return false;
    }
  } else if (sh->enable_short_refresh_frame_flags) {
    fh->has_refresh_frame_flags_coded = true;
    if (!f(1, fh->has_refresh_frame_flags)) {
      return false;
    }
    if (fh->has_refresh_frame_flags) {
      fh->frame_to_refresh_coded = true;
      if (!f(n, fh->frame_to_refresh)) {
        return false;
      }
      fh->refresh_frame_flags = 1u << fh->frame_to_refresh;
    } else {
      fh->refresh_frame_flags = 0;
    }
  } else {
    fh->refresh_frame_flags_coded = true;
    if (!f(NumRefFrames, fh->refresh_frame_flags)) {
      return false;
    }
  }
  AllowedFrames = ~uint64_t{0};
  if (fh->IsRegular && ctx->OlkEncountered && !first_picture_in_tu) {
    AllowedFrames = 0;
    for (uint32_t i = 0; i < kMaxNumMlayers; i++) {
      AllowedFrames |= ctx->OlkRefresh[i];
    }
    ctx->OlkRefresh[fh->obu_mlayer_id] |= fh->refresh_frame_flags;
    if (fh->immediate_output_frame || fh->implicit_output_frame) {
      ctx->OlkTUOrderHint = fh->OrderHint;
    }
  }
  return true;
}

bool Parse::ParseRest() {
  // frame_header_info() (Section 5.18.2), from the frame size on
  uint32_t obu_type = fh->obu_type;
  if (fh->FrameType == KEY_FRAME && fh->immediate_output_frame) {
    fh->OrderHints.fill(0);
  }
  if (fh->FrameIsIntra) {
    if (!FrameSize() || !ScreenContentParams() || !IntrabcParams()) {
      return false;
    }
    fh->NumTotalRefs = 0;
    fh->TipFrameMode = TIP_FRAME_DISABLED;
  } else {
    if (fh->FrameType == SWITCH_FRAME || fh->IsBridge) {
      explicitRefFrameMap = 1;
    } else if (sh->explicit_ref_frame_map) {
      fh->frame_explicit_ref_frame_map_coded = true;
      if (!f(1, fh->frame_explicit_ref_frame_map)) {
        return false;
      }
      explicitRefFrameMap = fh->frame_explicit_ref_frame_map;
    } else {
      explicitRefFrameMap = 0;
    }
    if (fh->IsBridge) {
      fh->NumTotalRefs = 1;
    } else if (explicitRefFrameMap) {
      fh->num_total_refs_coded = true;
      if (!f(3, fh->num_total_refs)) {
        return false;
      }
      fh->NumTotalRefs = fh->num_total_refs;
    } else {
      GetRefFrames(false);
    }
    if (fh->NumTotalRefs > kRefsPerFrame) {
      return false;
    }
    for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
      if (fh->IsBridge) {
        fh->ref_frame_idx[i] = fh->bridge_frame_ref_idx;
      } else if (explicitRefFrameMap) {
        fh->ref_frame_idx_coded = true;
        if (!f(CeilLog2(NumRefFrames), fh->ref_frame_idx[i])) {
          return false;
        }
      }
    }
    if (fh->IsBridge) {
      fh->bridge_frame_size_coded = true;
      if (!f(sh->frame_width_bits_minus_1 + 1,
             fh->bridge_frame_width_minus_1) ||
          !f(sh->frame_height_bits_minus_1 + 1,
             fh->bridge_frame_height_minus_1)) {
        return false;
      }
      const auto& bridge_ref = ref(fh->bridge_frame_ref_idx);
      fh->FrameWidth = std::min(bridge_ref.RefFrameWidth,
                                fh->bridge_frame_width_minus_1 + 1);
      fh->FrameHeight = std::min(bridge_ref.RefFrameHeight,
                                 fh->bridge_frame_height_minus_1 + 1);
      if (!ComputeImageSize()) {
        return false;
      }
    } else if (fh->frame_size_override_flag && fh->FrameType != SWITCH_FRAME) {
      // frame_size_with_refs() (Section 5.18.4.3)
      uint32_t found_ref = 0;
      for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
        if (!f(1, found_ref)) {
          return false;
        }
        fh->found_ref.push_back(found_ref);
        if (found_ref == 1) {
          fh->FrameWidth = ref(fh->ref_frame_idx[i]).RefFrameWidth;
          fh->FrameHeight = ref(fh->ref_frame_idx[i]).RefFrameHeight;
          break;
        }
      }
      if (fh->NumTotalRefs == 0 || found_ref == 0) {
        if (!FrameSize()) {
          return false;
        }
      } else if (!ComputeImageSize()) {
        return false;
      }
    } else {
      if (!FrameSize()) {
        return false;
      }
    }
    if (!explicitRefFrameMap) {
      GetRefFrames(true);
    }
    if (sh->enable_bru && fh->FrameType == INTER_FRAME &&
        !IsTipFrame(obu_type) && !fh->IsBridge) {
      fh->use_bru_coded = true;
      if (!f(1, fh->use_bru)) {
        return false;
      }
      if (fh->use_bru) {
        if (!f(CeilLog2(fh->NumTotalRefs), fh->bru_ref) ||
            !f(1, fh->bru_inactive)) {
          return false;
        }
        if (fh->bru_ref >= fh->NumTotalRefs) {
          return false;
        }
      }
    }
    if (explicitRefFrameMap) {
      for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
        ScoresDistance[i] = GetRelativeDist(
            fh->OrderHint, ref(fh->ref_frame_idx[i]).RefOrderHint);
      }
    }
    GetPastFutureCurRefLists();
    if (fh->FrameType == SWITCH_FRAME || !sh->enable_ref_frame_mvs ||
        fh->IsBridge || fh->bru_inactive) {
      fh->use_ref_frame_mvs = 0;
    } else {
      fh->use_ref_frame_mvs_coded = true;
      if (!f(1, fh->use_ref_frame_mvs)) {
        return false;
      }
    }
    if (fh->use_ref_frame_mvs && fh->NumTotalRefs > 1 &&
        fh->SbSize != BLOCK_64X64) {
      fh->tmvp_sample_step_minus_1_coded = true;
      if (!f(1, fh->tmvp_sample_step_minus_1)) {
        return false;
      }
    }
    for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
      fh->OrderHints[i] = ref(fh->ref_frame_idx[i]).RefOrderHint;
    }
    if (sh->enable_tip && (fh->use_ref_frame_mvs && fh->NumTotalRefs >= 2) &&
        !fh->bru_inactive) {
      if (sh->EnableTipOutput && IsTipFrame(obu_type)) {
        fh->TipFrameMode = TIP_FRAME_AS_OUTPUT;
      } else {
        fh->tip_frame_mode_coded = true;
        if (!f(1, fh->tip_frame_mode)) {
          return false;
        }
        fh->TipFrameMode = fh->tip_frame_mode;
      }
      if (!FrameOpflRefineType()) {
        return false;
      }
      if (fh->TipFrameMode != TIP_FRAME_DISABLED && sh->enable_tip_hole_fill) {
        fh->allow_tip_hole_fill_coded = true;
        if (!f(1, fh->allow_tip_hole_fill)) {
          return false;
        }
      }
      bool uses_equal_weight =
          sh->enable_tip_refinemv && fh->NumFutureRefs > 0 &&
          fh->NumPastRefs > 0 &&
          (fh->opfl_refine_type != REFINE_NONE || sh->enable_refinemv);
      if (!(fh->TipFrameMode == TIP_FRAME_DISABLED || uses_equal_weight)) {
        fh->tip_global_wtd_index_coded = true;
        if (!f(3, fh->tip_global_wtd_index)) {
          return false;
        }
      }
      if (fh->TipFrameMode == TIP_FRAME_AS_OUTPUT) {
        fh->tip_mv_coded = true;
        if (!f(1, fh->tip_mv_zero)) {
          return false;
        }
        if (!fh->tip_mv_zero) {
          if (!f(4, fh->tip_mv_row) || !f(4, fh->tip_mv_col)) {
            return false;
          }
          if (fh->tip_mv_row != 0 && !f(1, fh->tip_mv_row_sign)) {
            return false;
          }
          if (fh->tip_mv_col != 0 && !f(1, fh->tip_mv_col_sign)) {
            return false;
          }
        }
        if (!f(1, fh->tip_sharp)) {
          return false;
        }
        if (!fh->tip_sharp && !f(1, fh->tip_regular)) {
          return false;
        }
      }
    } else {
      fh->TipFrameMode = TIP_FRAME_DISABLED;
      if (!fh->bru_inactive && !fh->IsBridge) {
        if (!FrameOpflRefineType()) {
          return false;
        }
      }
    }
    if (fh->TipFrameMode != TIP_FRAME_AS_OUTPUT && !fh->bru_inactive &&
        !fh->IsBridge) {
      fh->inter_tools_read = true;
      if (!ScreenContentParams() || !IntrabcParams()) {
        return false;
      }
      fh->max_drl_bits_minus_1 = sh->seq_max_drl_bits_minus_1;
      if (sh->allow_frame_max_drl_bits) {
        fh->change_drl_coded = true;
        if (!f(1, fh->change_drl)) {
          return false;
        }
        if (fh->change_drl) {
          if (!ReadNs(bb, kMaxRefMvStackSize - 2, fh->max_drl_bits_minus_1)) {
            return false;
          }
          if (fh->max_drl_bits_minus_1 >= sh->seq_max_drl_bits_minus_1) {
            fh->max_drl_bits_minus_1 += 1;
          }
        }
      }
      if (!fh->force_integer_mv) {
        fh->use_qtr_precision_mv_coded = true;
        if (!f(1, fh->use_qtr_precision_mv)) {
          return false;
        }
        if (!fh->use_qtr_precision_mv) {
          fh->allow_high_precision_mv_coded = true;
          if (!f(1, fh->allow_high_precision_mv)) {
            return false;
          }
        }
      }
      // read_interpolation_filter() (Section 5.18.5.1)
      if (!f(1, fh->is_filter_switchable)) {
        return false;
      }
      if (fh->is_filter_switchable) {
        fh->interpolation_filter = SWITCHABLE;
      } else if (!f(2, fh->interpolation_filter)) {
        return false;
      }
      for (uint32_t mode = kInterIntra; mode < kMotionModes; mode++) {
        if (!sh->seq_frame_motion_modes_present_flag) {
          fh->frame_enabled_motion_modes[mode] =
              sh->seq_enabled_motion_modes[mode];
        } else if (sh->seq_enabled_motion_modes[mode]) {
          fh->frame_enabled_motion_modes_coded[mode] = 1;
          if (!f(1, fh->frame_enabled_motion_modes[mode])) {
            return false;
          }
        } else {
          fh->frame_enabled_motion_modes[mode] = 0;
        }
      }
    }
  }
  if (fh->TipFrameMode == TIP_FRAME_AS_OUTPUT) {
    if (sh->enable_tip_explicit_qp) {
      fh->quantization_params =
          Av2QuantizationParamsParser::ParseQuantizationParams(bb,
                                                               QuantInput());
      if (fh->quantization_params == nullptr) {
        return false;
      }
    }
    if (sh->enable_df_sub_pu) {
      fh->tip_allow_df_sub_pu_coded = true;
      if (!f(1, fh->allow_df_sub_pu)) {
        return false;
      }
    }
    if (fh->allow_df_sub_pu) {
      fh->apply_deblocking_filter_tip_coded = true;
      if (!f(1, fh->apply_deblocking_filter_tip)) {
        return false;
      }
    }
  }
  if (fh->TipFrameMode == TIP_FRAME_AS_OUTPUT || fh->bru_inactive ||
      fh->IsBridge) {
    uint32_t base_q_idx = 0;
    if (fh->bru_inactive || fh->IsBridge) {
      uint32_t ref_idx;
      if (fh->IsBridge) {
        if (!TileInfo()) {
          return false;
        }
        ref_idx = fh->bridge_frame_ref_idx;
      } else {
        ref_idx = fh->ref_frame_idx[fh->bru_ref];
      }
      base_q_idx = ref(ref_idx).RefBaseQIdx;
      fh->BaseQIdx = base_q_idx;
      fh->DeltaQUAc = ref(ref_idx).RefDeltaQUAc;
      fh->DeltaQVAc = ref(ref_idx).RefDeltaQVAc;
      SetPrimaryRefFrame(base_q_idx);
    } else if (fh->apply_deblocking_filter_tip) {
      if (!TileInfo()) {
        return false;
      }
    }
    if (!FilmGrainConfig()) {
      return false;
    }
  } else {
    fh->disable_cdf_update_coded = true;
    if (!f(1, fh->disable_cdf_update)) {
      return false;
    }
  }
  if (fh->bru_inactive || fh->IsBridge) {
    fh->header_only = true;
    return true;
  }
  if (fh->TipFrameMode == TIP_FRAME_AS_OUTPUT) {
    if (fh->quantization_params != nullptr) {
      fh->BaseQIdx = fh->quantization_params->base_q_idx;
      fh->DeltaQUAc = fh->quantization_params->DeltaQUAc;
      fh->DeltaQVAc = fh->quantization_params->DeltaQVAc;
    } else if (ClosestPast != kNone && ClosestFuture != kNone) {
      const auto& r0 = ref(fh->ref_frame_idx[ClosestPast]);
      const auto& r1 = ref(fh->ref_frame_idx[ClosestFuture]);
      fh->BaseQIdx = (r0.RefBaseQIdx + r1.RefBaseQIdx + 1U) >> 1U;
      // the deltas can be negative, and the spec's >> is an arithmetic
      // right shift, which is what >> does on a signed value here
      // NOLINTBEGIN(bugprone-signed-bitwise)
      fh->DeltaQUAc = (r0.RefDeltaQUAc + r1.RefDeltaQUAc + 1) >> 1;
      fh->DeltaQVAc = (r0.RefDeltaQVAc + r1.RefDeltaQVAc + 1) >> 1;
      // NOLINTEND(bugprone-signed-bitwise)
    }
    fh->header_only = true;
    return true;
  }

  fh->full_header_read = true;
  if (!TileInfo()) {
    return false;
  }
  fh->quantization_params =
      Av2QuantizationParamsParser::ParseQuantizationParams(bb, QuantInput());
  if (fh->quantization_params == nullptr) {
    return false;
  }
  const auto& qp = *fh->quantization_params;
  fh->BaseQIdx = qp.base_q_idx;
  fh->DeltaQUAc = qp.DeltaQUAc;
  fh->DeltaQVAc = qp.DeltaQVAc;
  SetPrimaryRefFrame(qp.base_q_idx);

  Av2SegmentationParamsParser::SegmentationParamsInput seg_input;
  seg_input.cur_mfh_id = fh->cur_mfh_id;
  if (fh->multi_frame_header != nullptr) {
    const auto& mfh = *fh->multi_frame_header;
    seg_input.mfh_seg_info_present_flag = mfh.mfh_seg_info_present_flag;
    seg_input.mfh_ext_seg_flag = mfh.mfh_ext_seg_flag;
    seg_input.mfh_allow_seg_info_change = mfh.mfh_allow_seg_info_change;
    seg_input.mfh_seg_info = mfh.seg_info.get();
  }
  seg_input.enable_ext_seg = sh->enable_ext_seg;
  seg_input.seq_seg_info_present_flag = sh->seq_seg_info_present_flag;
  seg_input.seq_allow_seg_info_change = sh->seq_allow_seg_info_change;
  seg_input.seq_seg_info = sh->seg_info.get();
  seg_input.MaxSegments = sh->MaxSegments;
  seg_input.DerivedPrimaryRefFrame = fh->DerivedPrimaryRefFrame;
  seg_input.FrameType = fh->FrameType;
  fh->segmentation_params =
      Av2SegmentationParamsParser::ParseSegmentationParams(bb, seg_input);
  if (fh->segmentation_params == nullptr) {
    return false;
  }
  const auto& sp = *fh->segmentation_params;

  // setup_qm_params() (Section 5.18.6.2)
  if (!f(1, fh->using_qmatrix)) {
    return false;
  }
  if (fh->using_qmatrix) {
    if (sp.segmentation_enabled) {
      if (!f(2, fh->pic_qm_num_minus_1)) {
        return false;
      }
    }
    uint32_t qm_num = fh->pic_qm_num_minus_1 + 1;
    for (uint32_t i = 0; i < qm_num; i++) {
      uint32_t qm_y, qm_uv_same_as_y = 0, qm_u, qm_v;
      if (!f(4, qm_y)) {
        return false;
      }
      qm_u = qm_v = qm_y;
      if (sh->NumPlanes > 1) {
        if (!f(1, qm_uv_same_as_y)) {
          return false;
        }
        if (!qm_uv_same_as_y) {
          if (!f(4, qm_u)) {
            return false;
          }
          qm_v = qm_u;
          if (sh->separate_uv_delta_q && !f(4, qm_v)) {
            return false;
          }
        }
      }
      fh->qm_y.push_back(qm_y);
      fh->qm_uv_same_as_y.push_back(qm_uv_same_as_y);
      fh->qm_u.push_back(qm_u);
      fh->qm_v.push_back(qm_v);
    }
  }
  // delta_q_params() (Section 5.18.7.8)
  if (qp.base_q_idx > 0) {
    if (!f(1, fh->delta_q_present)) {
      return false;
    }
  }
  if (fh->delta_q_present) {
    if (!f(2, fh->delta_q_res)) {
      return false;
    }
  }
  // the lossless segments, and qm_index
  fh->CodedLossless = 1;
  for (uint32_t segment_id = 0; segment_id < sh->MaxSegments; segment_id++) {
    // get_qindex( 1, segmentId )
    int32_t qindex = static_cast<int32_t>(qp.base_q_idx);
    if (sp.segmentation_enabled && sp.FeatureEnabled[segment_id][kSegLvlAltQ]) {
      qindex = Clip3(0, static_cast<int32_t>(sh->MaxQ),
                     qindex + sp.FeatureData[segment_id][kSegLvlAltQ]);
    }
    bool lossless = qindex == 0 && fh->delta_q_present == 0 &&
                    qp.DeltaQYDc + sh->BaseYDcDeltaQ <= 0 &&
                    qp.DeltaQUDc + sh->BaseUVDcDeltaQ <= 0 &&
                    qp.DeltaQVDc + sh->BaseUVDcDeltaQ <= 0 &&
                    qp.DeltaQUAc + sh->BaseUVAcDeltaQ <= 0 &&
                    qp.DeltaQVAc + sh->BaseUVAcDeltaQ <= 0;
    if (!lossless) {
      fh->CodedLossless = 0;
    }
    if (fh->using_qmatrix && !lossless) {
      uint32_t qm_index;
      if (!f(CeilLog2(fh->pic_qm_num_minus_1 + 1), qm_index)) {
        return false;
      }
      fh->qm_index.push_back(qm_index);
    }
  }
  if (fh->CodedLossless) {
    fh->allow_tcq = 0;
  } else if (sh->choose_tcq_per_frame) {
    fh->allow_tcq_coded = true;
    if (!f(1, fh->allow_tcq)) {
      return false;
    }
  } else {
    fh->allow_tcq = sh->enable_tcq;
  }
  if (!(fh->CodedLossless || !sh->enable_parity_hiding || fh->allow_tcq)) {
    fh->allow_parity_hiding_coded = true;
    if (!f(1, fh->allow_parity_hiding)) {
      return false;
    }
  }

  // deblocking_filter_params(), gdf_params(), and cdef_params()
  Av2FilterParamsParser::FilterParamsInput filter_input;
  filter_input.CodedLossless = fh->CodedLossless;
  filter_input.FrameType = fh->FrameType;
  filter_input.NumPlanes = sh->NumPlanes;
  filter_input.single_picture_header_flag = sh->single_picture_header_flag;
  filter_input.enable_df_sub_pu = sh->enable_df_sub_pu;
  filter_input.df_par_bits_minus_2 = sh->df_par_bits_minus_2;
  filter_input.enable_gdf = sh->enable_gdf;
  filter_input.gdf_unit_matches_sb_size = sh->gdf_unit_matches_sb_size;
  filter_input.disable_loopfilters_across_tiles =
      sh->disable_loopfilters_across_tiles;
  filter_input.enable_cdef = sh->enable_cdef;
  filter_input.CdefOnSkipTxfm = sh->CdefOnSkipTxfm;
  if (fh->multi_frame_header != nullptr) {
    filter_input.mfh_deblocking_filter_update =
        fh->multi_frame_header->mfh_deblocking_filter_update;
    filter_input.mfh_apply_deblocking_filter =
        fh->multi_frame_header->mfh_apply_deblocking_filter;
  }
  const auto& ti = *fh->tile_info;
  filter_input.SbSize = fh->SbSize;
  filter_input.MiCols = fh->MiCols;
  filter_input.MiRows = fh->MiRows;
  filter_input.TileCols = ti.TileCols;
  filter_input.TileRows = ti.TileRows;
  filter_input.MiColStarts = ti.MiColStarts;
  filter_input.MiRowStarts = ti.MiRowStarts;
  fh->deblocking_filter_params =
      Av2FilterParamsParser::ParseDeblockingFilterParams(bb, filter_input);
  if (fh->deblocking_filter_params == nullptr) {
    return false;
  }
  fh->allow_df_sub_pu = fh->deblocking_filter_params->allow_df_sub_pu;
  fh->gdf_params = Av2FilterParamsParser::ParseGdfParams(bb, filter_input);
  if (fh->gdf_params == nullptr) {
    return false;
  }
  fh->cdef_params = Av2FilterParamsParser::ParseCdefParams(bb, filter_input);
  if (fh->cdef_params == nullptr) {
    return false;
  }

  // lr_params()
  Av2LrParamsParser::LrParamsInput lr_input;
  lr_input.CodedLossless = fh->CodedLossless;
  lr_input.enable_restoration = sh->enable_restoration;
  lr_input.lr_tools_disable = sh->lr_tools_disable;
  lr_input.NumPlanes = sh->NumPlanes;
  lr_input.SubsamplingX = sh->SubsamplingX;
  lr_input.SubsamplingY = sh->SubsamplingY;
  lr_input.SbSize = fh->SbSize;
  lr_input.FrameIsIntra = fh->FrameIsIntra;
  lr_input.FrameType = fh->FrameType;
  lr_input.NumTotalRefs = fh->NumTotalRefs;
  for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
    const auto& r = ref(fh->ref_frame_idx[i]);
    lr_input.refs.push_back(&r.lr);
    lr_input.ref_restricted.push_back(fh->OrderHints[i] == kRestrictedOh);
  }
  fh->lr_params = Av2LrParamsParser::ParseLrParams(bb, lr_input);
  if (fh->lr_params == nullptr) {
    return false;
  }

  // ccso_params()
  Av2CcsoParamsParser::CcsoParamsInput ccso_input;
  ccso_input.CodedLossless = fh->CodedLossless;
  ccso_input.enable_ccso = sh->enable_ccso;
  ccso_input.ccso_unit_matches_sb_size = sh->ccso_unit_matches_sb_size;
  ccso_input.single_picture_header_flag = sh->single_picture_header_flag;
  ccso_input.NumPlanes = sh->NumPlanes;
  ccso_input.FrameIsIntra = fh->FrameIsIntra;
  ccso_input.FrameType = fh->FrameType;
  ccso_input.SbSize = fh->SbSize;
  ccso_input.TileCols = ti.TileCols;
  ccso_input.TileRows = ti.TileRows;
  ccso_input.MiColStarts = ti.MiColStarts;
  ccso_input.MiRowStarts = ti.MiRowStarts;
  ccso_input.NumTotalRefs = fh->NumTotalRefs;
  for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
    const auto& r = ref(fh->ref_frame_idx[i]);
    ccso_input.ref_ccso_params.push_back(&r.ccso);
  }
  fh->ccso_params = Av2CcsoParamsParser::ParseCcsoParams(bb, ccso_input);
  if (fh->ccso_params == nullptr) {
    return false;
  }

  // read_tx_mode() (Section 5.18.8.1)
  if (fh->CodedLossless) {
    fh->TxMode = ONLY_4X4;
  } else {
    fh->tx_mode_select_coded = true;
    if (!f(1, fh->tx_mode_select)) {
      return false;
    }
    fh->TxMode = fh->tx_mode_select ? TX_MODE_SELECT : TX_MODE_LARGEST;
  }
  // frame_reference_mode() (Section 5.18.8.3)
  if (!fh->FrameIsIntra) {
    fh->reference_select_coded = true;
    if (!f(1, fh->reference_select)) {
      return false;
    }
  }
  // skip_mode_params() (Section 5.18.8.2)
  if (!fh->FrameIsIntra && fh->FrameType != SWITCH_FRAME) {
    fh->skip_mode_present_coded = true;
    if (!f(1, fh->skip_mode_present)) {
      return false;
    }
  }
  if (!fh->FrameIsIntra && sh->enable_bawp) {
    fh->allow_bawp_coded = true;
    if (!f(1, fh->allow_bawp)) {
      return false;
    }
  }
  if (!fh->FrameIsIntra && fh->frame_enabled_motion_modes[kDeltaWarp]) {
    fh->allow_warpmv_mode_coded = true;
    if (!f(1, fh->allow_warpmv_mode)) {
      return false;
    }
  }
  if (!f(2, fh->reduced_tx_set)) {
    return false;
  }

  // global_motion_params()
  Av2GlobalMotionParamsParser::GlobalMotionParamsInput gm_input;
  gm_input.FrameIsIntra = fh->FrameIsIntra;
  gm_input.enable_global_motion = sh->enable_global_motion;
  gm_input.FrameType = fh->FrameType;
  gm_input.NumTotalRefs = fh->NumTotalRefs;
  gm_input.OrderHint = fh->OrderHint;
  for (uint32_t i = 0; i < fh->NumTotalRefs; i++) {
    const auto& r = ref(fh->ref_frame_idx[i]);
    gm_input.OrderHints.push_back(fh->OrderHints[i]);
    gm_input.refs.push_back(&r.gm);
  }
  fh->global_motion_params =
      Av2GlobalMotionParamsParser::ParseGlobalMotionParams(bb, gm_input);
  if (fh->global_motion_params == nullptr) {
    return false;
  }

  return FilmGrainConfig();
}
}  // namespace

std::shared_ptr<Av2FrameHeaderParser::FrameHeaderState>
Av2FrameHeaderParser::ParseFrameHeader(BitBuffer* bit_buffer, uint32_t obu_type,
                                       uint32_t obu_tlayer_id,
                                       uint32_t obu_mlayer_id,
                                       uint32_t first_picture_in_tu,
                                       Av2XlayerContext* context) noexcept {
  // AV2 frame_header( 1 ) parser.
  // Section 5.18.1 ("General frame header syntax") of the AV2 spec.
  if (context == nullptr) {
    return nullptr;
  }
  auto fh = std::make_shared<FrameHeaderState>();
  fh->obu_type = obu_type;
  fh->obu_tlayer_id = obu_tlayer_id;
  fh->obu_mlayer_id = obu_mlayer_id;
  Parse parse;
  parse.bb = bit_buffer;
  parse.fh = fh.get();
  parse.sh = nullptr;
  parse.ctx = context;
  parse.first_picture_in_tu = first_picture_in_tu;
  parse.NumRefFrames = 0;
  size_t start_bit_pos = get_position(bit_buffer);
  if (!parse.ParseInfo()) {
    return nullptr;
  }
  if (!fh->ShowExistingFrame && !parse.ParseRest()) {
    return nullptr;
  }
  fh->NumFrameHeaderBits = get_position(bit_buffer) - start_bit_pos;
  return fh;
}

void Av2FrameHeaderParser::UpdateReferenceFrames(
    const FrameHeaderState& fh, Av2XlayerContext* context) noexcept {
  // Section 7.23 ("Reference frame update process")
  context->FrameCounter += 1;
  uint32_t first = 1;
  for (uint32_t i = 0; i < kNumRefFrames; i++) {
    if (((fh.refresh_frame_flags >> i) & 1U) == 0) {
      continue;
    }
    auto& r = context->refs[i];
    r.RefValid =
        (fh.FrameType == KEY_FRAME || fh.FrameType == SWITCH_FRAME) ? first : 1;
    first = 0;
    r.RefFrameWidth = fh.FrameWidth;
    r.RefFrameHeight = fh.FrameHeight;
    r.RefMiCols = fh.MiCols;
    r.RefMiRows = fh.MiRows;
    r.RefFrameType = fh.FrameType;
    r.RefLongTermId = fh.LongTermId;
    r.RefImplicitOutputFrame = fh.implicit_output_frame;
    r.RefImmediateOutputFrame = fh.immediate_output_frame;
    r.RefOrderHint = fh.OrderHint;
    r.RefOrderHintLsbs = fh.OrderHintLsbs;
    r.RefBaseQIdx = fh.BaseQIdx;
    r.RefDeltaQUAc = fh.DeltaQUAc;
    r.RefDeltaQVAc = fh.DeltaQVAc;
    r.RefCounter = static_cast<uint32_t>(context->FrameCounter);
    r.RefTLayerId = fh.obu_tlayer_id;
    r.RefMLayerId = fh.obu_mlayer_id;
    r.gm.NumTotalRefs = fh.NumTotalRefs;
    r.gm.SavedOrderHints = fh.OrderHints;
    r.gm.SavedGmParams = (fh.global_motion_params != nullptr)
                             ? fh.global_motion_params->gm_params
                             : GetDefaultGmParams();
    if (fh.lr_params != nullptr) {
      r.lr.frame_filters_on = fh.lr_params->frame_filters_on;
      r.lr.NumFilterClasses = fh.lr_params->NumFilterClasses;
      r.lr.FrameLrWienerNs = fh.lr_params->FrameLrWienerNs;
    } else {
      r.lr.frame_filters_on.fill(0);
    }
    if (fh.ccso_params != nullptr) {
      for (uint32_t plane = 0; plane < kMaxNumPlanes; plane++) {
        r.ccso[plane] = fh.ccso_params->params[plane];
        r.ccso[plane].CcsoLumaSizeLog2 = fh.ccso_params->CcsoLumaSizeLog2;
        r.ccso[plane].ccso_planes = fh.ccso_params->ccso_planes[plane];
      }
    } else {
      for (auto& plane_params : r.ccso) {
        plane_params.ccso_planes = 0;
      }
    }
  }
}

#ifdef FDUMP_DEFINE
void Av2FrameHeaderParser::FrameHeaderState::fdump(FILE* outfp,
                                                   int indent_level) const {
  fprintf(outfp, "frame_header {");
  indent_level = indent_level_incr(indent_level);
#define FDUMP_FIELD(field)                                  \
  do {                                                      \
    fdump_indent_level(outfp, indent_level);                \
    fprintf(outfp, #field ": %" PRIu32, (uint32_t)(field)); \
  } while (0)
#define FDUMP_CODED(field) \
  if (field##_coded) {     \
    FDUMP_FIELD(field);    \
  }

  FDUMP_CODED(cur_mfh_id)
  if (seq_header_id_coded) {
    FDUMP_FIELD(seq_header_id_in_frame_header);
  }
  if (IsBridge) {
    FDUMP_FIELD(bridge_frame_ref_idx);
  }
  if (ShowExistingFrame) {
    FDUMP_FIELD(frame_to_show_map_idx);
    FDUMP_FIELD(derive_sef_order_hint);
    if (!derive_sef_order_hint) {
      FDUMP_FIELD(sef_order_hint);
    }
  }
  FDUMP_CODED(restricted_prediction_switch)
  FDUMP_CODED(frame_is_inter)
  FDUMP_CODED(long_term_id_plus_1)
  FDUMP_CODED(num_key_ref_frames)
  if (!ref_long_term_id.empty()) {
    fdump_uint32_vector(outfp, indent_level, "ref_long_term_id",
                        ref_long_term_id);
  }
  FDUMP_CODED(immediate_output_frame)
  FDUMP_CODED(implicit_output_frame)
  FDUMP_CODED(frame_size_override_flag)
  FDUMP_CODED(order_hint)
  FDUMP_CODED(signal_primary_ref_frame)
  FDUMP_CODED(disable_cross_frame_cdf_init)
  if (signal_primary_ref_frame) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "primary_ref_frame: %" PRIu32, primary_ref_frame_coded);
  }
  if (IsBridge) {
    FDUMP_FIELD(bridge_frame_overwrite_flag);
  }
  FDUMP_CODED(has_refresh_frame_flags)
  FDUMP_CODED(frame_to_refresh)
  FDUMP_CODED(refresh_frame_flags)
  FDUMP_CODED(frame_explicit_ref_frame_map)
  FDUMP_CODED(num_total_refs)
  if (ref_frame_idx_coded) {
    fdump_uint32_array(outfp, indent_level, "ref_frame_idx",
                       ref_frame_idx.data(), NumTotalRefs);
  }
  if (!found_ref.empty()) {
    fdump_uint32_vector(outfp, indent_level, "found_ref", found_ref);
  }
  if (frame_size_coded) {
    FDUMP_FIELD(frame_width_minus_1);
    FDUMP_FIELD(frame_height_minus_1);
  }
  if (bridge_frame_size_coded) {
    FDUMP_FIELD(bridge_frame_width_minus_1);
    FDUMP_FIELD(bridge_frame_height_minus_1);
  }
  FDUMP_CODED(use_bru)
  if (use_bru) {
    FDUMP_FIELD(bru_ref);
    FDUMP_FIELD(bru_inactive);
  }
  FDUMP_CODED(use_ref_frame_mvs)
  FDUMP_CODED(tmvp_sample_step_minus_1)
  FDUMP_CODED(tip_frame_mode)
  FDUMP_CODED(opfl_refine_type)
  FDUMP_CODED(opfl_refine_all)
  FDUMP_CODED(allow_tip_hole_fill)
  FDUMP_CODED(tip_global_wtd_index)
  if (tip_mv_coded) {
    FDUMP_FIELD(tip_mv_zero);
    if (!tip_mv_zero) {
      FDUMP_FIELD(tip_mv_row);
      FDUMP_FIELD(tip_mv_col);
      if (tip_mv_row != 0) {
        FDUMP_FIELD(tip_mv_row_sign);
      }
      if (tip_mv_col != 0) {
        FDUMP_FIELD(tip_mv_col_sign);
      }
    }
    FDUMP_FIELD(tip_sharp);
    if (!tip_sharp) {
      FDUMP_FIELD(tip_regular);
    }
  }
  FDUMP_CODED(allow_screen_content_tools)
  FDUMP_CODED(force_integer_mv)
  if (intrabc_params_read) {
    FDUMP_FIELD(allow_intrabc);
    if (allow_intrabc) {
      if (FrameIsIntra) {
        FDUMP_FIELD(allow_global_intrabc);
        if (allow_global_intrabc) {
          FDUMP_FIELD(allow_local_intrabc);
        }
      }
      if (change_bvp_drl) {
        FDUMP_FIELD(change_bvp_drl);
        FDUMP_FIELD(max_bvp_drl_bits_minus_1);
      }
    }
  }
  FDUMP_CODED(change_drl)
  if (change_drl) {
    FDUMP_FIELD(max_drl_bits_minus_1);
  }
  FDUMP_CODED(use_qtr_precision_mv)
  FDUMP_CODED(allow_high_precision_mv)
  if (inter_tools_read) {
    FDUMP_FIELD(is_filter_switchable);
    if (!is_filter_switchable) {
      FDUMP_FIELD(interpolation_filter);
    }
    for (uint32_t mode = kInterIntra; mode < kMotionModes; mode++) {
      if (frame_enabled_motion_modes_coded[mode]) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "frame_enabled_motion_modes[%" PRIu32 "]: %" PRIu32,
                mode, frame_enabled_motion_modes[mode]);
      }
    }
  }
  if (tip_allow_df_sub_pu_coded) {
    FDUMP_FIELD(allow_df_sub_pu);
  }
  FDUMP_CODED(apply_deblocking_filter_tip)
  FDUMP_CODED(disable_cdf_update)
  if (tile_info != nullptr) {
    fdump_indent_level(outfp, indent_level);
    tile_info->fdump(outfp, indent_level);
  }
  if (quantization_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    quantization_params->fdump(outfp, indent_level);
  }
  if (segmentation_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    segmentation_params->fdump(outfp, indent_level);
  }
  if (full_header_read) {
    FDUMP_FIELD(using_qmatrix);
    if (using_qmatrix) {
      FDUMP_FIELD(pic_qm_num_minus_1);
      fdump_uint32_vector(outfp, indent_level, "qm_y", qm_y);
      fdump_uint32_vector(outfp, indent_level, "qm_u", qm_u);
      fdump_uint32_vector(outfp, indent_level, "qm_v", qm_v);
      fdump_uint32_vector(outfp, indent_level, "qm_index", qm_index);
    }
    if (quantization_params != nullptr && quantization_params->base_q_idx > 0) {
      FDUMP_FIELD(delta_q_present);
    }
    if (delta_q_present) {
      FDUMP_FIELD(delta_q_res);
    }
  }
  FDUMP_CODED(allow_tcq)
  FDUMP_CODED(allow_parity_hiding)
  if (deblocking_filter_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    deblocking_filter_params->fdump(outfp, indent_level);
  }
  if (gdf_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    gdf_params->fdump(outfp, indent_level);
  }
  if (cdef_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    cdef_params->fdump(outfp, indent_level);
  }
  if (lr_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    lr_params->fdump(outfp, indent_level);
  }
  if (ccso_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    ccso_params->fdump(outfp, indent_level);
  }
  FDUMP_CODED(tx_mode_select)
  FDUMP_CODED(reference_select)
  FDUMP_CODED(skip_mode_present)
  FDUMP_CODED(allow_bawp)
  FDUMP_CODED(allow_warpmv_mode)
  if (full_header_read) {
    FDUMP_FIELD(reduced_tx_set);
  }
  if (global_motion_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    global_motion_params->fdump(outfp, indent_level);
  }
  FDUMP_CODED(apply_grain)
  if (apply_grain) {
    FDUMP_FIELD(fgm_id);
    FDUMP_FIELD(grain_seed);
  }

  // derived values
  FDUMP_FIELD(FrameType);
  FDUMP_FIELD(OrderHint);
  FDUMP_FIELD(FrameWidth);
  FDUMP_FIELD(FrameHeight);
  FDUMP_FIELD(NumTotalRefs);
  if (NumTotalRefs > 0 && !ref_frame_idx_coded) {
    fdump_uint32_array(outfp, indent_level, "RefFrameIdx", ref_frame_idx.data(),
                       NumTotalRefs);
  }
  if (NumTotalRefs > 0) {
    fdump_int32_array(outfp, indent_level, "OrderHints", OrderHints.data(),
                      NumTotalRefs);
  }
  FDUMP_FIELD(TipFrameMode);
#undef FDUMP_CODED
#undef FDUMP_FIELD

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
