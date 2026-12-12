/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_quantization_params_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

namespace {
// Section 5.18.6.3 ("Delta quantizer syntax"): read_delta_q().
bool ReadDeltaQ(BitBuffer* bit_buffer, uint32_t& delta_coded,
                int32_t& delta_q) noexcept {
  // delta_coded  f(1)
  if (!ReadF(bit_buffer, 1, delta_coded)) {
    return false;
  }
  if (delta_coded) {
    // delta_q  su(7)
    return ReadSu(bit_buffer, 7, delta_q);
  }
  delta_q = 0;
  return true;
}
}  // namespace

// Parse the quantization params from the supplied buffer.
std::unique_ptr<Av2QuantizationParamsParser::QuantizationParamsState>
Av2QuantizationParamsParser::ParseQuantizationParams(
    const uint8_t* data, size_t length,
    const QuantizationParamsInput& input) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseQuantizationParams(&bit_buffer, input);
}

std::unique_ptr<Av2QuantizationParamsParser::QuantizationParamsState>
Av2QuantizationParamsParser::ParseQuantizationParams(
    BitBuffer* bit_buffer, const QuantizationParamsInput& input) noexcept {
  // AV2 quantization_params() parser.
  // Section 5.18.6.1 ("Quantization params syntax") of the AV2 spec.
  auto qp = std::make_unique<QuantizationParamsState>();
  qp->input = input;

  // base_q_idx  f(BitDepth == 8 ? 8 : 9)
  if (!ReadF(bit_buffer, (input.BitDepth == 8) ? 8 : 9, qp->base_q_idx)) {
    return nullptr;
  }
  bool not_tip_output = (input.TipFrameMode != TIP_FRAME_AS_OUTPUT);
  if (not_tip_output && input.y_dc_delta_q_enabled) {
    qp->y_dc_read = true;
    if (!ReadDeltaQ(bit_buffer, qp->delta_coded_y_dc, qp->delta_q_y_dc)) {
      return nullptr;
    }
    qp->DeltaQYDc = qp->delta_q_y_dc;
  }
  if (input.NumPlanes > 1 &&
      (input.uv_ac_delta_q_enabled ||
       (not_tip_output && input.uv_dc_delta_q_enabled))) {
    if (input.separate_uv_delta_q) {
      // diff_uv_delta  f(1)
      if (!ReadF(bit_buffer, 1, qp->diff_uv_delta)) {
        return nullptr;
      }
    } else {
      qp->diff_uv_delta = 0;
    }
    if (not_tip_output && input.uv_dc_delta_q_enabled) {
      qp->u_dc_read = true;
      if (!ReadDeltaQ(bit_buffer, qp->delta_coded_u_dc, qp->delta_q_u_dc)) {
        return nullptr;
      }
      qp->DeltaQUDc = qp->delta_q_u_dc;
    }
    if (input.uv_ac_delta_q_enabled) {
      qp->u_ac_read = true;
      if (!ReadDeltaQ(bit_buffer, qp->delta_coded_u_ac, qp->delta_q_u_ac)) {
        return nullptr;
      }
      qp->DeltaQUAc = qp->delta_q_u_ac;
    }
    if (input.equal_ac_dc_q) {
      qp->DeltaQUDc = qp->DeltaQUAc;
    }
    if (qp->diff_uv_delta) {
      if (not_tip_output && input.uv_dc_delta_q_enabled) {
        qp->v_dc_read = true;
        if (!ReadDeltaQ(bit_buffer, qp->delta_coded_v_dc, qp->delta_q_v_dc)) {
          return nullptr;
        }
        qp->DeltaQVDc = qp->delta_q_v_dc;
      }
      if (input.uv_ac_delta_q_enabled) {
        qp->v_ac_read = true;
        if (!ReadDeltaQ(bit_buffer, qp->delta_coded_v_ac, qp->delta_q_v_ac)) {
          return nullptr;
        }
        qp->DeltaQVAc = qp->delta_q_v_ac;
      }
      if (input.equal_ac_dc_q) {
        qp->DeltaQVDc = qp->DeltaQVAc;
      }
    } else {
      qp->DeltaQVDc = qp->DeltaQUDc;
      qp->DeltaQVAc = qp->DeltaQUAc;
    }
  }

  return qp;
}

#ifdef FDUMP_DEFINE
namespace {
void fdump_delta_q(FILE* outfp, int indent_level, const char* name,
                   uint32_t delta_coded, int32_t delta_q) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "delta_coded_%s: %" PRIu32, name, delta_coded);
  if (delta_coded) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "delta_q_%s: %" PRId32, name, delta_q);
  }
}
}  // namespace

void Av2QuantizationParamsParser::QuantizationParamsState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "quantization_params {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "base_q_idx: %" PRIu32, base_q_idx);

  if (y_dc_read) {
    fdump_delta_q(outfp, indent_level, "y_dc", delta_coded_y_dc, delta_q_y_dc);
  }
  if (input.NumPlanes > 1 && input.separate_uv_delta_q &&
      (input.uv_ac_delta_q_enabled ||
       (input.TipFrameMode != TIP_FRAME_AS_OUTPUT &&
        input.uv_dc_delta_q_enabled))) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "diff_uv_delta: %" PRIu32, diff_uv_delta);
  }
  if (u_dc_read) {
    fdump_delta_q(outfp, indent_level, "u_dc", delta_coded_u_dc, delta_q_u_dc);
  }
  if (u_ac_read) {
    fdump_delta_q(outfp, indent_level, "u_ac", delta_coded_u_ac, delta_q_u_ac);
  }
  if (v_dc_read) {
    fdump_delta_q(outfp, indent_level, "v_dc", delta_coded_v_dc, delta_q_v_dc);
  }
  if (v_ac_read) {
    fdump_delta_q(outfp, indent_level, "v_ac", delta_coded_v_ac, delta_q_v_ac);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
