/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_quantizer_matrix_parser.h"

#include <stdio.h>

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <memory>
#include <vector>

#include "av2_common.h"

namespace av2obu {

namespace {
using Qm = Av2QuantizerMatrixParser;

// Fundamental_Tx_Size[ t ] = { TX_8X8, TX_8X4, TX_4X8 }: the width and
// height of each
const uint32_t kQmWidth[3] = {8, 8, 4};
const uint32_t kQmHeight[3] = {8, 4, 8};

// get_scan( txSz, TX_CLASS_2D ) (Section 5.20.7.30), for the 8x8, 8x4, and
// 4x8 sizes: the raster positions (y * w + x) in scan order
std::vector<uint32_t> GetScan2D(uint32_t w, uint32_t h) {
  std::vector<uint32_t> out(size_t{w} * h);
  int32_t x = 0;
  int32_t y = 0;
  for (uint32_t c = 0; c < w * h; c++) {
    out[c] = static_cast<uint32_t>(y) * w + static_cast<uint32_t>(x);
    x += 1;
    y -= 1;
    if (y < 0 || x >= static_cast<int32_t>(w)) {
      x += 1;
      int32_t s = std::min(x, static_cast<int32_t>(h) - 1 - y);
      x -= s;
      y += s;
    }
  }
  return out;
}

// user_defined_qm( level, t, plane ) (Section 5.4.11). qms holds the
// matrices already read for this level (to copy from).
bool ParseUserDefinedQm(BitBuffer* bb, uint32_t t, uint32_t plane,
                        const std::vector<Qm::UserDefinedQm>& qms,
                        Qm::UserDefinedQm& qm) {
  qm.t = t;
  qm.plane = plane;
  uint32_t w = kQmWidth[t];
  uint32_t h = kQmHeight[t];
  auto find = [&qms](uint32_t ft, uint32_t fplane) -> const Qm::Matrix* {
    for (const auto& q : qms) {
      if (q.t == ft && q.plane == fplane) {
        return &q.UserQm;
      }
    }
    return nullptr;
  };
  if (plane > 0) {
    if (!ReadF(bb, 1, qm.qm_copy_from_previous_plane)) {
      return false;
    }
    if (qm.qm_copy_from_previous_plane) {
      const Qm::Matrix* prev = find(t, plane - 1);
      if (prev == nullptr) {
        return false;
      }
      qm.UserQm = *prev;
      return true;
    }
  }
  if (t == 0) {
    if (!ReadF(bb, 1, qm.qm_8x8_is_symmetric)) {
      return false;
    }
  } else if (t == 2) {
    if (!ReadF(bb, 1, qm.qm_4x8_is_transpose_of_8x4)) {
      return false;
    }
    if (qm.qm_4x8_is_transpose_of_8x4) {
      const Qm::Matrix* qm8x4 = find(1, plane);
      if (qm8x4 == nullptr) {
        return false;
      }
      for (uint32_t i = 0; i < h; i++) {
        for (uint32_t j = 0; j < w; j++) {
          qm.UserQm[i][j] = (*qm8x4)[j][i];
        }
      }
      return true;
    }
  }
  std::vector<uint32_t> scan = GetScan2D(w, h);
  uint32_t quant = 32;
  bool coef_repeat = false;
  for (uint32_t c = 0; c < w * h; c++) {
    uint32_t pos = scan[c];
    // get_tx_row_col( pos, txSz )
    uint32_t row = pos / w;
    uint32_t col = pos % w;
    if (t == 0 && qm.qm_8x8_is_symmetric && col > row) {
      quant = qm.UserQm[col][row];
      qm.UserQm[row][col] = quant;
    } else if (coef_repeat) {
      qm.UserQm[row][col] = quant;
    } else {
      // quant_delta  svlc()
      int32_t quant_delta;
      if (!ReadSvlc(bb, quant_delta)) {
        return false;
      }
      qm.quant_delta.push_back(quant_delta);
      uint32_t quant2 =
          static_cast<uint32_t>(static_cast<int64_t>(quant) + quant_delta) &
          255U;
      if (quant2 == 0) {
        coef_repeat = true;
      } else {
        quant = quant2;
      }
      qm.UserQm[row][col] = quant;
    }
  }
  return true;
}
}  // namespace

// Parse the quantizer matrix OBU from the supplied buffer.
std::unique_ptr<Av2QuantizerMatrixParser::QuantizerMatrixState>
Av2QuantizerMatrixParser::ParseQuantizerMatrix(const uint8_t* data,
                                               size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseQuantizerMatrix(&bit_buffer);
}

std::unique_ptr<Av2QuantizerMatrixParser::QuantizerMatrixState>
Av2QuantizerMatrixParser::ParseQuantizerMatrix(BitBuffer* bb) noexcept {
  // AV2 quantizer_matrix_obu() parser.
  // Section 5.13 ("Quantizer Matrix OBU syntax") of the AV2 spec.
  auto qmo = std::make_unique<QuantizerMatrixState>();

  // qm_bit_map  f(15)
  // qm_chroma_info_present_flag  f(1)
  if (!ReadF(bb, 15, qmo->qm_bit_map) ||
      !ReadF(bb, 1, qmo->qm_chroma_info_present_flag)) {
    return nullptr;
  }
  uint32_t num_planes = qmo->qm_chroma_info_present_flag ? 3 : 1;
  for (uint32_t level = 0; level < 15; level++) {
    if ((qmo->qm_bit_map & (1u << level)) == 0) {
      continue;
    }
    Level l;
    l.level = level;
    // qm_is_default_flag  f(1)
    if (!ReadF(bb, 1, l.qm_is_default_flag)) {
      return nullptr;
    }
    if (!l.qm_is_default_flag) {
      for (uint32_t t = 0; t < 3; t++) {
        for (uint32_t plane = 0; plane < num_planes; plane++) {
          UserDefinedQm qm;
          if (!ParseUserDefinedQm(bb, t, plane, l.user_defined_qms, qm)) {
            return nullptr;
          }
          l.user_defined_qms.push_back(qm);
        }
      }
    }
    qmo->levels.push_back(l);
  }
  return qmo;
}

#ifdef FDUMP_DEFINE
void Av2QuantizerMatrixParser::QuantizerMatrixState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "quantizer_matrix_obu {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "qm_bit_map: %" PRIu32, qm_bit_map);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "qm_chroma_info_present_flag: %" PRIu32,
          qm_chroma_info_present_flag);
  for (const auto& l : levels) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "level[%" PRIu32 "] {", l.level);
    int indent2 = indent_level_incr(indent_level);
    fdump_indent_level(outfp, indent2);
    fprintf(outfp, "qm_is_default_flag: %" PRIu32, l.qm_is_default_flag);
    for (const auto& qm : l.user_defined_qms) {
      fdump_indent_level(outfp, indent2);
      fprintf(outfp, "user_defined_qm[%" PRIu32 "][%" PRIu32 "] {", qm.t,
              qm.plane);
      if (qm.plane > 0) {
        fprintf(outfp, " qm_copy_from_previous_plane: %" PRIu32,
                qm.qm_copy_from_previous_plane);
      }
      if (qm.t == 0 && !qm.qm_copy_from_previous_plane) {
        fprintf(outfp, " qm_8x8_is_symmetric: %" PRIu32,
                qm.qm_8x8_is_symmetric);
      }
      if (qm.t == 2 && !qm.qm_copy_from_previous_plane) {
        fprintf(outfp, " qm_4x8_is_transpose_of_8x4: %" PRIu32,
                qm.qm_4x8_is_transpose_of_8x4);
      }
      fprintf(outfp, " quant_delta {");
      for (int32_t delta : qm.quant_delta) {
        fprintf(outfp, " %" PRId32, delta);
      }
      fprintf(outfp, " } }");
    }
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "}");
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
