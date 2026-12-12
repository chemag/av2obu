/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_filter_params_parser.h"

#include <stdio.h>

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

std::unique_ptr<Av2FilterParamsParser::DeblockingFilterParamsState>
Av2FilterParamsParser::ParseDeblockingFilterParams(
    BitBuffer* bit_buffer, const FilterParamsInput& input) noexcept {
  // AV2 deblocking_filter_params() parser.
  // Section 5.18.5.2 ("Deblocking filter params syntax") of the AV2 spec.
  auto df = std::make_unique<DeblockingFilterParamsState>();
  if (input.CodedLossless) {
    df->apply_deblocking_filter[0] = 0;
    df->apply_deblocking_filter[1] = 0;
    return df;
  }
  df->read = true;
  if (input.enable_df_sub_pu && input.FrameType == INTER_FRAME) {
    df->allow_df_sub_pu_coded = 1;
    // allow_df_sub_pu  f(1)
    if (!ReadF(bit_buffer, 1, df->allow_df_sub_pu)) {
      return nullptr;
    }
  } else {
    df->allow_df_sub_pu = 0;
  }
  if (input.mfh_deblocking_filter_update) {
    df->apply_deblocking_filter[0] = input.mfh_apply_deblocking_filter[0];
    df->apply_deblocking_filter[1] = input.mfh_apply_deblocking_filter[1];
    df->apply_deblocking_filter[2] = 0;
    df->apply_deblocking_filter[3] = 0;
    if (input.NumPlanes > 1) {
      if (df->apply_deblocking_filter[0] || df->apply_deblocking_filter[1]) {
        df->apply_deblocking_filter[2] = input.mfh_apply_deblocking_filter[2];
        df->apply_deblocking_filter[3] = input.mfh_apply_deblocking_filter[3];
      }
    }
  } else {
    // apply_deblocking_filter[ 0 ]  f(1)
    // apply_deblocking_filter[ 1 ]  f(1)
    if (!ReadF(bit_buffer, 1, df->apply_deblocking_filter[0]) ||
        !ReadF(bit_buffer, 1, df->apply_deblocking_filter[1])) {
      return nullptr;
    }
    df->num_apply_coded = 2;
    df->apply_deblocking_filter[2] = 0;
    df->apply_deblocking_filter[3] = 0;
    if (input.NumPlanes > 1) {
      if (df->apply_deblocking_filter[0] || df->apply_deblocking_filter[1]) {
        // apply_deblocking_filter[ 2 ]  f(1)
        // apply_deblocking_filter[ 3 ]  f(1)
        if (!ReadF(bit_buffer, 1, df->apply_deblocking_filter[2]) ||
            !ReadF(bit_buffer, 1, df->apply_deblocking_filter[3])) {
          return nullptr;
        }
        df->num_apply_coded = 4;
      }
    }
  }
  for (uint32_t i = 0; i < 4; i++) {
    if (df->apply_deblocking_filter[i]) {
      // df_delta_q_present[ i ]  f(1)
      if (!ReadF(bit_buffer, 1, df->df_delta_q_present[i])) {
        return nullptr;
      }
      if (df->df_delta_q_present[i]) {
        uint32_t df_par_bits = input.df_par_bits_minus_2 + 2;
        // df_delta_q[ i ]  f(dfParBits)
        if (!ReadF(bit_buffer, df_par_bits, df->df_delta_q[i])) {
          return nullptr;
        }
        df->DfDeltaQ[i] = static_cast<int32_t>(df->df_delta_q[i]) -
                          static_cast<int32_t>(1U << (df_par_bits - 1));
      } else {
        df->DfDeltaQ[i] = (i == 1) ? df->DfDeltaQ[0] : 0;
      }
    } else {
      df->DfDeltaQ[i] = 0;
    }
  }
  return df;
}

