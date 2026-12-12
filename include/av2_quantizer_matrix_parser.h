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

// A class for parsing out a quantizer matrix OBU (`quantizer_matrix_obu()`,
// as defined in Section 5.13 of the AV2 spec), with its user defined
// matrices (`user_defined_qm( level, t, plane )`, Section 5.4.11).
class Av2QuantizerMatrixParser {
 public:
  // UserQm[ level ][ t ][ plane ]: an 8x8 (t = 0), 8x4 (t = 1, 8 columns
  // and 4 rows), or 4x8 (t = 2) matrix, stored as [ row ][ col ]
  using Matrix = std::array<std::array<uint32_t, 8>, 8>;

  // one user_defined_qm( level, t, plane )
  struct UserDefinedQm {
    uint32_t t = 0;
    uint32_t plane = 0;
    uint32_t qm_copy_from_previous_plane = 0;
    uint32_t qm_8x8_is_symmetric = 0;
    uint32_t qm_4x8_is_transpose_of_8x4 = 0;
    // the quant_delta values read
    std::vector<int32_t> quant_delta;
    Matrix UserQm = {};
  };

  // one level in qm_bit_map
  struct Level {
    uint32_t level = 0;
    uint32_t qm_is_default_flag = 0;
    std::vector<UserDefinedQm> user_defined_qms;
  };

  // The parsed state of the quantizer matrix OBU.
  struct QuantizerMatrixState {
    QuantizerMatrixState() = default;
    ~QuantizerMatrixState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    QuantizerMatrixState(const QuantizerMatrixState&) = delete;
    QuantizerMatrixState(QuantizerMatrixState&&) = delete;
    QuantizerMatrixState& operator=(const QuantizerMatrixState&) = delete;
    QuantizerMatrixState& operator=(QuantizerMatrixState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t qm_bit_map = 0;
    uint32_t qm_chroma_info_present_flag = 0;
    std::vector<Level> levels;
  };

  // Parse the quantizer matrix OBU from the supplied buffer.
  static std::unique_ptr<QuantizerMatrixState> ParseQuantizerMatrix(
      const uint8_t* data, size_t length) noexcept;
  static std::unique_ptr<QuantizerMatrixState> ParseQuantizerMatrix(
      BitBuffer* bit_buffer) noexcept;
};

}  // namespace av2obu
