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

// A class for parsing out a buffer removal timing OBU
// (`buffer_removal_timing_obu()`, as defined in Section 5.12 of the AV2
// spec).
class Av2BufferRemovalTimingParser {
 public:
  // The parsed state of the buffer removal timing OBU.
  struct BufferRemovalTimingState {
    BufferRemovalTimingState() = default;
    ~BufferRemovalTimingState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    BufferRemovalTimingState(const BufferRemovalTimingState&) = delete;
    BufferRemovalTimingState(BufferRemovalTimingState&&) = delete;
    BufferRemovalTimingState& operator=(const BufferRemovalTimingState&) =
        delete;
    BufferRemovalTimingState& operator=(BufferRemovalTimingState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t br_ops_dependent_flag = 0;
    uint32_t br_ops_id = 0;
    uint32_t br_ops_cnt = 0;
    std::vector<uint32_t> br_decoder_model_present_op_flag;
    // br_time_op[ i ] (0 if not present)
    std::vector<uint32_t> br_time_op;
    uint32_t br_time = 0;
  };

  // Parse the buffer removal timing OBU from the supplied buffer.
  static std::unique_ptr<BufferRemovalTimingState> ParseBufferRemovalTiming(
      const uint8_t* data, size_t length) noexcept;
  static std::unique_ptr<BufferRemovalTimingState> ParseBufferRemovalTiming(
      BitBuffer* bit_buffer) noexcept;
};

}  // namespace av2obu
