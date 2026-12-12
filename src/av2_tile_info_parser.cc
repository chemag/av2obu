/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_tile_info_parser.h"

#include <stdio.h>

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <memory>
#include <vector>

#include "av2_common.h"

namespace av2obu {

namespace {
// Annex A ("Profiles, levels, and tiers"): Tile_Width_Scaling_Factor and
// Tile_Area_Scaling_Factor[ seq_tier ][ seq_level_idx ] (0 is "reserved").
const uint32_t kTileWidthScalingFactor[2][31] = {
    {4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
     4, 4, 8, 8, 8, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {4, 4, 4,  4,  4,  4,  4, 4, 4, 4, 4, 4, 4, 4, 8, 8,
     8, 8, 16, 16, 16, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
const uint32_t kTileAreaScalingFactor[2][31] = {
    {4, 4, 4,  4,  4,  4,  4, 4, 4, 4, 4, 4, 4, 4, 8, 8,
     8, 8, 16, 16, 16, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {4,  4,  4,  4,  4,  4,  4, 4, 4, 4, 4, 4, 4, 4, 16, 16,
     16, 16, 32, 32, 32, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
}  // namespace

// Section 5.18.7.5 ("Uniform spacing function").
std::vector<uint32_t> Av2TileInfoParser::UniformSpacing(
    uint32_t tile_log2, uint32_t mis, uint32_t sb_size) noexcept {
  std::vector<uint32_t> sb_starts;
  uint32_t sb4x4 = SbSizeNum4x4(sb_size);
  uint32_t sb_shift = SbSizeMiLog2(sb_size);
  uint32_t sbs = (mis + sb4x4 - 1) >> sb_shift;
  uint32_t full_sbs = mis >> sb_shift;
  uint32_t tile_sb = full_sbs >> tile_log2;
  uint32_t extra_sbs;
  if (tile_sb == 0) {
    extra_sbs = sbs;
  } else {
    extra_sbs = full_sbs - (tile_sb << tile_log2);
  }
  uint32_t start_sb = 0;
  for (uint32_t i = 0; i < (1u << tile_log2) && start_sb < sbs; i++) {
    sb_starts.push_back(start_sb);
    start_sb += tile_sb;
    if (i < extra_sbs) {
      start_sb += 1;
    }
  }
  return sb_starts;
}

// Section 5.18.7.2: uniform_eligible( tileLog2, sbNum ).
bool Av2TileInfoParser::UniformEligible(uint32_t tile_log2,
                                        uint32_t sb_num) noexcept {
  // tileNum = 1 << tileLog2
  const uint64_t tile_num = uint64_t{1} << tile_log2;
  // tileWidth = (sbNum + tileNum - 1) >> tileLog2
  const int64_t tile_width =
      static_cast<int64_t>((sb_num + tile_num - 1) >> tile_log2);
  // lastTileWidth = sbNum - (tileNum - 1) * tileWidth
  const int64_t last_tile_width =
      sb_num - static_cast<int64_t>(tile_num - 1) * tile_width;
  return tile_width >= 1 && last_tile_width >= 1;
}

std::unique_ptr<Av2TileInfoParser::TileParamsState>
Av2TileInfoParser::ParseTileParams(BitBuffer* bit_buffer,
                                   const TileParamsInput& input) noexcept {
  // AV2 tile_params() parser.
  // Section 5.18.7.3 ("Tile params syntax") of the AV2 spec.
  auto tile_params = std::make_unique<TileParamsState>();

  uint32_t mi_cols = 2 * ((input.frame_width + 7) >> 3U);
  uint32_t mi_rows = 2 * ((input.frame_height + 7) >> 3U);
  uint32_t sb4x4 = SbSizeNum4x4(input.sb_size);
  uint32_t sb_shift = SbSizeMiLog2(input.sb_size);
  uint32_t sb_cols = (mi_cols + sb4x4 - 1) >> sb_shift;
  uint32_t sb_rows = (mi_rows + sb4x4 - 1) >> sb_shift;
  uint64_t max_tile_width_sb;
  uint64_t max_tile_area_sb;
  if (input.seq_level_idx != 31) {
    if (input.seq_level_idx > 30 || input.seq_tier > 1 ||
        kTileWidthScalingFactor[input.seq_tier][input.seq_level_idx] == 0) {
#ifdef FPRINT_ERRORS
      fprintf(stderr,
              "invalid tile_params(): reserved seq_level_idx %" PRIu32 "\n",
              input.seq_level_idx);
#endif  // FPRINT_ERRORS
      return nullptr;
    }
    max_tile_width_sb =
        (static_cast<uint64_t>(
             kTileWidthScalingFactor[input.seq_tier][input.seq_level_idx]) *
         kMaxTileWidth) >>
        (sb_shift + 4);
    max_tile_area_sb =
        (static_cast<uint64_t>(
             kTileAreaScalingFactor[input.seq_tier][input.seq_level_idx]) *
         kMaxTileArea) >>
        (2 * (sb_shift + 2) + 2);
  } else {
    max_tile_width_sb = sb_cols;
    max_tile_area_sb = static_cast<uint64_t>(sb_cols) * sb_rows;
  }
  if (sb_cols == 0 || sb_rows == 0 || max_tile_width_sb == 0 ||
      max_tile_width_sb > UINT32_MAX || max_tile_area_sb > UINT32_MAX) {
    return nullptr;
  }
  uint32_t min_log2_tile_cols =
      TileLog2(static_cast<uint32_t>(max_tile_width_sb), sb_cols);
  uint32_t max_log2_tile_cols = TileLog2(1, std::min(sb_cols, kMaxTileCols));
  uint32_t max_log2_tile_rows = TileLog2(1, std::min(sb_rows, kMaxTileRows));
  uint32_t min_log2_tiles = std::max(
      min_log2_tile_cols,
      TileLog2(static_cast<uint32_t>(max_tile_area_sb), sb_rows * sb_cols));

  if (input.is_bridge) {
    tile_params->uniform_tile_spacing_flag = 1;
  } else {
    // uniform_tile_spacing_flag  f(1)
    if (!ReadF(bit_buffer, 1, tile_params->uniform_tile_spacing_flag)) {
      return nullptr;
    }
  }

  if (tile_params->uniform_tile_spacing_flag) {
    sb_shift = SbSizeMiLog2(input.uniform_sb_size);
    uint32_t tile_cols_log2 = min_log2_tile_cols;
    if (!input.is_bridge) {
      while (tile_cols_log2 < max_log2_tile_cols) {
        // increment_tile_cols_log2  f(1)
        uint32_t increment_tile_cols_log2;
        if (!ReadF(bit_buffer, 1, increment_tile_cols_log2)) {
          return nullptr;
        }
        if (increment_tile_cols_log2 == 1) {
          tile_params->increment_tile_cols_log2_count++;
          tile_cols_log2 += 1;
        } else {
          break;
        }
      }
    }
    if (tile_cols_log2 > 6) {
      return nullptr;
    }
    tile_params->SbColStarts =
        UniformSpacing(tile_cols_log2, mi_cols, input.uniform_sb_size);
    tile_params->TileCols =
        static_cast<uint32_t>(tile_params->SbColStarts.size());
    tile_cols_log2 = TileLog2(1, tile_params->TileCols);
    uint32_t min_log2_tile_rows = (min_log2_tiles > tile_cols_log2)
                                      ? (min_log2_tiles - tile_cols_log2)
                                      : 0;
    uint32_t tile_rows_log2 = min_log2_tile_rows;
    if (!input.is_bridge) {
      while (tile_rows_log2 < max_log2_tile_rows) {
        // increment_tile_rows_log2  f(1)
        uint32_t increment_tile_rows_log2;
        if (!ReadF(bit_buffer, 1, increment_tile_rows_log2)) {
          return nullptr;
        }
        if (increment_tile_rows_log2 == 1) {
          tile_params->increment_tile_rows_log2_count++;
          tile_rows_log2++;
        } else {
          break;
        }
      }
    }
    if (tile_rows_log2 > 6) {
      return nullptr;
    }
    tile_params->SbRowStarts =
        UniformSpacing(tile_rows_log2, mi_rows, input.uniform_sb_size);
    tile_params->TileRows =
        static_cast<uint32_t>(tile_params->SbRowStarts.size());
    tile_params->TileColsLog2 = tile_cols_log2;

  } else {
    uint32_t widest_tile_sb = 1;
    uint32_t start_sb = 0;
    while (start_sb < sb_cols) {
      // Section 6.17.7: "It is a requirement of bitstream conformance that
      // TileCols is less than or equal to MAX_TILE_COLS."
      if (tile_params->SbColStarts.size() >= kMaxTileCols) {
        return nullptr;
      }
      tile_params->SbColStarts.push_back(start_sb);
      uint32_t n = static_cast<uint32_t>(
          std::min<uint64_t>(sb_cols - start_sb, max_tile_width_sb));
      // width_in_sbs_minus_1  ns(n)
      uint32_t width_in_sbs_minus_1;
      if (!ReadNs(bit_buffer, n, width_in_sbs_minus_1)) {
        return nullptr;
      }
      tile_params->width_in_sbs_minus_1.push_back(width_in_sbs_minus_1);
      uint32_t size_sb = width_in_sbs_minus_1 + 1;
      widest_tile_sb = std::max(size_sb, widest_tile_sb);
      start_sb += size_sb;
    }
    tile_params->TileCols =
        static_cast<uint32_t>(tile_params->SbColStarts.size());
    tile_params->TileColsLog2 = TileLog2(1, tile_params->TileCols);
    uint64_t max_tile_area_sb2;
    if (min_log2_tiles > 0) {
      max_tile_area_sb2 =
          (static_cast<uint64_t>(sb_rows) * sb_cols) >> (min_log2_tiles + 1);
    } else {
      max_tile_area_sb2 = static_cast<uint64_t>(sb_rows) * sb_cols;
    }
    uint64_t max_tile_height_sb =
        std::max<uint64_t>(max_tile_area_sb2 / widest_tile_sb, 1);
    start_sb = 0;
    while (start_sb < sb_rows) {
      // Section 6.17.7: "It is a requirement of bitstream conformance that
      // TileRows is less than or equal to MAX_TILE_ROWS."
      if (tile_params->SbRowStarts.size() >= kMaxTileRows) {
        return nullptr;
      }
      tile_params->SbRowStarts.push_back(start_sb);
      uint32_t max_height = static_cast<uint32_t>(
          std::min<uint64_t>(sb_rows - start_sb, max_tile_height_sb));
      // height_in_sbs_minus_1  ns(maxHeight)
      uint32_t height_in_sbs_minus_1;
      if (!ReadNs(bit_buffer, max_height, height_in_sbs_minus_1)) {
        return nullptr;
      }
      tile_params->height_in_sbs_minus_1.push_back(height_in_sbs_minus_1);
      start_sb += height_in_sbs_minus_1 + 1;
    }
    tile_params->TileRows =
        static_cast<uint32_t>(tile_params->SbRowStarts.size());
  }
  tile_params->TileRowsLog2 = TileLog2(1, tile_params->TileRows);
  tile_params->SbCols = sb_cols;
  tile_params->SbRows = sb_rows;
  tile_params->SbShift = sb_shift;

  return tile_params;
}

// Parse the tile info from the supplied buffer.
std::unique_ptr<Av2TileInfoParser::TileInfoState>
Av2TileInfoParser::ParseTileInfo(const uint8_t* data, size_t length,
                                 const TileInfoInput& input) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseTileInfo(&bit_buffer, input);
}

std::unique_ptr<Av2TileInfoParser::TileInfoState>
Av2TileInfoParser::ParseTileInfo(BitBuffer* bit_buffer,
                                 const TileInfoInput& input) noexcept {
  // AV2 tile_info() parser.
  // Section 5.18.7.2 ("Tile info syntax") of the AV2 spec.
  auto tile_info = std::make_unique<TileInfoState>();

  uint32_t sb4x4 = SbSizeNum4x4(input.sb_size);
  uint32_t sb_shift = SbSizeMiLog2(input.sb_size);
  uint32_t sb_cols = (input.mi_cols + sb4x4 - 1) >> sb_shift;
  uint32_t sb_rows = (input.mi_rows + sb4x4 - 1) >> sb_shift;
  uint32_t have_tile_params =
      input.is_bridge ? 0 : input.seq_tile_info_present_flag;
  const TileParamsState* seq = input.seq_tile_params;
  if (have_tile_params && seq == nullptr) {
    return nullptr;
  }
  bool eligible = false;
  if (have_tile_params) {
    if (seq->uniform_tile_spacing_flag) {
      eligible = UniformEligible(seq->TileRowsLog2, sb_rows) &&
                 UniformEligible(seq->TileColsLog2, sb_cols);
    } else {
      eligible = (seq->SbCols == sb_cols && seq->SbRows == sb_rows);
    }
  }
  if (have_tile_params && eligible) {
    if (input.allow_tile_info_change) {
      // reuse_tile_info  f(1)
      if (!ReadF(bit_buffer, 1, tile_info->reuse_tile_info)) {
        return nullptr;
      }
    } else {
      tile_info->reuse_tile_info = 1;
    }
  } else {
    tile_info->reuse_tile_info = 0;
  }

  std::vector<uint32_t> sb_col_starts;
  std::vector<uint32_t> sb_row_starts;
  uint32_t sb_shift2;
  if (tile_info->reuse_tile_info) {
    // reuse_tile_params() (Section 5.18.7.4)
    if (seq->uniform_tile_spacing_flag) {
      if (seq->TileColsLog2 > 6 || seq->TileRowsLog2 > 6) {
        return nullptr;
      }
      sb_shift2 = SbSizeMiLog2(input.seq_sb_size);
      sb_col_starts =
          UniformSpacing(seq->TileColsLog2, input.mi_cols, input.seq_sb_size);
      sb_row_starts =
          UniformSpacing(seq->TileRowsLog2, input.mi_rows, input.seq_sb_size);
    } else {
      sb_shift2 = SbSizeMiLog2(input.sb_size);
      sb_col_starts = seq->SbColStarts;
      sb_row_starts = seq->SbRowStarts;
    }
  } else {
    TileParamsInput params_input;
    params_input.frame_width = input.frame_width;
    params_input.frame_height = input.frame_height;
    params_input.uniform_sb_size = input.seq_sb_size;
    params_input.sb_size = input.sb_size;
    params_input.is_bridge = input.is_bridge;
    params_input.seq_level_idx = input.seq_level_idx;
    params_input.seq_tier = input.seq_tier;
    tile_info->tile_params = ParseTileParams(bit_buffer, params_input);
    if (tile_info->tile_params == nullptr) {
      return nullptr;
    }
    sb_shift2 = tile_info->tile_params->SbShift;
    sb_col_starts = tile_info->tile_params->SbColStarts;
    sb_row_starts = tile_info->tile_params->SbRowStarts;
  }
  tile_info->TileCols = static_cast<uint32_t>(sb_col_starts.size());
  tile_info->TileRows = static_cast<uint32_t>(sb_row_starts.size());
  if (tile_info->TileCols == 0 || tile_info->TileRows == 0) {
    return nullptr;
  }
  tile_info->TileColsLog2 = TileLog2(1, tile_info->TileCols);
  tile_info->TileRowsLog2 = TileLog2(1, tile_info->TileRows);

  for (uint32_t i = 0; i < tile_info->TileCols; i++) {
    tile_info->MiColStarts.push_back(sb_col_starts[i] << sb_shift2);
  }
  for (uint32_t i = 0; i < tile_info->TileRows; i++) {
    tile_info->MiRowStarts.push_back(sb_row_starts[i] << sb_shift2);
  }
  tile_info->MiColStarts.push_back(input.mi_cols);
  tile_info->MiRowStarts.push_back(input.mi_rows);

  if ((tile_info->TileCols > 1 || tile_info->TileRows > 1) &&
      !input.is_bridge && input.tip_frame_mode != TIP_FRAME_AS_OUTPUT) {
    if (!input.enable_avg_cdf || !input.avg_cdf_type) {
      // context_update_tile_id  f(TileRowsLog2 + TileColsLog2)
      if (!ReadF(bit_buffer, tile_info->TileRowsLog2 + tile_info->TileColsLog2,
                 tile_info->context_update_tile_id)) {
        return nullptr;
      }
      // Section 6.17.7: "It is a requirement of bitstream conformance that
      // context_update_tile_id is less than TileCols * TileRows."
      if (tile_info->context_update_tile_id >=
          tile_info->TileCols * tile_info->TileRows) {
#ifdef FPRINT_ERRORS
        fprintf(stderr, "invalid context_update_tile_id: %" PRIu32 "\n",
                tile_info->context_update_tile_id);
#endif  // FPRINT_ERRORS
        return nullptr;
      }
    }
    // tile_size_bytes_minus_1  f(2)
    if (!ReadF(bit_buffer, 2, tile_info->tile_size_bytes_minus_1)) {
      return nullptr;
    }
    tile_info->TileSizeBytes = tile_info->tile_size_bytes_minus_1 + 1;
  } else {
    tile_info->context_update_tile_id = 0;
  }

  return tile_info;
}

#ifdef FDUMP_DEFINE
void Av2TileInfoParser::TileParamsState::fdump(FILE* outfp,
                                               int indent_level) const {
  fprintf(outfp, "tile_params {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "uniform_tile_spacing_flag: %" PRIu32,
          uniform_tile_spacing_flag);

  if (uniform_tile_spacing_flag) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "increment_tile_cols_log2_count: %" PRIu32,
            increment_tile_cols_log2_count);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "increment_tile_rows_log2_count: %" PRIu32,
            increment_tile_rows_log2_count);
  } else {
    fdump_uint32_vector(outfp, indent_level, "width_in_sbs_minus_1",
                        width_in_sbs_minus_1);
    fdump_uint32_vector(outfp, indent_level, "height_in_sbs_minus_1",
                        height_in_sbs_minus_1);
  }

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "TileCols: %" PRIu32, TileCols);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "TileRows: %" PRIu32, TileRows);

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}

void Av2TileInfoParser::TileInfoState::fdump(FILE* outfp,
                                             int indent_level) const {
  fprintf(outfp, "tile_info {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "reuse_tile_info: %" PRIu32, reuse_tile_info);

  if (tile_params != nullptr) {
    fdump_indent_level(outfp, indent_level);
    tile_params->fdump(outfp, indent_level);
  }

  if (TileCols > 1 || TileRows > 1) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "context_update_tile_id: %" PRIu32, context_update_tile_id);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "tile_size_bytes_minus_1: %" PRIu32,
            tile_size_bytes_minus_1);
  }

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "TileCols: %" PRIu32, TileCols);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "TileRows: %" PRIu32, TileRows);

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
