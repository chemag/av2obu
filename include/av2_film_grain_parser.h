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

// A class for parsing out a film grain OBU (`film_grain_obu()`, as defined
// in Section 5.14 of the AV2 spec), with its film grain models
// (`film_grain_model( monochrome, subX, subY )`, Section 5.18.10.2).
class Av2FilmGrainParser {
 public:
  // The parsed state of a film grain model.
  struct FilmGrainModelState {
#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // the model index (bit i of fgm_update_flags)
    uint32_t fgm_index = 0;
    uint32_t monochrome = 0;
    uint32_t chroma_scaling_from_luma = 0;
    uint32_t num_y_points = 0;
    uint32_t y_point_value_increment_bits_minus_1 = 0;
    uint32_t y_point_scaling_bits_minus_5 = 0;
    std::vector<uint32_t> point_y_value;
    std::vector<uint32_t> point_y_scaling;
    uint32_t num_cb_points = 0;
    uint32_t cb_point_value_increment_bits_minus_1 = 0;
    uint32_t cb_point_scaling_bits_minus_5 = 0;
    std::vector<uint32_t> point_cb_value;
    std::vector<uint32_t> point_cb_scaling;
    uint32_t num_cr_points = 0;
    uint32_t cr_point_value_increment_bits_minus_1 = 0;
    uint32_t cr_point_scaling_bits_minus_5 = 0;
    std::vector<uint32_t> point_cr_value;
    std::vector<uint32_t> point_cr_scaling;
    uint32_t grain_scaling_minus_8 = 0;
    uint32_t ar_coeff_lag = 0;
    uint32_t bits_per_ar_coeff_y_minus_5 = 0;
    std::vector<int32_t> ar_coeffs_y;
    uint32_t bits_per_ar_coeff_cb_minus_5 = 0;
    std::vector<int32_t> ar_coeffs_cb;
    uint32_t bits_per_ar_coeff_cr_minus_5 = 0;
    std::vector<int32_t> ar_coeffs_cr;
    uint32_t ar_coeff_shift_minus_6 = 0;
    uint32_t grain_scale_shift = 0;
    uint32_t cb_mult = 0;
    uint32_t cb_luma_mult = 0;
    uint32_t cb_offset = 0;
    uint32_t cr_mult = 0;
    uint32_t cr_luma_mult = 0;
    uint32_t cr_offset = 0;
    uint32_t overlap_flag = 0;
    uint32_t clip_to_restricted_range = 0;
    uint32_t fg_mc_identity = 0;
    uint32_t film_grain_block_size = 0;
  };

  // The parsed state of the film grain OBU.
  struct FilmGrainState {
    FilmGrainState() = default;
    ~FilmGrainState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    FilmGrainState(const FilmGrainState&) = delete;
    FilmGrainState(FilmGrainState&&) = delete;
    FilmGrainState& operator=(const FilmGrainState&) = delete;
    FilmGrainState& operator=(FilmGrainState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t fgm_update_flags = 0;
    uint32_t fgm_chroma_idc = 0;
    std::vector<FilmGrainModelState> film_grain_models;
  };

  // Parse a film_grain_model( monochrome, subX, subY ) from the supplied
  // buffer.
  static bool ParseFilmGrainModel(BitBuffer* bit_buffer, uint32_t monochrome,
                                  uint32_t sub_x, uint32_t sub_y,
                                  FilmGrainModelState& model) noexcept;

  // Parse the film grain OBU from the supplied buffer.
  static std::unique_ptr<FilmGrainState> ParseFilmGrain(const uint8_t* data,
                                                        size_t length) noexcept;
  static std::unique_ptr<FilmGrainState> ParseFilmGrain(
      BitBuffer* bit_buffer) noexcept;
};

}  // namespace av2obu
