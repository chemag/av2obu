/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_film_grain_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

namespace {
// the scaling points of a component: num_*_points, the bit widths, and the
// (accumulated) point values and scalings
bool ParsePoints(BitBuffer* bb, uint32_t& num_points, uint32_t& incr_bits,
                 uint32_t& scal_bits, std::vector<uint32_t>& values,
                 std::vector<uint32_t>& scalings) {
  if (!ReadF(bb, 4, num_points)) {
    return false;
  }
  // Section 6.18.10.2: "num_*_points is less than or equal to 14"
  if (num_points > 14) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid film grain num_points: %" PRIu32 "\n", num_points);
#endif  // FPRINT_ERRORS
    return false;
  }
  if (num_points > 0) {
    // point_value_increment_bits_minus_1  f(3)
    // point_scaling_bits_minus_5  f(2)
    if (!ReadF(bb, 3, incr_bits) || !ReadF(bb, 2, scal_bits)) {
      return false;
    }
  }
  for (uint32_t i = 0; i < num_points; i++) {
    uint32_t value;
    uint32_t scaling;
    if (!ReadF(bb, incr_bits + 1, value)) {
      return false;
    }
    if (i > 0) {
      value += values[i - 1];
    }
    if (!ReadF(bb, scal_bits + 5, scaling)) {
      return false;
    }
    values.push_back(value);
    scalings.push_back(scaling);
  }
  return true;
}

bool ParseArCoeffs(BitBuffer* bb, uint32_t& bits_minus_5, uint32_t num_pos,
                   std::vector<int32_t>& coeffs) {
  if (!ReadF(bb, 2, bits_minus_5)) {
    return false;
  }
  uint32_t bits = bits_minus_5 + 5;
  for (uint32_t i = 0; i < num_pos; i++) {
    uint32_t coeff;
    if (!ReadF(bb, bits, coeff)) {
      return false;
    }
    coeffs.push_back(static_cast<int32_t>(coeff) -
                     static_cast<int32_t>(1U << (bits - 1)));
  }
  return true;
}
}  // namespace

