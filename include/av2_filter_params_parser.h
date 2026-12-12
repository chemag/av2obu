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

// A class for parsing out the in-loop filter params of the frame header:
// the deblocking filter params (`deblocking_filter_params()`, Section
// 5.18.5.2 of the AV2 spec), the GDF params (`gdf_params()`, Section
// 5.18.7.9), and the CDEF params (`cdef_params()`, Section 5.18.7.10).
class Av2FilterParamsParser {
 public:
  // The sequence, multi frame header, and frame state that the filter
  // params depend on.
  struct FilterParamsInput {
    uint32_t CodedLossless = 0;
    uint32_t FrameType = KEY_FRAME;
    uint32_t NumPlanes = 3;
    uint32_t single_picture_header_flag = 0;
    // sequence_inter_config() and sequence_filter_config() (Sections 5.4.6
    // and 5.4.10)
    uint32_t enable_df_sub_pu = 0;
    uint32_t df_par_bits_minus_2 = 0;
    uint32_t enable_gdf = 0;
    uint32_t gdf_unit_matches_sb_size = 0;
    uint32_t disable_loopfilters_across_tiles = 0;
    uint32_t enable_cdef = 0;
    uint32_t CdefOnSkipTxfm = CDEF_ON_SKIP_TXFM_ADAPTIVE;
    // the multi frame header cur_mfh_id: mfh_deblocking_filter_update, and
    // mfh_apply_deblocking_filter[]
    uint32_t mfh_deblocking_filter_update = 0;
    std::array<uint32_t, 4> mfh_apply_deblocking_filter = {};
    // the frame size and tile info
    uint32_t SbSize = BLOCK_64X64;
    uint32_t MiCols = 0;
    uint32_t MiRows = 0;
    uint32_t TileCols = 1;
    uint32_t TileRows = 1;
    std::vector<uint32_t> MiColStarts;
    std::vector<uint32_t> MiRowStarts;
  };

  // The parsed state of deblocking_filter_params().
  struct DeblockingFilterParamsState {
#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // whether the syntax was read (CodedLossless is 0)
    bool read = false;
    uint32_t allow_df_sub_pu_coded = 0;
    uint32_t allow_df_sub_pu = 0;
    // apply_deblocking_filter[] is coded if mfh_deblocking_filter_update is
    // 0 (num_apply_coded of them)
    uint32_t num_apply_coded = 0;
    std::array<uint32_t, 4> apply_deblocking_filter = {};
    std::array<uint32_t, 4> df_delta_q_present = {};
    std::array<uint32_t, 4> df_delta_q = {};
    // derived
    std::array<int32_t, 4> DfDeltaQ = {};
  };

  // The parsed state of gdf_params().
  struct GdfParamsState {
#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    bool gdf_frame_enable_coded = false;
    uint32_t gdf_frame_enable = 0;
    bool gdf_per_block_coded = false;
    uint32_t gdf_per_block = 0;
    uint32_t gdf_pic_qc_idx = 0;
    uint32_t gdf_pic_scale_idx = 0;
    // derived
    uint32_t GdfBlkSize = 0;
    uint32_t GdfPixScale = 0;
  };

  // The parsed state of cdef_params().
  struct CdefParamsState {
#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    bool cdef_frame_enable_coded = false;
    uint32_t cdef_frame_enable = 0;
    uint32_t cdef_damping_minus_3 = 0;
    uint32_t cdef_strengths_minus_1 = 0;
    bool cdef_on_skip_txfm_frame_enable_coded = false;
    uint32_t cdef_on_skip_txfm_frame_enable = 0;
    uint32_t num_planes = 0;
    std::vector<uint32_t> cdef_y_pri_zero;
    std::vector<uint32_t> cdef_y_pri_strength;
    std::vector<uint32_t> cdef_y_sec_strength;
    std::vector<uint32_t> cdef_uv_pri_zero;
    std::vector<uint32_t> cdef_uv_pri_strength;
    std::vector<uint32_t> cdef_uv_sec_strength;
    // derived
    uint32_t CdefDamping = 0;
    uint32_t CdefStrengths = 0;
  };

  // Parse the filter params from the supplied buffer.
  static std::unique_ptr<DeblockingFilterParamsState>
  ParseDeblockingFilterParams(BitBuffer* bit_buffer,
                              const FilterParamsInput& input) noexcept;
  static std::unique_ptr<GdfParamsState> ParseGdfParams(
      BitBuffer* bit_buffer, const FilterParamsInput& input) noexcept;
  static std::unique_ptr<CdefParamsState> ParseCdefParams(
      BitBuffer* bit_buffer, const FilterParamsInput& input) noexcept;
};

}  // namespace av2obu
