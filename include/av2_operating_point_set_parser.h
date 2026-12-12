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

// A class for parsing out an operating point set OBU
// (`operating_point_set_obu()`, as defined in Section 5.10 of the AV2
// spec), with its operating points (`operating_point_payload()`, Section
// 5.11).
class Av2OperatingPointSetParser {
 public:
  // ops_seq_profile_tier_level_info( xId, opsID, i, j ) (Section 5.11.2)
  struct SeqProfileTierLevelInfo {
    uint32_t xlayer_id = 0;
    uint32_t ops_seq_profile_idc = 0;
    uint32_t ops_level_idx = 0;
    uint32_t ops_tier_flag = 0;
    uint32_t ops_mlayer_count = 0;
    uint32_t ops_ptl_reserved_2bits = 0;
  };

  // ops_mlayer_info( obuXLId, opsID, opIndex, xLId ) (Section 5.11.5)
  struct MlayerInfo {
    uint32_t xlayer_id = 0;
    uint32_t ops_mlayer_map = 0;
    // ops_tlayer_map[ j ] for each mlayer j in ops_mlayer_map
    std::vector<uint32_t> ops_tlayer_map;
  };

  // one extended layer of a global operating point (ops_xlayer_map)
  struct XlayerEntry {
    uint32_t xlayer_id = 0;
    bool ptl_present = false;
    SeqProfileTierLevelInfo ptl;
    bool mlayer_explicit_info_flag_coded = false;
    uint32_t ops_mlayer_explicit_info_flag = 0;
    bool mlayer_info_present = false;
    MlayerInfo mlayer_info;
    uint32_t ops_embedded_ops_id = 0;
    uint32_t ops_embedded_op_index = 0;
  };

  // operating_point_payload( xId, opsID, i ) (Section 5.11)
  struct OperatingPoint {
    uint64_t ops_data_size = 0;
    uint32_t ops_op_intent = 0;
    // ops_aggregate_info( opsID, i ) (Section 5.11.1)
    uint32_t ops_config_idc = 0;
    uint32_t ops_aggregate_level_idx = 0;
    uint32_t ops_max_tier_flag = 0;
    uint32_t ops_max_interop = 0;
    // ops_seq_profile_tier_level_info( xId, opsID, i, xId ) (local)
    SeqProfileTierLevelInfo ptl;
    // ops_color_info( opsID, i ) (Section 5.11.4)
    uint32_t ops_color_description_idc = 0;
    uint32_t ops_color_primaries = 0;
    uint32_t ops_transfer_characteristics = 0;
    uint32_t ops_matrix_coefficients = 0;
    uint32_t ops_full_range_flag = 0;
    uint32_t ops_decoder_model_info_for_this_op_present_flag = 0;
    // ops_decoder_model_info( opsID, i ) (Section 5.11.3)
    uint32_t ops_decoder_buffer_delay = 0;
    uint32_t ops_encoder_buffer_delay = 0;
    uint32_t ops_low_delay_mode_flag = 0;
    uint32_t ops_initial_display_delay_present_flag = 0;
    uint32_t ops_initial_display_delay_minus_1 = 0;
    // global: ops_xlayer_map, and one entry per extended layer in it
    uint32_t ops_xlayer_map = 0;
    std::vector<XlayerEntry> xlayers;
    // local: ops_mlayer_info( xId, opsID, i, xId )
    MlayerInfo mlayer_info;
    // derived: the bytes read (opsBytes)
    size_t opsBytes = 0;
  };

  // The parsed state of the operating point set OBU.
  struct OperatingPointSetState {
    OperatingPointSetState() = default;
    ~OperatingPointSetState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    OperatingPointSetState(const OperatingPointSetState&) = delete;
    OperatingPointSetState(OperatingPointSetState&&) = delete;
    OperatingPointSetState& operator=(const OperatingPointSetState&) = delete;
    OperatingPointSetState& operator=(OperatingPointSetState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // input
    uint32_t obu_xlayer_id = 0;
    // contents
    uint32_t ops_reset_flag = 0;
    uint32_t ops_id = 0;
    uint32_t ops_cnt = 0;
    uint32_t ops_priority = 0;
    uint32_t ops_intent = 0;
    uint32_t ops_intent_present_flag = 0;
    uint32_t ops_ptl_present_flag = 0;
    uint32_t ops_color_info_present_flag = 0;
    // ops_mlayer_info_idc (global) or ops_reserved_2bits (local)
    uint32_t ops_mlayer_info_idc = 0;
    std::vector<OperatingPoint> operating_points;
  };

  // Parse the operating point set OBU from the supplied buffer.
  static std::unique_ptr<OperatingPointSetState> ParseOperatingPointSet(
      const uint8_t* data, size_t length, uint32_t obu_xlayer_id) noexcept;
  static std::unique_ptr<OperatingPointSetState> ParseOperatingPointSet(
      BitBuffer* bit_buffer, uint32_t obu_xlayer_id) noexcept;
};

}  // namespace av2obu
