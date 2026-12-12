/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_lr_params_parser.h"

#include <stdio.h>

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <memory>
#include <vector>

#include "av2_common.h"

namespace av2obu {

namespace {
// Section 5.20.2.1: Wiener_Ns_Taps_Min[ plane != 0 ][ i ] and
// Wiener_Ns_Taps_K[ plane != 0 ][ i ].
const int32_t kWienerNsTapsMin[2][kWienerNsChromaCoeffs] = {
    {-24, -24, -14, -14, -16, -16, -8, -8, -8, -8, -8, -8, -8, -8, -8, -8, -8,
     -8},
    {-24, -24, -14, -14, -16, -16, -16, -16, -16, -16, -8, -8, -8, -8, -8, -8,
     -8, -8}};
const uint32_t kWienerNsTapsK[2][kWienerNsChromaCoeffs] = {
    {6, 6, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4},
    {6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 4, 4}};

// Section 5.20.10.6: Wiener_Ns_Taps_Present[ plane != 0 ][ subset ][ j ].
const uint32_t kWienerNsTapsPresent[2][4][kWienerNsChromaCoeffs] = {
    {{1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0},
     {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0},
     {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0}},
    {{1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},
     {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}};

// Section 5.18.7.11: Encode_Num_Filter_Classes[] and
// Decode_Num_Filter_Classes[].
const uint32_t kEncodeNumFilterClasses[17] = {0, 0, 1, 2, 3, 0, 4, 0, 5,
                                              0, 0, 0, 6, 0, 0, 0, 7};
const uint32_t kDecodeNumFilterClasses[8] = {1, 2, 3, 4, 6, 8, 12, 16};

// Section 5.20.10.6: Shuffled_Index[], and the first 12 coefficients of
// Pc_Wiener_Filters[ 0 ][ filt ][ j ] (the only ones that
// get_translated_pc_wiener() uses).
const uint32_t kShuffledIndex[kNumPcWienerFilters] = {
    16, 7,  58, 21, 12, 61, 26, 38, 18, 30, 50, 45, 23, 49, 43, 62,
    42, 54, 27, 36, 17, 44, 32, 34, 4,  24, 52, 31, 37, 11, 33, 19,
    35, 6,  22, 53, 63, 25, 41, 47, 1,  59, 0,  28, 40, 55, 48, 8,
    5,  51, 9,  46, 56, 60, 15, 2,  13, 14, 57, 29, 3,  20, 39, 10};
const int32_t kPcWienerFilters0[kNumPcWienerFilters][12] = {
    {73, 127, -20, -30, -38, -29, 10, 7, -1, -3, 1, 7},
    {-1, 3, 1, -1, -2, -1, 0, 0, 1, 0, 0, 0},
    {12, 14, -5, -6, -6, 2, 1, -1, 2, -1, 1, 1},
    {43, 23, -7, -6, -12, -7, -2, -3, 3, 2, 2, 1},
    {5, 12, -1, -2, -4, 19, 1, -5, -1, -7, 1, 2},
    {8, 8, -3, -3, -2, -4, 0, 2, 0, 0, 0, 1},
    {5, 7, -2, -3, -2, -3, 1, 1, 0, 0, 0, 1},
    {16, 16, -7, -6, 11, -6, -3, 1, -3, 2, 2, 1},
    {18, 50, -3, -14, 3, -18, -2, 5, -4, 1, 0, 4},
    {16, 4, -6, -1, -1, -6, 0, 1, 0, 2, 1, 0},
    {-7, 11, 7, -3, -2, 11, 0, -5, 0, -3, -1, 1},
    {21, 26, -6, -8, -10, 7, 1, -4, 1, -3, 2, 2},
    {5, 7, -2, -4, -3, -1, 1, 0, 1, 0, 0, 1},
    {14, 15, -6, -5, -4, -4, 1, 1, 0, 0, 1, 1},
    {9, 10, -4, -4, -6, 0, 1, 0, 2, -1, 1, 1},
    {25, 17, -6, -4, -12, -9, 1, 0, 3, 2, 1, 0},
    {13, 13, -4, -5, 3, -7, -2, 1, -1, 2, 1, 1},
    {4, 7, -1, -3, -5, -4, 1, 1, 2, 1, 0, 0},
    {8, 33, 0, -13, -10, 1, 2, -2, 2, -1, 0, 3},
    {-2, -1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {11, 11, -5, -5, -4, -5, 1, 1, 1, 1, 1, 1},
    {-2, 17, 4, -3, 7, -6, -3, 2, -3, 0, -1, 1},
    {30, 15, -7, 0, -5, -13, 0, 1, -1, 2, 1, 0},
    {33, 26, -8, -4, 7, -12, -4, 0, -5, 0, 2, 2},
    {8, 10, -4, -5, -4, -4, 1, 1, 1, 1, 1, 1},
    {23, 24, -8, -8, -1, -9, -1, 1, -1, 1, 2, 2},
    {18, 39, -5, -10, -11, -9, 5, 3, -2, -1, -1, 3},
    {7, 15, -3, -6, -5, -5, 2, 2, 0, 0, 0, 2},
    {12, 9, -5, -3, -8, -5, 2, 1, 2, 1, 1, 0},
    {11, 8, -4, -1, -5, -6, 1, 1, 0, 1, 1, 0},
    {3, 3, 0, 1, -2, 13, 0, -4, -1, -4, 1, 1},
    {4, 3, 2, 2, -4, 26, 0, -6, 1, -6, 0, 0},
    {13, 16, -7, -5, 15, -3, -3, 2, -6, 1, 1, 1},
    {32, 20, 1, 9, 16, 15, -7, -7, -7, -7, -2, -2},
    {16, 18, -6, -7, -9, -9, 2, 2, 2, 2, 1, 1},
    {10, 11, -3, -3, -7, 8, 1, -3, 2, -4, 1, 1},
    {36, -1, -12, 4, 17, 19, -10, -11, -5, -6, 8, 1},
    {36, 12, -12, -3, -11, 5, 1, -1, 3, -3, 2, 1},
    {1, 1, 0, -1, -2, -3, 0, 1, 1, 1, 0, 0},
    {11, 11, -5, -5, -1, -4, 0, 1, 0, 1, 1, 1},
    {5, 7, -3, -4, -3, -1, 1, 0, 1, 0, 1, 1},
    {8, 14, -3, -4, -4, -8, 1, 3, 0, 1, 0, 1},
    {28, 42, -9, -13, -13, -19, 3, 6, 1, 2, 0, 3},
    {1, 1, 0, -1, -3, -2, 1, 0, 1, 1, 0, 0},
    {17, 17, -5, -1, 2, 5, -1, -2, -3, -4, 1, 1},
    {8, 12, -1, -4, 3, -5, -2, -1, -2, 2, 1, 1},
    {4, 8, -2, -2, -5, -3, 2, 1, 1, 0, 0, 0},
    {-3, 6, 2, -2, 1, -2, 0, 1, -1, 0, -1, 1},
    {5, 6, -1, -2, -4, 4, 0, -2, 1, -2, 1, 1},
    {14, 12, -4, -5, -8, -7, 1, 0, 3, 3, 1, 0},
    {17, 18, -7, -8, -8, -3, 1, 0, 2, 0, 2, 2},
    {41, 18, -14, -3, -5, -14, 1, 1, -1, 4, 3, 0},
    {17, 0, -4, 2, 15, -5, -5, 0, -5, 2, 1, 0},
    {16, 14, -6, -5, -2, -8, 0, 2, -1, 1, 1, 2},
    {39, 2, -10, 8, 17, 20, -10, -9, -7, -9, 6, 1},
    {18, 7, -4, 1, -10, 2, 1, -2, 2, -2, 1, 0},
    {49, 64, -13, -20, -31, -27, 6, 5, 6, 4, 1, 3},
    {24, 22, -7, -5, 24, -6, -5, -2, -6, 0, 2, 2},
    {28, 0, -9, 9, -10, 14, 2, -1, -1, -8, 2, 0},
    {2, 2, -1, -1, -2, -1, 1, 0, 1, 0, 0, 0},
    {-5, 11, 6, -3, 16, -3, -6, 1, -3, 0, -1, 1},
    {41, 32, -9, 3, -6, 12, -1, -5, -6, -9, 2, 1},
    {5, 4, -2, -1, -4, -4, 1, 1, 1, 1, 0, 0},
    {25, 25, -8, -8, -7, -5, 1, 0, 0, 0, 1, 2},
};

// get_translated_pc_wiener( m, j ) (Section 5.20.10.6)
int32_t GetTranslatedPcWiener(uint32_t m, uint32_t j) {
  if (j >= 12 || m >= kNumPcWienerFilters) {
    return 0;
  }
  uint32_t filt = kShuffledIndex[m];
  int32_t coeff = Round2Signed(kPcWienerFilters0[filt][j],
                               kPcWienerPrecBits - kWienerNsPrecBits);
  int32_t min = kWienerNsTapsMin[0][j];
  int32_t max = min + static_cast<int32_t>(1U << kWienerNsTapsK[0][j]) - 1;
  return Clip3(min, max, coeff);
}

// predict_group( counts ) (Section 5.20.10.6)
uint32_t PredictGroup(const uint32_t counts[3]) {
  uint32_t pred = 0;
  for (uint32_t i = 1; i <= 2; i++) {
    if (counts[i] > counts[pred]) {
      pred = i;
    }
  }
  return pred;
}

// search_frame_filters( plane, target ) (Section 5.20.10.6)
struct SearchResult {
  uint32_t num_classes = 0;
  uint32_t num_ref_filters = 0;
  const Av2LrParamsParser::LrRefState* match_ref = nullptr;
  uint32_t match_cls = 0;
  uint32_t match_plane = 0;
};

SearchResult SearchFrameFilters(const Av2LrParamsParser::LrParamsInput& input,
                                uint32_t num_filter_classes, uint32_t plane,
                                int64_t target) {
  SearchResult result;
  uint32_t nopcw = input.lr_tools_disable[0][RESTORE_PC_WIENER];
  uint32_t min_pc_wiener = (plane > 0 || nopcw) ? 0 : 16;
  result.num_classes = (plane == 0) ? num_filter_classes : 1;
  int64_t max_ref_filters = static_cast<int64_t>(nopcw ? 16 : 64) -
                            result.num_classes - min_pc_wiener;
  uint32_t num_check_planes = (plane > 0) ? 2 : 1;
  result.match_plane = plane;
  for (uint32_t ref = 0; ref < input.NumTotalRefs && ref < input.refs.size();
       ref++) {
    if (input.FrameType == SWITCH_FRAME || input.ref_restricted[ref]) {
      continue;
    }
    const auto* ref_state = input.refs[ref];
    if (ref_state == nullptr) {
      continue;
    }
    for (uint32_t check = 0; check < num_check_planes; check++) {
      uint32_t check_plane = (check == 0) ? plane : ((plane == 1) ? 2u : 1u);
      if (!ref_state->frame_filters_on[check_plane]) {
        continue;
      }
      uint32_t num_ref_classes = (plane == 0) ? ref_state->NumFilterClasses : 1;
      for (uint32_t i = 0; i < num_ref_classes; i++) {
        if (static_cast<int64_t>(result.num_ref_filters) < max_ref_filters) {
          if (result.num_ref_filters + result.num_classes == target) {
            result.match_ref = ref_state;
            result.match_cls = i;
            result.match_plane = check_plane;
          }
          result.num_ref_filters += 1;
        }
      }
    }
  }
  return result;
}

// read_wienerns_filter( plane, 0, 0, 1 ) (Section 5.20.10.6), with
// frame_filters_on[ plane ] equal to 1. Writes FrameLrWienerNs[ plane ].
std::unique_ptr<Av2LrParamsParser::WienerNsFilterState> ReadFrameWienerNsFilter(
    BitBuffer* bit_buffer, const Av2LrParamsParser::LrParamsInput& input,
    uint32_t plane, uint32_t num_filter_classes,
    WienerNsArray& frame_lr_wiener_ns) {
  auto filter = std::make_unique<Av2LrParamsParser::WienerNsFilterState>();
  SearchResult search =
      SearchFrameFilters(input, num_filter_classes, plane, -1);
  uint32_t num_classes = search.num_classes;
  uint32_t num_ref_filters = search.num_ref_filters;
  if (num_classes == 0 || num_classes > kWienerNsClasses) {
    return nullptr;
  }
  filter->num_classes = num_classes;
  uint32_t nopcw = input.lr_tools_disable[0][RESTORE_PC_WIENER];
  uint32_t group_counts[3];
  group_counts[0] = num_classes;
  group_counts[1] = num_ref_filters;
  if (plane > 0 || nopcw || num_classes + num_ref_filters > 64) {
    group_counts[2] = 0;
  } else {
    group_counts[2] = 64 - num_classes - num_ref_filters;
  }
  uint32_t group_hits[3] = {0, 0, 0};
  uint32_t group_base[3];
  group_base[0] = 0;
  for (uint32_t i = 1; i < 3; i++) {
    group_base[i] = group_base[i - 1] + group_counts[i - 1];
  }
  for (uint32_t c = 0; c < num_classes; c++) {
    group_counts[0] = c + 1;
    uint32_t pred_group;
    if (c == 0) {
      pred_group = (group_counts[1] > 2) ? 1 : PredictGroup(group_counts);
    } else {
      pred_group = PredictGroup(group_hits);
    }
    uint32_t num_zeros = 0;
    uint32_t alt_group = 0;
    for (uint32_t i = 0; i < 3; i++) {
      if (i != pred_group) {
        if (group_counts[i] == 0) {
          num_zeros += 1;
        } else {
          alt_group = i;
        }
      }
    }
    uint32_t use_alt_group = 0;
    uint32_t use_alt_group_coded = 0;
    if (num_zeros != 2) {
      use_alt_group_coded = 1;
      // use_alt_group  f(1)
      if (!ReadF(bit_buffer, 1, use_alt_group)) {
        return nullptr;
      }
    }
    uint32_t group;
    uint32_t group_bit = 0;
    uint32_t group_bit_coded = 0;
    if (use_alt_group) {
      if (num_zeros == 1) {
        group = alt_group;
      } else {
        group_bit_coded = 1;
        // group_bit  f(1)
        if (!ReadF(bit_buffer, 1, group_bit)) {
          return nullptr;
        }
        group = (pred_group <= group_bit) ? group_bit + 1 : group_bit;
      }
    } else {
      group = pred_group;
    }
    // group_bit is 1 bit and pred_group at most 2, so group is at most 2:
    // say so, rather than leave the index into group_counts to the reader
    // (and to the static analyzer, which cannot see the 1 bit read)
    if (group >= 3) {
      return nullptr;
    }
    uint32_t n = group_counts[group];
    int32_t ref = static_cast<int32_t>(group_base[group] + (n >> 1U));
    uint32_t match_index;
    if (n == 0) {
      return nullptr;
    } else if (n == 1) {
      match_index = group_base[group];
    } else {
      int32_t value;
      if (!DecodeSignedSubexpWithRef(
              bit_buffer, static_cast<int32_t>(group_base[group]),
              static_cast<int32_t>(group_base[group] + n), ref, 4, value)) {
        return nullptr;
      }
      match_index = static_cast<uint32_t>(value);
    }
    group_hits[group]++;
    filter->use_alt_group_coded.push_back(use_alt_group_coded);
    filter->use_alt_group.push_back(use_alt_group);
    filter->group_bit_coded.push_back(group_bit_coded);
    filter->group_bit.push_back(group_bit);
    filter->match_indices.push_back(match_index);
  }
  for (uint32_t c = 0; c < num_classes; c++) {
    // merged_param  f(1)
    uint32_t merged_param;
    if (!ReadF(bit_buffer, 1, merged_param)) {
      return nullptr;
    }
    filter->merged_param.push_back(merged_param);
  }
  uint32_t n_coeffs = (plane > 0) ? kWienerNsChromaCoeffs : kWienerNsLumaCoeffs;
  uint32_t p = (plane != 0) ? 1 : 0;
  for (uint32_t c = 0; c < num_classes; c++) {
    // fill_first_slot_of_bank_with_filter_match( c, plane, m ): the
    // reference filter
    uint32_t m = filter->match_indices[c];
    SearchResult match = SearchFrameFilters(input, num_filter_classes, plane,
                                            static_cast<int64_t>(m));
    std::array<int32_t, kWienerNsChromaCoeffs> ref_filter = {};
    for (uint32_t j = 0; j < n_coeffs; j++) {
      int32_t v;
      if (m == 0) {
        v = 0;
      } else if (m < match.num_classes) {
        v = frame_lr_wiener_ns[plane][m - 1][j];
      } else if (m < match.num_classes + match.num_ref_filters) {
        if (match.match_ref == nullptr || match.match_cls >= kWienerNsClasses) {
          return nullptr;
        }
        v = match.match_ref
                ->FrameLrWienerNs[match.match_plane][match.match_cls][j];
      } else {
        v = GetTranslatedPcWiener(
            m - num_filter_classes - match.num_ref_filters, j);
      }
      ref_filter[j] = v;
    }
    uint32_t subset = 0;
    uint32_t uv_sym = 0;
    std::vector<int32_t> coefficients;
    if (!filter->merged_param[c]) {
      uint32_t num_subsets = (plane == 0) ? 4 : 3;
      for (subset = 0; subset < num_subsets - 1; subset++) {
        // wiener_ns_length  f(1)
        uint32_t wiener_ns_length;
        if (!ReadF(bit_buffer, 1, wiener_ns_length)) {
          return nullptr;
        }
        if (wiener_ns_length == 0) {
          break;
        }
      }
      if (plane > 0 && subset > 0) {
        // wiener_ns_uv_sym  f(1)
        if (!ReadF(bit_buffer, 1, uv_sym)) {
          return nullptr;
        }
      }
    }
    for (uint32_t j = 0; j < n_coeffs; j++) {
      int32_t min = kWienerNsTapsMin[p][j];
      uint32_t k = kWienerNsTapsK[p][j];
      int32_t v = ref_filter[j];
      if (!filter->merged_param[c]) {
        if (kWienerNsTapsPresent[p][subset][j]) {
          // decode_signed_subexp_with_ref( min, min + (1 << k), v, k - 3 )
          if (!DecodeSignedSubexpWithRef(bit_buffer, min,
                                         min + static_cast<int32_t>(1U << k), v,
                                         k - 3, v)) {
            return nullptr;
          }
          coefficients.push_back(v);
        } else {
          v = 0;
        }
      }
      frame_lr_wiener_ns[plane][c][j] = v;
      if (!filter->merged_param[c] && plane > 0 && j >= kWienerNsShortCoeffs &&
          uv_sym && j + 1 < n_coeffs) {
        frame_lr_wiener_ns[plane][c][j + 1] = v;
        j++;
      }
    }
    filter->subset.push_back(subset);
    filter->wiener_ns_uv_sym.push_back(uv_sym);
    filter->coefficients.push_back(coefficients);
  }
  return filter;
}
}  // namespace

// Parse the loop restoration params from the supplied buffer.
std::unique_ptr<Av2LrParamsParser::LrParamsState>
Av2LrParamsParser::ParseLrParams(const uint8_t* data, size_t length,
                                 const LrParamsInput& input) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseLrParams(&bit_buffer, input);
}

std::unique_ptr<Av2LrParamsParser::LrParamsState>
Av2LrParamsParser::ParseLrParams(BitBuffer* bit_buffer,
                                 const LrParamsInput& input) noexcept {
  // AV2 lr_params() parser.
  // Section 5.18.7.11 ("Loop restoration params syntax") of the AV2 spec.
  auto lr = std::make_unique<LrParamsState>();
  lr->num_planes = input.NumPlanes;
  if (input.NumPlanes > kMaxNumPlanes ||
      input.refs.size() != input.ref_restricted.size()) {
    return nullptr;
  }
  if (input.CodedLossless || !input.enable_restoration) {
    lr->FrameRestorationType.fill(RESTORE_NONE);
    lr->UsesLr = 0;
    lr->frame_filters_on.fill(0);
    return lr;
  }
  lr->read = true;
  uint32_t uses_luma_lr = 0;
  uint32_t uses_chroma_lr = 0;
  for (uint32_t plane = 0; plane < input.NumPlanes; plane++) {
    uint32_t index_to_tool[RESTORE_SWITCHABLE_TYPES + 1];
    uint32_t tools_count = 1;
    index_to_tool[0] = RESTORE_NONE;
    for (uint32_t i = 1; i < RESTORE_SWITCHABLE_TYPES; i++) {
      if (!input.lr_tools_disable[plane > 0][i]) {
        index_to_tool[tools_count] = i;
        tools_count += 1;
      }
    }
    index_to_tool[tools_count] = RESTORE_SWITCHABLE;
    uint32_t allow_switchable = (tools_count > 2) ? 1 : 0;
    // tool_index  ns(toolsCount + allowSwitchable)
    if (!ReadNs(bit_buffer, tools_count + allow_switchable,
                lr->tool_index[plane])) {
      return nullptr;
    }
    lr->FrameRestorationType[plane] = index_to_tool[lr->tool_index[plane]];
    if (lr->FrameRestorationType[plane] != RESTORE_NONE) {
      if (plane == 0) {
        uses_luma_lr = 1;
      } else {
        uses_chroma_lr = 1;
      }
    }
    uint32_t r = lr->FrameRestorationType[plane];
    if (plane == 0) {
      lr->NumFilterClasses = 1;
    }
    lr->frame_filters_on[plane] = 0;
    lr->temporal_pred_flag[plane] = 0;
    if (r == RESTORE_WIENER_NONSEP || r == RESTORE_SWITCHABLE) {
      lr->frame_filters_on_coded[plane] = 1;
      // frame_filters_on[ plane ]  f(1)
      if (!ReadF(bit_buffer, 1, lr->frame_filters_on[plane])) {
        return nullptr;
      }
      if (lr->frame_filters_on[plane]) {
        uint32_t num_ref_frames =
            (input.FrameIsIntra || input.FrameType == SWITCH_FRAME)
                ? 0
                : input.NumTotalRefs;
        if (num_ref_frames > 0) {
          lr->temporal_pred_flag_coded[plane] = 1;
          // temporal_pred_flag[ plane ]  f(1)
          if (!ReadF(bit_buffer, 1, lr->temporal_pred_flag[plane])) {
            return nullptr;
          }
        }
        if (lr->temporal_pred_flag[plane] && num_ref_frames > 1) {
          lr->rst_ref_pic_idx_coded[plane] = 1;
          // rst_ref_pic_idx  f(CeilLog2(numRefFrames))
          if (!ReadF(bit_buffer, CeilLog2(num_ref_frames),
                     lr->rst_ref_pic_idx[plane])) {
            return nullptr;
          }
        } else {
          lr->rst_ref_pic_idx[plane] = 0;
        }
        if (lr->temporal_pred_flag[plane]) {
          uint32_t idx = lr->rst_ref_pic_idx[plane];
          // Section 6.17.7: "rst_ref_pic_idx is less than numRefFrames",
          // and "RefFrameFiltersOn[ refIdx ][ refPlane ] is equal to 1"
          if (idx >= num_ref_frames || idx >= input.refs.size() ||
              input.refs[idx] == nullptr) {
            return nullptr;
          }
          const auto& ref_state = *input.refs[idx];
          uint32_t ref_plane = plane;
          if (plane > 0 && !ref_state.frame_filters_on[plane]) {
            ref_plane = (plane == 1) ? 2 : 1;
          }
          if (!ref_state.frame_filters_on[ref_plane]) {
#ifdef FPRINT_ERRORS
            fprintf(stderr, "invalid rst_ref_pic_idx: no frame filters\n");
#endif  // FPRINT_ERRORS
            return nullptr;
          }
          if (plane == 0) {
            lr->NumFilterClasses = ref_state.NumFilterClasses;
          }
          lr->FrameLrWienerNs[plane] = ref_state.FrameLrWienerNs[ref_plane];
        }
      }
      if (plane == 0 && lr->frame_filters_on[0]) {
        if (lr->temporal_pred_flag[plane]) {
          if (lr->NumFilterClasses > 16) {
            return nullptr;
          }
          lr->num_filter_classes_idx =
              kEncodeNumFilterClasses[lr->NumFilterClasses];
        } else {
          lr->num_filter_classes_idx_coded = 1;
          // num_filter_classes_idx  f(3)
          if (!ReadF(bit_buffer, 3, lr->num_filter_classes_idx)) {
            return nullptr;
          }
          lr->NumFilterClasses =
              kDecodeNumFilterClasses[lr->num_filter_classes_idx];
        }
      }
    }
  }
  lr->UsesLr = uses_luma_lr || uses_chroma_lr;
  uint32_t max_sub = std::max(input.SubsamplingX, input.SubsamplingY);
  lr->LoopRestorationSize[0] = kRestorationTileSizeMax >> 3U;
  lr->LoopRestorationSize[1] = kRestorationTileSizeMax >> (3 + max_sub);
  if (uses_luma_lr) {
    uint32_t shift;
    lr->lr_luma_use_half_size_coded = 1;
    // lr_luma_use_half_size  f(1)
    if (!ReadF(bit_buffer, 1, lr->lr_luma_use_half_size)) {
      return nullptr;
    }
    if (lr->lr_luma_use_half_size) {
      shift = 1;
    } else if (input.SbSize == BLOCK_256X256) {
      shift = 0;
    } else {
      lr->lr_luma_use_max_size_coded = 1;
      // lr_luma_use_max_size  f(1)
      if (!ReadF(bit_buffer, 1, lr->lr_luma_use_max_size)) {
        return nullptr;
      }
      if (lr->lr_luma_use_max_size) {
        shift = 0;
      } else if (input.SbSize == BLOCK_128X128) {
        shift = 2;
      } else {
        lr->lr_luma_use_quarter_size_coded = 1;
        // lr_luma_use_quarter_size  f(1)
        if (!ReadF(bit_buffer, 1, lr->lr_luma_use_quarter_size)) {
          return nullptr;
        }
        shift = lr->lr_luma_use_quarter_size ? 2 : 3;
      }
    }
    lr->LoopRestorationSize[0] = kRestorationTileSizeMax >> shift;
  }
  if (uses_chroma_lr) {
    uint32_t shift;
    lr->LoopRestorationSize[1] = kRestorationTileSizeMax >> max_sub;
    lr->lr_chroma_use_half_size_coded = 1;
    // lr_chroma_use_half_size  f(1)
    if (!ReadF(bit_buffer, 1, lr->lr_chroma_use_half_size)) {
      return nullptr;
    }
    if (lr->lr_chroma_use_half_size) {
      shift = 1;
    } else if (input.SbSize == BLOCK_256X256) {
      shift = 0;
    } else {
      lr->lr_chroma_use_max_size_coded = 1;
      // lr_chroma_use_max_size  f(1)
      if (!ReadF(bit_buffer, 1, lr->lr_chroma_use_max_size)) {
        return nullptr;
      }
      if (lr->lr_chroma_use_max_size) {
        shift = 0;
      } else if (input.SbSize == BLOCK_128X128) {
        shift = 2;
      } else {
        lr->lr_chroma_use_quarter_size_coded = 1;
        // lr_chroma_use_quarter_size  f(1)
        if (!ReadF(bit_buffer, 1, lr->lr_chroma_use_quarter_size)) {
          return nullptr;
        }
        shift = lr->lr_chroma_use_quarter_size ? 2 : 3;
      }
    }
    lr->LoopRestorationSize[1] = lr->LoopRestorationSize[1] >> shift;
  }
  lr->LoopRestorationSize[2] = lr->LoopRestorationSize[1];
  for (uint32_t plane = 0; plane < input.NumPlanes; plane++) {
    if (lr->frame_filters_on[plane] && !lr->temporal_pred_flag[plane]) {
      // read_wienerns_filter( plane, 0, 0, 1 )
      lr->wienerns_filter[plane] = ReadFrameWienerNsFilter(
          bit_buffer, input, plane, lr->NumFilterClasses, lr->FrameLrWienerNs);
      if (lr->wienerns_filter[plane] == nullptr) {
        return nullptr;
      }
    }
  }

  return lr;
}

#ifdef FDUMP_DEFINE
void Av2LrParamsParser::LrParamsState::fdump(FILE* outfp,
                                             int indent_level) const {
  fprintf(outfp, "lr_params {");
  indent_level = indent_level_incr(indent_level);

  if (read) {
    for (uint32_t plane = 0; plane < num_planes; plane++) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "tool_index[%" PRIu32 "]: %" PRIu32, plane,
              tool_index[plane]);
      if (frame_filters_on_coded[plane]) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "frame_filters_on[%" PRIu32 "]: %" PRIu32, plane,
                frame_filters_on[plane]);
      }
      if (temporal_pred_flag_coded[plane]) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "temporal_pred_flag[%" PRIu32 "]: %" PRIu32, plane,
                temporal_pred_flag[plane]);
      }
      if (rst_ref_pic_idx_coded[plane]) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "rst_ref_pic_idx[%" PRIu32 "]: %" PRIu32, plane,
                rst_ref_pic_idx[plane]);
      }
      if (plane == 0 && num_filter_classes_idx_coded) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "num_filter_classes_idx: %" PRIu32,
                num_filter_classes_idx);
      }
    }
