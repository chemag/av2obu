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

// A class for parsing out a layer configuration record OBU
// (`layer_config_record_obu()`, as defined in Section 5.8 of the AV2 spec).
class Av2LayerConfigRecordParser {
 public:
  // lcr_seq_profile_tier_level_info( i ) (Section 5.8.4)
  struct SeqProfileTierLevelInfo {
    uint32_t xlayer_id = 0;
    uint32_t lcr_seq_profile_idc = 0;
    uint32_t lcr_max_level_idx = 0;
    uint32_t lcr_tier_flag = 0;
    uint32_t lcr_max_mlayer_count = 0;
    uint32_t lsptli_reserved_2bits = 0;
  };

  // lcr_rep_info( isGlobal, xId ) (Section 5.8.7)
  struct RepInfo {
    uint32_t lcr_max_pic_width = 0;
    uint32_t lcr_max_pic_height = 0;
    uint32_t lcr_format_info_present_flag = 0;
    uint32_t lcr_cropping_window_present_flag = 0;
    uint32_t lcr_bit_depth_idc = 0;
    uint32_t lcr_chroma_format_idc = 0;
    uint32_t lcr_cropping_win_left_offset = 0;
    uint32_t lcr_cropping_win_right_offset = 0;
    uint32_t lcr_cropping_win_top_offset = 0;
    uint32_t lcr_cropping_win_bottom_offset = 0;
  };

  // lcr_xlayer_color_info( isGlobal, xId ) (Section 5.8.9)
  struct ColorInfo {
    uint32_t layer_color_description_idc = 0;
    uint32_t layer_color_primaries = 0;
    uint32_t layer_transfer_characteristics = 0;
    uint32_t layer_matrix_coefficients = 0;
    uint32_t layer_full_range_flag = 0;
  };

  // one embedded layer j of lcr_embedded_layer_info( isGlobal, xId )
  // (Section 5.8.8)
  struct EmbeddedLayer {
    uint32_t mlayer_id = 0;
    uint32_t lcr_tlayer_map = 0;
    bool atlas_segment_present = false;
    uint32_t lcr_layer_atlas_segment_id = 0;
    uint32_t lcr_priority_order = 0;
    uint32_t lcr_rendering_method = 0;
    uint32_t lcr_layer_type = 0;
    uint32_t lcr_auxiliary_type = 0;
    uint32_t lcr_view_type = 0;
    uint32_t lcr_view_id = 0;
    uint32_t lcr_dependent_layer_map = 0;
    uint32_t lcr_same_sh_max_resolution_flag = 0;
    uint32_t lcr_max_expected_width = 0;
    uint32_t lcr_max_expected_height = 0;
  };

  // lcr_xlayer_info( isGlobal, xId ) (Section 5.8.6)
  struct XlayerInfo {
#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    uint32_t is_global = 0;
    uint32_t xlayer_id = 0;
    uint32_t lcr_rep_info_present_flag = 0;
    uint32_t lcr_xlayer_purpose_present_flag = 0;
    uint32_t lcr_xlayer_color_info_present_flag = 0;
    uint32_t lcr_embedded_layer_info_present_flag = 0;
    RepInfo rep_info;
    uint32_t lcr_xlayer_purpose_id = 0;
    ColorInfo color_info;
    uint32_t lcr_mlayer_map = 0;
    std::vector<EmbeddedLayer> embedded_layers;
    bool xlayer_atlas_present = false;
    uint32_t lcr_xlayer_atlas_segment_id = 0;
    uint32_t lcr_xlayer_priority_order = 0;
    uint32_t lcr_xlayer_rendering_method = 0;
  };

  // lcr_data_size[ i ] and lcr_global_payload( n, sz ) (Section 5.8.5)
  struct GlobalPayload {
    uint32_t xlayer_id = 0;
    uint64_t lcr_data_size = 0;
    uint32_t lcr_num_dependent_xlayer_map = 0;
    XlayerInfo xlayer_info;
    size_t num_remaining_payload_bits = 0;
  };

  // The parsed state of the layer configuration record OBU.
  struct LayerConfigRecordState {
    LayerConfigRecordState() = default;
    ~LayerConfigRecordState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    LayerConfigRecordState(const LayerConfigRecordState&) = delete;
    LayerConfigRecordState(LayerConfigRecordState&&) = delete;
    LayerConfigRecordState& operator=(const LayerConfigRecordState&) = delete;
    LayerConfigRecordState& operator=(LayerConfigRecordState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // whether this is a global LCR (lcr_global_info()) or a local one
    // (lcr_local_info( obu_xlayer_id ))
    uint32_t is_global = 0;

    // lcr_global_info() (Section 5.8.1)
    uint32_t lcr_global_config_record_id = 0;
    uint32_t lcr_xlayer_map = 0;
    uint32_t lcr_aggregate_info_present_flag = 0;
    uint32_t lcr_seq_profile_tier_level_info_present_flag = 0;
    uint32_t lcr_global_payload_present_flag = 0;
    uint32_t lcr_dependent_xlayers_flag = 0;
    uint32_t lcr_global_atlas_id_present_flag = 0;
    uint32_t lcr_global_purpose_id = 0;
    uint32_t lcr_doh_constraint_flag = 0;
    uint32_t lcr_enforce_tile_alignment_flag = 0;
    uint32_t lcr_global_atlas_id = 0;
    uint32_t lcr_global_reserved_zero_5bits = 0;
    // lcr_aggregate_info() (Section 5.8.3)
    uint32_t lcr_config_idc = 0;
    uint32_t lcr_aggregate_level_idx = 0;
    uint32_t lcr_max_tier_flag = 0;
    uint32_t lcr_max_interop = 0;
    std::vector<SeqProfileTierLevelInfo> seq_profile_tier_level_info;
    std::vector<GlobalPayload> global_payloads;

    // lcr_local_info( xlayerId ) (Section 5.8.2)
    uint32_t lcr_global_id = 0;
    uint32_t lcr_local_id = 0;
    uint32_t lcr_profile_tier_level_info_present_flag = 0;
    uint32_t lcr_local_atlas_id_present_flag = 0;
    uint32_t lcr_local_atlas_id = 0;
    uint32_t lcr_local_reserved_zero_5bits = 0;
    XlayerInfo local_xlayer_info;

    // derived: LcrXLayerID[] (LcrMaxNumXLayerCount entries)
    std::vector<uint32_t> LcrXLayerID;
  };

  // Parse the layer configuration record OBU from the supplied buffer.
  static std::unique_ptr<LayerConfigRecordState> ParseLayerConfigRecord(
      const uint8_t* data, size_t length, uint32_t obu_xlayer_id) noexcept;
  static std::unique_ptr<LayerConfigRecordState> ParseLayerConfigRecord(
      BitBuffer* bit_buffer, uint32_t obu_xlayer_id) noexcept;
};

}  // namespace av2obu