bool Av2FilmGrainParser::ParseFilmGrainModel(BitBuffer* bb, uint32_t monochrome,
                                             uint32_t sub_x, uint32_t sub_y,
                                             FilmGrainModelState& m) noexcept {
  // AV2 film_grain_model( monochrome, subX, subY ) parser.
  // Section 5.18.10.2 ("Film grain model syntax") of the AV2 spec.
  m.monochrome = monochrome;
  if (!monochrome && !ReadF(bb, 1, m.chroma_scaling_from_luma)) {
    return false;
  }
  if (!ParsePoints(bb, m.num_y_points, m.y_point_value_increment_bits_minus_1,
                   m.y_point_scaling_bits_minus_5, m.point_y_value,
                   m.point_y_scaling)) {
    return false;
  }
  if (!monochrome && !m.chroma_scaling_from_luma) {
    if (!ParsePoints(bb, m.num_cb_points,
                     m.cb_point_value_increment_bits_minus_1,
                     m.cb_point_scaling_bits_minus_5, m.point_cb_value,
                     m.point_cb_scaling) ||
        !ParsePoints(bb, m.num_cr_points,
                     m.cr_point_value_increment_bits_minus_1,
                     m.cr_point_scaling_bits_minus_5, m.point_cr_value,
                     m.point_cr_scaling)) {
      return false;
    }
    // Section 6.18.10.2: in 4:2:0, num_cr_points is 0 iff num_cb_points
    // is 0
    if (sub_x == 1 && sub_y == 1 &&
        ((m.num_cb_points == 0) != (m.num_cr_points == 0))) {
#ifdef FPRINT_ERRORS
      fprintf(stderr, "invalid film grain num_cb_points/num_cr_points\n");
#endif  // FPRINT_ERRORS
      return false;
    }
  }
  // grain_scaling_minus_8  f(2)
  // ar_coeff_lag  f(2)
  if (!ReadF(bb, 2, m.grain_scaling_minus_8) || !ReadF(bb, 2, m.ar_coeff_lag)) {
    return false;
  }
  uint32_t num_pos_luma = 2 * m.ar_coeff_lag * (m.ar_coeff_lag + 1);
  uint32_t num_pos_chroma = num_pos_luma;
  if (m.num_y_points) {
    num_pos_chroma = num_pos_luma + 1;
    if (!ParseArCoeffs(bb, m.bits_per_ar_coeff_y_minus_5, num_pos_luma,
                       m.ar_coeffs_y)) {
      return false;
    }
  }
  if (m.chroma_scaling_from_luma || m.num_cb_points) {
    if (!ParseArCoeffs(bb, m.bits_per_ar_coeff_cb_minus_5, num_pos_chroma,
                       m.ar_coeffs_cb)) {
      return false;
    }
  }
  if (m.chroma_scaling_from_luma || m.num_cr_points) {
    if (!ParseArCoeffs(bb, m.bits_per_ar_coeff_cr_minus_5, num_pos_chroma,
                       m.ar_coeffs_cr)) {
      return false;
    }
  }
  // ar_coeff_shift_minus_6  f(2)
  // grain_scale_shift  f(2)
  if (!ReadF(bb, 2, m.ar_coeff_shift_minus_6) ||
      !ReadF(bb, 2, m.grain_scale_shift)) {
    return false;
  }
  if (m.num_cb_points) {
    if (!ReadF(bb, 8, m.cb_mult) || !ReadF(bb, 8, m.cb_luma_mult) ||
        !ReadF(bb, 9, m.cb_offset)) {
      return false;
    }
  }
  if (m.num_cr_points) {
    if (!ReadF(bb, 8, m.cr_mult) || !ReadF(bb, 8, m.cr_luma_mult) ||
        !ReadF(bb, 9, m.cr_offset)) {
      return false;
    }
  }
  // overlap_flag  f(1)
  // clip_to_restricted_range  f(1)
  if (!ReadF(bb, 1, m.overlap_flag) ||
      !ReadF(bb, 1, m.clip_to_restricted_range)) {
    return false;
  }
  if (m.clip_to_restricted_range && !ReadF(bb, 1, m.fg_mc_identity)) {
    return false;
  }
  // film_grain_block_size  f(1)
  return ReadF(bb, 1, m.film_grain_block_size);
}

// Parse the film grain OBU from the supplied buffer.
std::unique_ptr<Av2FilmGrainParser::FilmGrainState>
Av2FilmGrainParser::ParseFilmGrain(const uint8_t* data,
                                   size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseFilmGrain(&bit_buffer);
}

std::unique_ptr<Av2FilmGrainParser::FilmGrainState>
Av2FilmGrainParser::ParseFilmGrain(BitBuffer* bb) noexcept {
  // AV2 film_grain_obu() parser.
  // Section 5.14 ("Film grain OBU syntax") of the AV2 spec.
  auto fg = std::make_unique<FilmGrainState>();

  // fgm_update_flags  f(8)
  // fgm_chroma_idc  uvlc()
  if (!ReadF(bb, 8, fg->fgm_update_flags) ||
      !ReadUvlc(bb, fg->fgm_chroma_idc)) {
    return nullptr;
  }
  // Section 6.14: "fgm_chroma_idc is less than or equal to 3"
  if (fg->fgm_chroma_idc > 3) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid fgm_chroma_idc: %" PRIu32 "\n",
            fg->fgm_chroma_idc);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  uint32_t sub_x = (fg->fgm_chroma_idc == CHROMA_FORMAT_444) ? 0 : 1;
  uint32_t sub_y = (fg->fgm_chroma_idc == CHROMA_FORMAT_444 ||
                    fg->fgm_chroma_idc == CHROMA_FORMAT_422)
                       ? 0
                       : 1;
  uint32_t monochrome = (fg->fgm_chroma_idc == CHROMA_FORMAT_400) ? 1 : 0;
  for (uint32_t i = 0; i < kMaxFilmGrain; i++) {
    if (fg->fgm_update_flags & (1u << i)) {
      FilmGrainModelState model;
      model.fgm_index = i;
      if (!ParseFilmGrainModel(bb, monochrome, sub_x, sub_y, model)) {
        return nullptr;
      }
      fg->film_grain_models.push_back(model);
    }
  }
  return fg;
}

