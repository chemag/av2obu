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

// A class for parsing out a multistream decoder operation OBU
// (`multistream_decoder_operation_obu()`, as defined in Section 5.6 of the
// AV2 spec).
class Av2MultistreamDecoderOperationParser {
 public:
  // one sub-stream
  struct SubStream {
    uint32_t sub_xlayer_id = 0;
    uint32_t sub_stream_max_profile = 0;
    uint32_t sub_stream_max_level = 0;
    uint32_t sub_stream_max_tier = 0;
  };

  // The parsed state of the MSDO OBU.
  struct MultistreamDecoderOperationState {
    MultistreamDecoderOperationState() = default;
    ~MultistreamDecoderOperationState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    MultistreamDecoderOperationState(const MultistreamDecoderOperationState&) =
        delete;
    MultistreamDecoderOperationState(MultistreamDecoderOperationState&&) =
        delete;
    MultistreamDecoderOperationState& operator=(
        const MultistreamDecoderOperationState&) = delete;
    MultistreamDecoderOperationState& operator=(
        MultistreamDecoderOperationState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t num_streams_minus_2 = 0;
    uint32_t multistream_profile_idc = 0;
    uint32_t multistream_level_idx = 0;
    uint32_t multistream_tier = 0;
    uint32_t multistream_even_allocation_flag = 0;
    uint32_t multistream_large_picture_idc = 0;
    std::vector<SubStream> sub_streams;
    uint32_t multistream_doh_constraint_flag = 0;
  };

  // Parse the MSDO OBU from the supplied buffer.
  static std::unique_ptr<MultistreamDecoderOperationState>
  ParseMultistreamDecoderOperation(const uint8_t* data, size_t length) noexcept;
  static std::unique_ptr<MultistreamDecoderOperationState>
  ParseMultistreamDecoderOperation(BitBuffer* bit_buffer) noexcept;
};

}  // namespace av2obu
