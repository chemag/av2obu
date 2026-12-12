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

// FrameLrWienerNs[ plane ][ class ][ coefficient ]
using WienerNsArray = std::array<
    std::array<std::array<int32_t, kWienerNsChromaCoeffs>, kWienerNsClasses>,
    kMaxNumPlanes>;

// A class for parsing out the loop restoration params (`lr_params()`, as
// defined in Section 5.18.7.11 of the AV2 spec), including the frame level
// non-separable Wiener filters (`read_wienerns_filter( plane, 0, 0, 1 )`,
// Section 5.20.10.6).
class Av2LrParamsParser {
 public:
  // The loop restoration state that a frame saves in a reference slot
  // (Section 7.23): RefFrameFiltersOn, RefNumFilterClasses, and
  // RefFrameLrWienerNs.
  struct LrRefState {
    std::array<uint32_t, kMaxNumPlanes> frame_filters_on = {};
    uint32_t NumFilterClasses = 1;
    WienerNsArray FrameLrWienerNs = {};
  };

  // The sequence and frame state that lr_params() depends on.
  struct LrParamsInput {
    uint32_t CodedLossless = 0;
    uint32_t enable_restoration = 0;
    // lr_tools_disable[ plane > 0 ][ RESTORE_* ]
    std::array<std::array<uint32_t, RESTORE_SWITCHABLE_TYPES>, 2>
        lr_tools_disable = {};
    uint32_t NumPlanes = 3;
    uint32_t SubsamplingX = 1;
    uint32_t SubsamplingY = 1;
    uint32_t SbSize = BLOCK_64X64;
    uint32_t FrameIsIntra = 1;
    uint32_t FrameType = KEY_FRAME;
    // the references: NumTotalRefs, the loop restoration state of the slot
    // of each (ref_frame_idx[ i ]), or nullptr for an empty slot, and
    // whether its OrderHints[ i ] is RESTRICTED_OH
    uint32_t NumTotalRefs = 0;
    std::vector<const LrRefState*> refs;
    std::vector<uint32_t> ref_restricted;
  };

  // The frame level Wiener filters of a plane (read_wienerns_filter( plane,
  // 0, 0, 1 )), as coded.
  struct WienerNsFilterState {
    uint32_t num_classes = 0;
    // per class: whether use_alt_group (and group_bit) were coded, and the
    // group and filter match chosen
    std::vector<uint32_t> use_alt_group_coded;
    std::vector<uint32_t> use_alt_group;
    std::vector<uint32_t> group_bit_coded;
    std::vector<uint32_t> group_bit;
    std::vector<uint32_t> match_indices;
    std::vector<uint32_t> merged_param;
    // per class (not merged): the number of wiener_ns_length bits equal to
    // 1 (subset), wiener_ns_uv_sym, and the coefficients read
    std::vector<uint32_t> subset;
    std::vector<uint32_t> wiener_ns_uv_sym;
    std::vector<std::vector<int32_t>> coefficients;
  };

  // The parsed state of the loop restoration params.
  struct LrParamsState {
    LrParamsState() = default;
    ~LrParamsState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    LrParamsState(const LrParamsState&) = delete;
    LrParamsState(LrParamsState&&) = delete;
    LrParamsState& operator=(const LrParamsState&) = delete;
    LrParamsState& operator=(LrParamsState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    bool read = false;
    uint32_t num_planes = 0;
    std::array<uint32_t, kMaxNumPlanes> tool_index = {};
    std::array<uint32_t, kMaxNumPlanes> frame_filters_on_coded = {};
    std::array<uint32_t, kMaxNumPlanes> frame_filters_on = {};
    std::array<uint32_t, kMaxNumPlanes> temporal_pred_flag_coded = {};
    std::array<uint32_t, kMaxNumPlanes> temporal_pred_flag = {};
    std::array<uint32_t, kMaxNumPlanes> rst_ref_pic_idx_coded = {};
    std::array<uint32_t, kMaxNumPlanes> rst_ref_pic_idx = {};
    uint32_t num_filter_classes_idx_coded = 0;
    uint32_t num_filter_classes_idx = 0;
    uint32_t lr_luma_use_half_size_coded = 0;
    uint32_t lr_luma_use_half_size = 0;
    uint32_t lr_luma_use_max_size_coded = 0;
    uint32_t lr_luma_use_max_size = 0;
    uint32_t lr_luma_use_quarter_size_coded = 0;
    uint32_t lr_luma_use_quarter_size = 0;
    uint32_t lr_chroma_use_half_size_coded = 0;
    uint32_t lr_chroma_use_half_size = 0;
    uint32_t lr_chroma_use_max_size_coded = 0;
    uint32_t lr_chroma_use_max_size = 0;
    uint32_t lr_chroma_use_quarter_size_coded = 0;
    uint32_t lr_chroma_use_quarter_size = 0;
    // the frame level filters of each plane (if read)
    std::array<std::unique_ptr<WienerNsFilterState>, kMaxNumPlanes>
        wienerns_filter;

    // derived
    std::array<uint32_t, kMaxNumPlanes> FrameRestorationType = {};
    uint32_t UsesLr = 0;
    uint32_t NumFilterClasses = 1;
    std::array<uint32_t, kMaxNumPlanes> LoopRestorationSize = {};
    WienerNsArray FrameLrWienerNs = {};
  };

  // Parse the loop restoration params from the supplied buffer.
  static std::unique_ptr<LrParamsState> ParseLrParams(
      const uint8_t* data, size_t length, const LrParamsInput& input) noexcept;
  static std::unique_ptr<LrParamsState> ParseLrParams(
      BitBuffer* bit_buffer, const LrParamsInput& input) noexcept;
};

}  // namespace av2obu
