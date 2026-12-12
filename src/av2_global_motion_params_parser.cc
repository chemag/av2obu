/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_global_motion_params_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <cstdlib>
#include <memory>

#include "av2_common.h"

namespace av2obu {

namespace {
const int32_t kWarpedModelOne =
    static_cast<int32_t>(1U << kWarpedModelPrecBits);
const int32_t kDefaultWarpParams[kNumGmParams] = {0, 0, kWarpedModelOne,
                                                  0, 0, kWarpedModelOne};
const uint32_t kGmTransPrecDiff = kWarpedModelPrecBits - kGmTransPrecBits;
const uint32_t kGmAlphaPrecDiff = kWarpedModelPrecBits - kGmAlphaPrecBits;
// Section 5.18.9.1: Param_Shift[], Param_Min[], and Param_Max[]
const uint32_t kParamShift[kNumGmParams] = {kGmTransPrecDiff, kGmTransPrecDiff,
                                            kGmAlphaPrecDiff, kGmAlphaPrecDiff,
                                            kGmAlphaPrecDiff, kGmAlphaPrecDiff};
const int32_t kParamMax[kNumGmParams] = {kGmTransMax, kGmTransMax, kGmAlphaMax,
                                         kGmAlphaMax, kGmAlphaMax, kGmAlphaMax};

// Section 7.13.3.22 ("Resolve divisor process"): Div_Lut[].
const uint32_t kDivLutBits = 7;
const uint32_t kDivLutPrecBits = 9;
const int32_t kDivLut[129] = {
    512, 508, 504, 500, 496, 493, 489, 485, 482, 478, 475, 471, 468, 465, 462,
    458, 455, 452, 449, 446, 443, 440, 437, 434, 431, 428, 426, 423, 420, 417,
    415, 412, 410, 407, 405, 402, 400, 397, 395, 392, 390, 388, 386, 383, 381,
    379, 377, 374, 372, 370, 368, 366, 364, 362, 360, 358, 356, 354, 352, 350,
    349, 347, 345, 343, 341, 340, 338, 336, 334, 333, 331, 329, 328, 326, 324,
    323, 321, 320, 318, 317, 315, 314, 312, 311, 309, 308, 306, 305, 303, 302,
    301, 299, 298, 297, 295, 294, 293, 291, 290, 289, 287, 286, 285, 284, 282,
    281, 280, 279, 278, 277, 275, 274, 273, 272, 271, 270, 269, 267, 266, 265,
    264, 263, 262, 261, 260, 259, 258, 257, 256};

// resolve_divisor( d ) (Section 7.13.3.22), for d != 0
void ResolveDivisor(int32_t d, uint32_t& div_shift, int32_t& div_factor) {
  uint32_t abs_d = static_cast<uint32_t>(std::abs(d));
  uint32_t n = FloorLog2(abs_d);
  uint32_t e = abs_d - (1u << n);
  uint32_t f;
  if (n > kDivLutBits) {
    // Round2( e, n - DIV_LUT_BITS )
    uint32_t shift = n - kDivLutBits;
    f = (e + (1u << (shift - 1))) >> shift;
  } else {
    f = e << (kDivLutBits - n);
  }
  div_shift = n + kDivLutPrecBits;
  div_factor = (d < 0) ? -kDivLut[f] : kDivLut[f];
}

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

// scale_warp_model( baseParams, baseDistance, dist ) (Section 5.18.9.1)
std::array<int32_t, kNumGmParams> ScaleWarpModel(
    const std::array<int32_t, kNumGmParams>& base_params, int32_t base_distance,
    int32_t dist) {
  std::array<int32_t, kNumGmParams> params;
  if (base_distance == 0) {
    for (uint32_t i = 0; i < kNumGmParams; i++) {
      params[i] = kDefaultWarpParams[i];
    }
    return params;
  }
  if (base_distance < 0) {
    base_distance = -base_distance;
    dist = -dist;
  }
  for (uint32_t i = 0; i < kNumGmParams; i++) {
    int32_t center = kDefaultWarpParams[i];
    int32_t limit = static_cast<int32_t>((1U << 22U) - 1U);
    int32_t input = Clip3(-limit, limit, base_params[i] - center);
    uint32_t div_shift;
    int32_t div_factor;
    ResolveDivisor(base_distance, div_shift, div_factor);
    int64_t scaled =
        Round2Signed(static_cast<int64_t>(input) * div_factor, div_shift);
    int32_t output = Round2Signed(scaled * dist, kParamShift[i]);
    output = Clip3(-kParamMax[i], kParamMax[i], output) *
             static_cast<int32_t>(1U << kParamShift[i]);
    params[i] = center + output;
  }
  return params;
}
}  // namespace

GmParamsArray GetDefaultGmParams() noexcept {
  GmParamsArray gm_params;
  for (auto& params : gm_params) {
    for (uint32_t i = 0; i < kNumGmParams; i++) {
      params[i] = kDefaultWarpParams[i];
    }
  }
  return gm_params;
}

// Parse the global motion params from the supplied buffer.
std::unique_ptr<Av2GlobalMotionParamsParser::GlobalMotionParamsState>
Av2GlobalMotionParamsParser::ParseGlobalMotionParams(
    const uint8_t* data, size_t length,
    const GlobalMotionParamsInput& input) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseGlobalMotionParams(&bit_buffer, input);
}