#ifdef FDUMP_DEFINE
void Av2FilmGrainParser::FilmGrainModelState::fdump(FILE* outfp,
                                                    int indent_level) const {
  fprintf(outfp, "film_grain_model[%" PRIu32 "] {", fgm_index);
  indent_level = indent_level_incr(indent_level);
#define FDUMP_FIELD(field)                                             \
  do {                                                                 \
    fdump_indent_level(outfp, indent_level);                           \
    fprintf(outfp, #field ": %" PRIu32, static_cast<uint32_t>(field)); \
  } while (0)

  if (!monochrome) {
    FDUMP_FIELD(chroma_scaling_from_luma);
  }
  FDUMP_FIELD(num_y_points);
  if (num_y_points) {
    FDUMP_FIELD(y_point_value_increment_bits_minus_1);
    FDUMP_FIELD(y_point_scaling_bits_minus_5);
    fdump_uint32_vector(outfp, indent_level, "point_y_value", point_y_value);
    fdump_uint32_vector(outfp, indent_level, "point_y_scaling",
                        point_y_scaling);
  }
  if (!monochrome && !chroma_scaling_from_luma) {
    FDUMP_FIELD(num_cb_points);
    if (num_cb_points) {
      FDUMP_FIELD(cb_point_value_increment_bits_minus_1);
      FDUMP_FIELD(cb_point_scaling_bits_minus_5);
      fdump_uint32_vector(outfp, indent_level, "point_cb_value",
                          point_cb_value);
      fdump_uint32_vector(outfp, indent_level, "point_cb_scaling",
                          point_cb_scaling);
    }
    FDUMP_FIELD(num_cr_points);
    if (num_cr_points) {
      FDUMP_FIELD(cr_point_value_increment_bits_minus_1);
      FDUMP_FIELD(cr_point_scaling_bits_minus_5);
      fdump_uint32_vector(outfp, indent_level, "point_cr_value",
                          point_cr_value);
      fdump_uint32_vector(outfp, indent_level, "point_cr_scaling",
                          point_cr_scaling);
    }
  }
  FDUMP_FIELD(grain_scaling_minus_8);
  FDUMP_FIELD(ar_coeff_lag);
  if (num_y_points) {
    FDUMP_FIELD(bits_per_ar_coeff_y_minus_5);
    fdump_int32_vector(outfp, indent_level, "ar_coeffs_y", ar_coeffs_y);
  }
  if (chroma_scaling_from_luma || num_cb_points) {
    FDUMP_FIELD(bits_per_ar_coeff_cb_minus_5);
    fdump_int32_vector(outfp, indent_level, "ar_coeffs_cb", ar_coeffs_cb);
  }
  if (chroma_scaling_from_luma || num_cr_points) {
    FDUMP_FIELD(bits_per_ar_coeff_cr_minus_5);
    fdump_int32_vector(outfp, indent_level, "ar_coeffs_cr", ar_coeffs_cr);
  }
  FDUMP_FIELD(ar_coeff_shift_minus_6);
  FDUMP_FIELD(grain_scale_shift);
  if (num_cb_points) {
    FDUMP_FIELD(cb_mult);
    FDUMP_FIELD(cb_luma_mult);
    FDUMP_FIELD(cb_offset);
  }
  if (num_cr_points) {
    FDUMP_FIELD(cr_mult);
    FDUMP_FIELD(cr_luma_mult);
    FDUMP_FIELD(cr_offset);
  }
  FDUMP_FIELD(overlap_flag);
  FDUMP_FIELD(clip_to_restricted_range);
  if (clip_to_restricted_range) {
    FDUMP_FIELD(fg_mc_identity);
  }
  FDUMP_FIELD(film_grain_block_size);
#undef FDUMP_FIELD

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}

void Av2FilmGrainParser::FilmGrainState::fdump(FILE* outfp,
                                               int indent_level) const {
  fprintf(outfp, "film_grain_obu {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "fgm_update_flags: %" PRIu32, fgm_update_flags);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "fgm_chroma_idc: %" PRIu32, fgm_chroma_idc);
  for (const auto& model : film_grain_models) {
    fdump_indent_level(outfp, indent_level);
    model.fdump(outfp, indent_level);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
