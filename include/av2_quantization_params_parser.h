/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out the quantization params (`quantization_params()`,
// as defined in Section 5.18.6.1 of the AV2 spec), with the delta
// quantizers (`read_delta_q()`, Section 5.18.6.3).
class Av2QuantizationParamsParser {
 public:
  // The sequence and frame state that quantization_params() depends on.
  struct QuantizationParamsInput {
    uint32_t BitDepth = 8;
    uint32_t NumPlanes = 3;
    uint32_t TipFrameMode = TIP_FRAME_DISABLED;
    // sequence_transform_quant_entropy_config() (Section 5.4.8)
    uint32_t y_dc_delta_q_enabled = 0;
    uint32_t uv_dc_delta_q_enabled = 0;
    uint32_t uv_ac_delta_q_enabled = 0;
    uint32_t separate_uv_delta_q = 0;
    uint32_t equal_ac_dc_q = 0;
  };

  // The parsed state of the quantization params.
  struct QuantizationParamsState {
    QuantizationParamsState() = default;
    ~QuantizationParamsState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    QuantizationParamsState(const QuantizationParamsState&) = delete;
    QuantizationParamsState(QuantizationParamsState&&) = delete;
    QuantizationParamsState& operator=(const QuantizationParamsState&) = delete;
    QuantizationParamsState& operator=(QuantizationParamsState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // input
    QuantizationParamsInput input;
    // contents
    uint32_t base_q_idx = 0;
    // read_delta_q() for DeltaQYDc, DeltaQUDc, DeltaQUAc, DeltaQVDc, and
    // DeltaQVAc (delta_coded, and delta_q if coded)
    bool y_dc_read = false;
    uint32_t delta_coded_y_dc = 0;
    int32_t delta_q_y_dc = 0;
    uint32_t diff_uv_delta = 0;
    bool u_dc_read = false;
    uint32_t delta_coded_u_dc = 0;
    int32_t delta_q_u_dc = 0;
    bool u_ac_read = false;
    uint32_t delta_coded_u_ac = 0;
    int32_t delta_q_u_ac = 0;
    bool v_dc_read = false;
    uint32_t delta_coded_v_dc = 0;
    int32_t delta_q_v_dc = 0;
    bool v_ac_read = false;
    uint32_t delta_coded_v_ac = 0;
    int32_t delta_q_v_ac = 0;

    // derived
    int32_t DeltaQYDc = 0;
    int32_t DeltaQUDc = 0;
    int32_t DeltaQUAc = 0;
    int32_t DeltaQVDc = 0;
    int32_t DeltaQVAc = 0;
  };

  // Parse the quantization params from the supplied buffer.
  static std::unique_ptr<QuantizationParamsState> ParseQuantizationParams(
      const uint8_t* data, size_t length,
      const QuantizationParamsInput& input) noexcept;
  static std::unique_ptr<QuantizationParamsState> ParseQuantizationParams(
      BitBuffer* bit_buffer, const QuantizationParamsInput& input) noexcept;
};

}  // namespace av2obu