std::unique_ptr<Av2GlobalMotionParamsParser::GlobalMotionParamsState>
Av2GlobalMotionParamsParser::ParseGlobalMotionParams(
    BitBuffer* bit_buffer, const GlobalMotionParamsInput& input) noexcept {
  // AV2 global_motion_params() parser.
  // Section 5.18.9.1 ("Global motion params syntax") of the AV2 spec.
  auto gm = std::make_unique<GlobalMotionParamsState>();
  gm->num_total_refs = input.NumTotalRefs;
  if (input.NumTotalRefs > kRefsPerFrame ||
      input.OrderHints.size() < input.NumTotalRefs ||
      input.refs.size() < input.NumTotalRefs) {
    return nullptr;
  }
  if (input.FrameIsIntra || !input.enable_global_motion) {
    return gm;
  }
  gm->use_global_motion_coded = true;
  // use_global_motion  f(1)
  if (!ReadF(bit_buffer, 1, gm->use_global_motion)) {
    return nullptr;
  }
  if (!gm->use_global_motion) {
    return gm;
  }
  std::array<int32_t, kNumGmParams> base_params;
  for (uint32_t i = 0; i < kNumGmParams; i++) {
    base_params[i] = kDefaultWarpParams[i];
  }
  int32_t base_distance = 1;
  if (input.FrameType == SWITCH_FRAME) {
    gm->our_ref = input.NumTotalRefs;
  } else {
    gm->our_ref_coded = true;
    // our_ref  ns(NumTotalRefs + 1)
    if (!ReadNs(bit_buffer, input.NumTotalRefs + 1, gm->our_ref)) {
      return nullptr;
    }
  }
  if (gm->our_ref != input.NumTotalRefs) {
    const GmRefState* ref_state = input.refs[gm->our_ref];
    // Section 6.17.9: "OrderHints[ our_ref ] is not equal to RESTRICTED_OH"
    if (ref_state == nullptr ||
        input.OrderHints[gm->our_ref] == kRestrictedOh) {
      return nullptr;
    }
    if (ref_state->NumTotalRefs > 0) {
      gm->their_ref_coded = true;
      // their_ref  ns(RefNumTotalRefs[ refIdx ])
      if (!ReadNs(bit_buffer, ref_state->NumTotalRefs, gm->their_ref)) {
        return nullptr;
      }
      if (gm->their_ref >= kRefsPerFrame) {
        return nullptr;
      }
      base_params = ref_state->SavedGmParams[gm->their_ref];
      // Section 6.17.9: "SavedOrderHints[ refIdx ][ their_ref ] is not
      // equal to RESTRICTED_OH"
      if (ref_state->SavedOrderHints[gm->their_ref] == kRestrictedOh) {
        return nullptr;
      }
      base_distance =
          GetRelativeDist(input.OrderHints[gm->our_ref],
                          ref_state->SavedOrderHints[gm->their_ref]);
    }
  }
  for (uint32_t ref = 0; ref < input.NumTotalRefs; ref++) {
    int32_t dist = GetRelativeDist(input.OrderHint, input.OrderHints[ref]);
    if (dist == 0 || input.OrderHints[ref] == kRestrictedOh) {
      for (uint32_t i = 0; i < kNumGmParams; i++) {
        gm->gm_params[ref][i] = kDefaultWarpParams[i];
      }
      gm->GmType[ref] = IDENTITY;
      continue;
    }
    std::array<int32_t, kNumGmParams> prev_gm_params =
        ScaleWarpModel(base_params, base_distance, dist);
    gm->is_global_coded[ref] = 1;
    // is_global  f(1)
    if (!ReadF(bit_buffer, 1, gm->is_global[ref])) {
      return nullptr;
    }
    uint32_t type = IDENTITY;
    if (gm->is_global[ref]) {
      // is_rot_zoom  f(1)
      if (!ReadF(bit_buffer, 1, gm->is_rot_zoom[ref])) {
        return nullptr;
      }
      type = gm->is_rot_zoom[ref] ? ROTZOOM : AFFINE;
    }
    gm->GmType[ref] = type;
    if (type >= ROTZOOM) {
      // read_global_param( ref, idx ) (Section 5.18.9.2)
      auto read_global_param = [&](uint32_t idx) {
        uint32_t prec_bits = kGmAlphaPrecBits;
        int32_t mx = kGmAlphaMax;
        if (idx < 2) {
          prec_bits = kGmTransPrecBits;
          mx = kGmTransMax;
        }
        uint32_t prec_diff = kWarpedModelPrecBits - prec_bits;
        int32_t round = ((idx % 3) == 2) ? kWarpedModelOne : 0;
        int32_t sub =
            ((idx % 3) == 2) ? static_cast<int32_t>(1U << prec_bits) : 0;
        // PrevGmParams can be negative, and the spec's >> is an arithmetic
        // right shift, which is what >> does on a signed value here
        // NOLINTNEXTLINE(bugprone-signed-bitwise)
        int32_t r = (prev_gm_params[idx] >> prec_diff) - sub;
        int32_t value;
        if (!DecodeSignedSubexpWithRef(bit_buffer, -mx, mx + 1, r, 3, value)) {
          return false;
        }
        gm->gm_params[ref][idx] =
            value * static_cast<int32_t>(1U << prec_diff) + round;
        return true;
      };
      if (!read_global_param(2) || !read_global_param(3)) {
        return nullptr;
      }
      if (type == AFFINE) {
        if (!read_global_param(4) || !read_global_param(5)) {
          return nullptr;
        }
      } else {
        gm->gm_params[ref][4] = -gm->gm_params[ref][3];
        gm->gm_params[ref][5] = gm->gm_params[ref][2];
      }
      if (!read_global_param(0) || !read_global_param(1)) {
        return nullptr;
      }
    }
  }

  return gm;
}

#ifdef FDUMP_DEFINE
void Av2GlobalMotionParamsParser::GlobalMotionParamsState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "global_motion_params {");
  indent_level = indent_level_incr(indent_level);

  if (use_global_motion_coded) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "use_global_motion: %" PRIu32, use_global_motion);
  }
  if (our_ref_coded) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "our_ref: %" PRIu32, our_ref);
  }
  if (their_ref_coded) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "their_ref: %" PRIu32, their_ref);
  }
  for (uint32_t ref = 0; ref < num_total_refs; ref++) {
    if (!is_global_coded[ref]) {
      continue;
    }
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "is_global[%" PRIu32 "]: %" PRIu32, ref, is_global[ref]);
    if (is_global[ref]) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "is_rot_zoom[%" PRIu32 "]: %" PRIu32, ref,
              is_rot_zoom[ref]);
      char name[32];
      snprintf(name, sizeof(name), "gm_params[%" PRIu32 "]", ref);
      fdump_int32_array(outfp, indent_level, name, gm_params[ref].data(),
                        kNumGmParams);
    }
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
