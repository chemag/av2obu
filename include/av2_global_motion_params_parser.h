/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <array>
#include <memory>
#include <vector>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

// gm_params[ ref ][ i ] (and SavedGmParams[ slot ][ ref ][ i ]).
using GmParamsArray =
    std::array<std::array<int32_t, kNumGmParams>, kRefsPerFrame>;
// Default_Warp_Params (Section 7.12.3), for every ref.
GmParamsArray GetDefaultGmParams() noexcept;

// A class for parsing out the global motion params
// (`global_motion_params()`, as defined in Section 5.18.9.1 of the AV2
// spec).
class Av2GlobalMotionParamsParser {
 public:
  // The global motion state of a reference slot (Section 7.23):
  // RefNumTotalRefs, SavedGmParams, and SavedOrderHints.
  struct GmRefState {
    uint32_t NumTotalRefs = 0;
    GmParamsArray SavedGmParams = GetDefaultGmParams();
    std::array<int32_t, kRefsPerFrame> SavedOrderHints = {};
  };

  // The sequence and frame state that global_motion_params() depends on.
  struct GlobalMotionParamsInput {
    uint32_t FrameIsIntra = 1;
    uint32_t enable_global_motion = 0;
    uint32_t FrameType = KEY_FRAME;
    uint32_t NumTotalRefs = 0;
    int32_t OrderHint = 0;
    // OrderHints[ ref ] for ref = 0..NumTotalRefs-1 (RESTRICTED_OH is -1)
    std::vector<int32_t> OrderHints;
    // the global motion state of the slot of each reference
    // (ref_frame_idx[ ref ]), or nullptr for an empty slot
    std::vector<const GmRefState*> refs;
  };

  // The parsed state of the global motion params.
  struct GlobalMotionParamsState {
    GlobalMotionParamsState() = default;
    ~GlobalMotionParamsState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    GlobalMotionParamsState(const GlobalMotionParamsState&) = delete;
    GlobalMotionParamsState(GlobalMotionParamsState&&) = delete;
    GlobalMotionParamsState& operator=(const GlobalMotionParamsState&) = delete;
    GlobalMotionParamsState& operator=(GlobalMotionParamsState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    bool use_global_motion_coded = false;
    uint32_t use_global_motion = 0;
    bool our_ref_coded = false;
    uint32_t our_ref = 0;
    bool their_ref_coded = false;
    uint32_t their_ref = 0;
    uint32_t num_total_refs = 0;
    // per ref: whether is_global was coded, is_global, and is_rot_zoom
    std::array<uint32_t, kRefsPerFrame> is_global_coded = {};
    std::array<uint32_t, kRefsPerFrame> is_global = {};
    std::array<uint32_t, kRefsPerFrame> is_rot_zoom = {};

    // derived
    std::array<uint32_t, kRefsPerFrame> GmType = {};
    GmParamsArray gm_params = GetDefaultGmParams();
  };

  // Parse the global motion params from the supplied buffer.
  static std::unique_ptr<GlobalMotionParamsState> ParseGlobalMotionParams(
      const uint8_t* data, size_t length,
      const GlobalMotionParamsInput& input) noexcept;
  static std::unique_ptr<GlobalMotionParamsState> ParseGlobalMotionParams(
      BitBuffer* bit_buffer, const GlobalMotionParamsInput& input) noexcept;
};

}  // namespace av2obu