std::unique_ptr<Av2FilterParamsParser::GdfParamsState>
Av2FilterParamsParser::ParseGdfParams(BitBuffer* bit_buffer,
                                      const FilterParamsInput& input) noexcept {
  // AV2 gdf_params() parser.
  // Section 5.18.7.9 ("GDF params syntax") of the AV2 spec.
  auto gdf = std::make_unique<GdfParamsState>();
  if (input.CodedLossless || !input.enable_gdf) {
    gdf->gdf_frame_enable = 0;
    return gdf;
  }
  if (input.single_picture_header_flag) {
    gdf->gdf_frame_enable = 1;
  } else {
    gdf->gdf_frame_enable_coded = true;
    // gdf_frame_enable  f(1)
    if (!ReadF(bit_buffer, 1, gdf->gdf_frame_enable)) {
      return nullptr;
    }
  }
  if (!gdf->gdf_frame_enable) {
    return gdf;
  }
  uint32_t gdf_blk_size = std::max(SbSizeWidth(input.SbSize), kGdfMinSize);
  if (input.gdf_unit_matches_sb_size) {
    gdf_blk_size = SbSizeWidth(input.SbSize);
  } else if (input.SbSize == BLOCK_64X64) {
    uint32_t a = 0;
    for (uint32_t i = 0; i < input.TileCols && i < input.MiColStarts.size();
         i++) {
      a |= input.MiColStarts[i];
    }
    for (uint32_t i = 0; i < input.TileRows && i < input.MiRowStarts.size();
         i++) {
      a |= input.MiRowStarts[i];
    }
    if (a & 16U) {
      gdf_blk_size = 64;
    }
  }
  gdf->GdfBlkSize = gdf_blk_size;
  if (static_cast<uint64_t>(input.MiCols) * kMiSize > gdf_blk_size ||
      static_cast<uint64_t>(input.MiRows) * kMiSize > gdf_blk_size ||
      (input.disable_loopfilters_across_tiles &&
       (input.TileRows > 1 || input.TileCols > 1))) {
    gdf->gdf_per_block_coded = true;
    // gdf_per_block  f(1)
    if (!ReadF(bit_buffer, 1, gdf->gdf_per_block)) {
      return nullptr;
    }
  } else {
    gdf->gdf_per_block = 0;
  }
  // gdf_pic_qc_idx  f(2)
  // gdf_pic_scale_idx  f(2)
  if (!ReadF(bit_buffer, 2, gdf->gdf_pic_qc_idx) ||
      !ReadF(bit_buffer, 2, gdf->gdf_pic_scale_idx)) {
    return nullptr;
  }
  gdf->GdfPixScale = 1 + gdf->gdf_pic_scale_idx;
  return gdf;
}

std::unique_ptr<Av2FilterParamsParser::CdefParamsState>
Av2FilterParamsParser::ParseCdefParams(
    BitBuffer* bit_buffer, const FilterParamsInput& input) noexcept {
  // AV2 cdef_params() parser.
  // Section 5.18.7.10 ("CDEF params syntax") of the AV2 spec.
  auto cdef = std::make_unique<CdefParamsState>();
  cdef->num_planes = input.NumPlanes;
  if (input.CodedLossless || !input.enable_cdef) {
    cdef->cdef_frame_enable = 0;
    return cdef;
  }
  if (input.single_picture_header_flag) {
    cdef->cdef_frame_enable = 1;
  } else {
    cdef->cdef_frame_enable_coded = true;
    // cdef_frame_enable  f(1)
    if (!ReadF(bit_buffer, 1, cdef->cdef_frame_enable)) {
      return nullptr;
    }
  }
  if (!cdef->cdef_frame_enable) {
    return cdef;
  }
  // cdef_damping_minus_3  f(2)
  // cdef_strengths_minus_1  f(3)
  if (!ReadF(bit_buffer, 2, cdef->cdef_damping_minus_3) ||
      !ReadF(bit_buffer, 3, cdef->cdef_strengths_minus_1)) {
    return nullptr;
  }
  cdef->CdefDamping = cdef->cdef_damping_minus_3 + 3;
  cdef->CdefStrengths = cdef->cdef_strengths_minus_1 + 1;
  if (input.CdefOnSkipTxfm == CDEF_ON_SKIP_TXFM_ADAPTIVE) {
    cdef->cdef_on_skip_txfm_frame_enable_coded = true;
    // cdef_on_skip_txfm_frame_enable  f(1)
    if (!ReadF(bit_buffer, 1, cdef->cdef_on_skip_txfm_frame_enable)) {
      return nullptr;
    }
  } else if (input.CdefOnSkipTxfm == CDEF_ON_SKIP_TXFM_ALWAYS_ON) {
    cdef->cdef_on_skip_txfm_frame_enable = 1;
  } else {
    cdef->cdef_on_skip_txfm_frame_enable = 0;
  }
  for (uint32_t i = 0; i < cdef->CdefStrengths; i++) {
    uint32_t pri_zero;
    uint32_t pri_strength = 0;
    uint32_t sec_strength;
    // cdef_y_pri_zero  f(1)
    if (!ReadF(bit_buffer, 1, pri_zero)) {
      return nullptr;
    }
    if (!pri_zero) {
      // cdef_y_pri_strength[ i ]  f(4)
      if (!ReadF(bit_buffer, 4, pri_strength)) {
        return nullptr;
      }
    }
    // cdef_y_sec_strength[ i ]  f(2)
    if (!ReadF(bit_buffer, 2, sec_strength)) {
      return nullptr;
    }
    if (sec_strength == 3) {
      sec_strength += 1;
    }
    cdef->cdef_y_pri_zero.push_back(pri_zero);
    cdef->cdef_y_pri_strength.push_back(pri_strength);
    cdef->cdef_y_sec_strength.push_back(sec_strength);
    if (input.NumPlanes > 1) {
      pri_strength = 0;
      // cdef_uv_pri_zero  f(1)
      if (!ReadF(bit_buffer, 1, pri_zero)) {
        return nullptr;
      }
      if (!pri_zero) {
        // cdef_uv_pri_strength[ i ]  f(4)
        if (!ReadF(bit_buffer, 4, pri_strength)) {
          return nullptr;
        }
      }
      // cdef_uv_sec_strength[ i ]  f(2)
      if (!ReadF(bit_buffer, 2, sec_strength)) {
        return nullptr;
      }
      if (sec_strength == 3) {
        sec_strength += 1;
      }
      cdef->cdef_uv_pri_zero.push_back(pri_zero);
      cdef->cdef_uv_pri_strength.push_back(pri_strength);
      cdef->cdef_uv_sec_strength.push_back(sec_strength);
    }
  }
  return cdef;
}

