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

// A class for parsing out a timing info (`timing_info()`, as defined in
// Section 5.4.12 of the AV2 spec). It is carried by the content
// interpretation OBU (Section 5.15).
class Av2TimingInfoParser {
 public:
  // The parsed state of the timing info.
  struct TimingInfoState {
    TimingInfoState() = default;
    ~TimingInfoState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    TimingInfoState(const TimingInfoState&) = delete;
    TimingInfoState(TimingInfoState&&) = delete;
    TimingInfoState& operator=(const TimingInfoState&) = delete;
    TimingInfoState& operator=(TimingInfoState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t num_units_in_display_tick = 0;
    uint32_t time_scale = 0;
    uint32_t equal_picture_interval = 0;
    uint32_t num_ticks_per_picture_minus_1 = 0;
  };

  // Parse the timing info from the supplied buffer.
  static std::unique_ptr<TimingInfoState> ParseTimingInfo(
      const uint8_t* data, size_t length) noexcept;
  static std::unique_ptr<TimingInfoState> ParseTimingInfo(
      BitBuffer* bit_buffer) noexcept;
};

}  // namespace av2obu
