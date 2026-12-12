/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <array>
#include <memory>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

// FeatureEnabled[ i ][ j ] and FeatureData[ i ][ j ] (Section 5.4.9).
using SegFeatureArray =
    std::array<std::array<int32_t, kSegLvlMax>, kMaxSegments>;

// A class for parsing out a segment information (`seg_info( numSegments )`,
// as defined in Section 5.4.9 of the AV2 spec). It is used by the sequence
// header, the multi frame header, and the frame header.
class Av2SegInfoParser {
 public:
  // The parsed state of the segment information. It is copyable: the
  // sequence header and multi frame header values are reused by the frame
  // headers (Section 5.18.7.1).
  struct SegInfoState {
#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // input
    uint32_t num_segments = 0;
    // contents
    SegFeatureArray feature_enabled = {};
    // the coded feature_value (0 if not coded)
    SegFeatureArray feature_value = {};
    // derived: the clipped feature value (data[ i ][ j ])
    SegFeatureArray FeatureData = {};
  };

  // Parse the segment information from the supplied buffer.
  static std::unique_ptr<SegInfoState> ParseSegInfo(
      const uint8_t* data, size_t length, uint32_t num_segments) noexcept;
  static std::unique_ptr<SegInfoState> ParseSegInfo(
      BitBuffer* bit_buffer, uint32_t num_segments) noexcept;
};

}  // namespace av2obu