#ifdef FDUMP_DEFINE
void Av2FilterParamsParser::DeblockingFilterParamsState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "deblocking_filter_params {");
  indent_level = indent_level_incr(indent_level);

  if (read) {
    if (allow_df_sub_pu_coded) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "allow_df_sub_pu: %" PRIu32, allow_df_sub_pu);
    }
    fdump_uint32_array(outfp, indent_level, "apply_deblocking_filter",
                       apply_deblocking_filter.data(), 4);
    for (uint32_t i = 0; i < 4; i++) {
      if (apply_deblocking_filter[i]) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "df_delta_q_present[%" PRIu32 "]: %" PRIu32, i,
                df_delta_q_present[i]);
        if (df_delta_q_present[i]) {
          fdump_indent_level(outfp, indent_level);
          fprintf(outfp, "df_delta_q[%" PRIu32 "]: %" PRIu32, i, df_delta_q[i]);
        }
      }
    }
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}

void Av2FilterParamsParser::GdfParamsState::fdump(FILE* outfp,
                                                  int indent_level) const {
  fprintf(outfp, "gdf_params {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "gdf_frame_enable: %" PRIu32, gdf_frame_enable);
  if (gdf_frame_enable) {
    if (gdf_per_block_coded) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "gdf_per_block: %" PRIu32, gdf_per_block);
    }
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "gdf_pic_qc_idx: %" PRIu32, gdf_pic_qc_idx);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "gdf_pic_scale_idx: %" PRIu32, gdf_pic_scale_idx);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}

void Av2FilterParamsParser::CdefParamsState::fdump(FILE* outfp,
                                                   int indent_level) const {
  fprintf(outfp, "cdef_params {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "cdef_frame_enable: %" PRIu32, cdef_frame_enable);
  if (cdef_frame_enable) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "cdef_damping_minus_3: %" PRIu32, cdef_damping_minus_3);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "cdef_strengths_minus_1: %" PRIu32, cdef_strengths_minus_1);
    if (cdef_on_skip_txfm_frame_enable_coded) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "cdef_on_skip_txfm_frame_enable: %" PRIu32,
              cdef_on_skip_txfm_frame_enable);
    }
    fdump_uint32_vector(outfp, indent_level, "cdef_y_pri_zero",
                        cdef_y_pri_zero);
    fdump_uint32_vector(outfp, indent_level, "cdef_y_pri_strength",
                        cdef_y_pri_strength);
    fdump_uint32_vector(outfp, indent_level, "cdef_y_sec_strength",
                        cdef_y_sec_strength);
    if (num_planes > 1) {
      fdump_uint32_vector(outfp, indent_level, "cdef_uv_pri_zero",
                          cdef_uv_pri_zero);
      fdump_uint32_vector(outfp, indent_level, "cdef_uv_pri_strength",
                          cdef_uv_pri_strength);
      fdump_uint32_vector(outfp, indent_level, "cdef_uv_sec_strength",
                          cdef_uv_sec_strength);
    }
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
