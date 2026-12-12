/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>
#include <vector>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out the tile parameters (`tile_params()`, as defined
// in Section 5.18.7.3 of the AV2 spec), used by the sequence tile config
// (Section 5.4.2), and the frame tile info (`tile_info()`, Section
// 5.18.7.2).
class Av2TileInfoParser {
 public:
  // The parsed state of a tile_params() call. It is copyable: the sequence
  // header values are reused by the frame headers.
  struct TileParamsState {
#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t uniform_tile_spacing_flag = 0;
    // the number of increment_tile_cols_log2 (increment_tile_rows_log2)
    // flags read equal to 1 (all but maybe the last one read)
    uint32_t increment_tile_cols_log2_count = 0;
    uint32_t increment_tile_rows_log2_count = 0;
    std::vector<uint32_t> width_in_sbs_minus_1;
    std::vector<uint32_t> height_in_sbs_minus_1;

    // derived (the values returned by tile_params())
    std::vector<uint32_t> SbColStarts;
    std::vector<uint32_t> SbRowStarts;
    uint32_t SbCols = 0;
    uint32_t SbRows = 0;
    uint32_t TileCols = 0;
    uint32_t TileRows = 0;
    uint32_t TileColsLog2 = 0;
    uint32_t TileRowsLog2 = 0;
    // sbShift: the log2 of the unit (in 4x4 blocks) of the sb starts
    uint32_t SbShift = 0;
  };

  // The inputs of a tile_params() call, plus the level information it
  // depends on.
  struct TileParamsInput {
    uint32_t frame_width = 0;
    uint32_t frame_height = 0;
    // uniformSbSize and sbSize (BLOCK_64X64, BLOCK_128X128, or
    // BLOCK_256X256)
    uint32_t uniform_sb_size = BLOCK_64X64;
    uint32_t sb_size = BLOCK_64X64;
    uint32_t is_bridge = 0;
    uint32_t seq_level_idx = 0;
    uint32_t seq_tier = 0;
  };

  // The parsed state of a tile_info().
  struct TileInfoState {
    TileInfoState() = default;
    ~TileInfoState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    TileInfoState(const TileInfoState&) = delete;
    TileInfoState(TileInfoState&&) = delete;
    TileInfoState& operator=(const TileInfoState&) = delete;
    TileInfoState& operator=(TileInfoState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t reuse_tile_info = 0;
    // tile_params() (if reuse_tile_info is 0)
    std::unique_ptr<TileParamsState> tile_params;
    uint32_t context_update_tile_id = 0;
    uint32_t tile_size_bytes_minus_1 = 0;

    // derived
    uint32_t TileCols = 0;
    uint32_t TileRows = 0;
    uint32_t TileColsLog2 = 0;
    uint32_t TileRowsLog2 = 0;
    uint32_t TileSizeBytes = 0;
    // MiColStarts[ 0..TileCols ] and MiRowStarts[ 0..TileRows ]
    std::vector<uint32_t> MiColStarts;
    std::vector<uint32_t> MiRowStarts;
  };

  // The frame state that tile_info() depends on.
  struct TileInfoInput {
    uint32_t frame_width = 0;
    uint32_t frame_height = 0;
    uint32_t mi_cols = 0;
    uint32_t mi_rows = 0;
    // SbSize of the frame, and get_seq_sb_size()
    uint32_t sb_size = BLOCK_64X64;
    uint32_t seq_sb_size = BLOCK_64X64;
    uint32_t is_bridge = 0;
    uint32_t tip_frame_mode = TIP_FRAME_DISABLED;
    uint32_t enable_avg_cdf = 0;
    uint32_t avg_cdf_type = 0;
    uint32_t seq_level_idx = 0;
    uint32_t seq_tier = 0;
    // sequence tile config (Section 5.4.2): seq_tile_info_present_flag,
    // allow_tile_info_change, and the sequence tile params (nullptr if
    // seq_tile_info_present_flag is 0)
    uint32_t seq_tile_info_present_flag = 0;
    uint32_t allow_tile_info_change = 0;
    const TileParamsState* seq_tile_params = nullptr;
  };

  // Parse a tile_params() from the supplied buffer.
  static std::unique_ptr<TileParamsState> ParseTileParams(
      BitBuffer* bit_buffer, const TileParamsInput& input) noexcept;

  // Parse a tile_info() from the supplied buffer.
  static std::unique_ptr<TileInfoState> ParseTileInfo(
      BitBuffer* bit_buffer, const TileInfoInput& input) noexcept;
  static std::unique_ptr<TileInfoState> ParseTileInfo(
      const uint8_t* data, size_t length, const TileInfoInput& input) noexcept;

  // Section 5.18.7.5 ("Uniform spacing function"): uniform_spacing(
  // tileLog2, mis, sbSize ), returns the sb starts (and their number).
  static std::vector<uint32_t> UniformSpacing(uint32_t tile_log2, uint32_t mis,
                                              uint32_t sb_size) noexcept;
  // Section 5.18.7.2: uniform_eligible( tileLog2, sbNum ).
  static bool UniformEligible(uint32_t tile_log2, uint32_t sb_num) noexcept;
};

}  // namespace av2obu
