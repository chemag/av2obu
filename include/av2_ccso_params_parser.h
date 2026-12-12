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

// A class for parsing out the CCSO params (`ccso_params()`, as defined in
// Section 5.18.7.12 of the AV2 spec).
class Av2CcsoParamsParser {
 public:
  // The CCSO parameters of a plane that a frame saves in a reference slot
  // (save_ccso_params( i, plane ), Section 7.23), and that a later frame can
  // reload (load_ccso_params( i, plane )). CcsoBlks (block level data) is
  // not kept.
  struct CcsoPlaneParams {
    uint32_t CcsoLumaSizeLog2 = 0;
    uint32_t ccso_planes = 0;
    uint32_t ccso_scale_idx = 0;
    uint32_t ccso_bo_only = 0;
    uint32_t ccso_quant_idx = 0;
    uint32_t ccso_ext_filter = 0;
    uint32_t ccso_max_band_log2 = 0;
    uint32_t ccso_edge_clf = 0;
    // CcsoFilterOffset[ band ][ d0 ][ d1 ]
    std::array<
        std::array<std::array<int32_t, kCcsoInputInterval>, kCcsoInputInterval>,
        kCcsoBandNum>
        CcsoFilterOffset = {};
  };

  // The frame state that ccso_params() depends on.
  struct CcsoParamsInput {
    uint32_t CodedLossless = 0;
    uint32_t enable_ccso = 0;
    uint32_t ccso_unit_matches_sb_size = 0;
    uint32_t single_picture_header_flag = 0;
    uint32_t NumPlanes = 3;
    uint32_t FrameIsIntra = 1;
    uint32_t FrameType = KEY_FRAME;
    uint32_t SbSize = BLOCK_64X64;
    uint32_t TileCols = 1;
    uint32_t TileRows = 1;
    std::vector<uint32_t> MiColStarts;
    std::vector<uint32_t> MiRowStarts;
    // the references: NumTotalRefs, and the CCSO params saved in the slot
    // of each (ref_frame_idx[ i ]), or nullptr for an empty slot
    uint32_t NumTotalRefs = 0;
    std::vector<const std::array<CcsoPlaneParams, kMaxNumPlanes>*>
        ref_ccso_params;
  };

  // The parsed state of the CCSO params.
  struct CcsoParamsState {
    CcsoParamsState() = default;
    ~CcsoParamsState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    CcsoParamsState(const CcsoParamsState&) = delete;
    CcsoParamsState(CcsoParamsState&&) = delete;
    CcsoParamsState& operator=(const CcsoParamsState&) = delete;
    CcsoParamsState& operator=(CcsoParamsState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    bool read = false;
    uint32_t num_planes = 0;
    bool ccso_frame_flag_coded = false;
    uint32_t ccso_frame_flag = 0;
    // whether ccso_planes[ plane ] (reuse_ccso[ plane ] and
    // sb_reuse_ccso[ plane ], ccso_ref_idx[ plane ], and the filter params)
    // were coded
    std::array<uint32_t, kMaxNumPlanes> ccso_planes_coded = {};
    std::array<uint32_t, kMaxNumPlanes> ccso_planes = {};
    std::array<uint32_t, kMaxNumPlanes> reuse_coded = {};
    std::array<uint32_t, kMaxNumPlanes> reuse_ccso = {};
    std::array<uint32_t, kMaxNumPlanes> sb_reuse_ccso = {};
    std::array<uint32_t, kMaxNumPlanes> ccso_ref_idx_coded = {};
    std::array<uint32_t, kMaxNumPlanes> ccso_ref_idx = {};
    std::array<uint32_t, kMaxNumPlanes> filter_coded = {};
    std::array<uint32_t, kMaxNumPlanes> ccso_edge_clf_coded = {};
    // ccso_offset_idx[ plane ][ d0 ][ d1 ][ band ], in the order read
    std::array<std::vector<uint32_t>, kMaxNumPlanes> ccso_offset_idx;

    // derived: the (loaded or coded) params of each plane
    uint32_t CcsoLumaSizeLog2 = 0;
    std::array<CcsoPlaneParams, kMaxNumPlanes> params;
  };

  // Parse the CCSO params from the supplied buffer.
  static std::unique_ptr<CcsoParamsState> ParseCcsoParams(
      const uint8_t* data, size_t length,
      const CcsoParamsInput& input) noexcept;
  static std::unique_ptr<CcsoParamsState> ParseCcsoParams(
      BitBuffer* bit_buffer, const CcsoParamsInput& input) noexcept;
};

}  // namespace av2obu