#define FDUMP_CODED(field)                      \
  if (field##_coded) {                          \
    fdump_indent_level(outfp, indent_level);    \
    fprintf(outfp, #field ": %" PRIu32, field); \
  }
    FDUMP_CODED(lr_luma_use_half_size)
    FDUMP_CODED(lr_luma_use_max_size)
    FDUMP_CODED(lr_luma_use_quarter_size)
    FDUMP_CODED(lr_chroma_use_half_size)
    FDUMP_CODED(lr_chroma_use_max_size)
    FDUMP_CODED(lr_chroma_use_quarter_size)
#undef FDUMP_CODED
    for (uint32_t plane = 0; plane < num_planes; plane++) {
      const auto& filter = wienerns_filter[plane];
      if (filter == nullptr) {
        continue;
      }
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "wienerns_filter[%" PRIu32 "] {", plane);
      int indent2 = indent_level_incr(indent_level);
      fdump_uint32_vector(outfp, indent2, "match_indices",
                          filter->match_indices);
      fdump_uint32_vector(outfp, indent2, "merged_param", filter->merged_param);
      fdump_uint32_vector(outfp, indent2, "subset", filter->subset);
      if (plane > 0) {
        fdump_uint32_vector(outfp, indent2, "wiener_ns_uv_sym",
                            filter->wiener_ns_uv_sym);
      }
      for (uint32_t c = 0; c < filter->num_classes; c++) {
        fdump_indent_level(outfp, indent2);
        fprintf(outfp, "FrameLrWienerNs[%" PRIu32 "] {", c);
        uint32_t n = (plane > 0) ? kWienerNsChromaCoeffs : kWienerNsLumaCoeffs;
        for (uint32_t j = 0; j < n; j++) {
          fprintf(outfp, " %" PRId32, FrameLrWienerNs[plane][c][j]);
        }
        fprintf(outfp, " }");
      }
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "}");
    }
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
