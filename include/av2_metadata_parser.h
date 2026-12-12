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

// A class for parsing out the metadata OBUs: the metadata short OBU
// (`metadata_short_obu( obuPayloadSize )`, Section 5.17.2 of the AV2 spec),
// and the metadata group OBU (`metadata_group_obu()`, Section 5.17.3), with
// their metadata units (`metadata_unit( metadataPayloadSize )`, Section
// 5.17.1) of every defined metadata type (Sections 5.17.4 to 5.17.13).
class Av2MetadataParser {
 public:
  // The parsed state of a metadata unit. Only the fields of its
  // metadata_type are set.
  struct MetadataUnitState {
#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    uint32_t metadata_type = 0;
    uint64_t metadataPayloadSize = 0;
    // metadata_itut_t35() (Section 5.17.4)
    uint32_t itu_t_t35_country_code = 0;
    uint32_t itu_t_t35_country_code_extension_byte = 0;
    std::vector<uint8_t> itu_t_t35_payload_bytes;
    // metadata_hdr_cll() (Section 5.17.5)
    uint32_t max_cll = 0;
    uint32_t max_fall = 0;
    // metadata_hdr_mdcv() (Section 5.17.6)
    std::array<uint32_t, 3> primary_chromaticity_x = {};
    std::array<uint32_t, 3> primary_chromaticity_y = {};
    uint32_t white_point_chromaticity_x = 0;
    uint32_t white_point_chromaticity_y = 0;
    uint32_t luminance_max = 0;
    uint32_t luminance_min = 0;
    // metadata_timecode() (Section 5.17.7)
    uint32_t counting_type = 0;
    uint32_t full_timestamp_flag = 0;
    uint32_t discontinuity_flag = 0;
    uint32_t cnt_dropped_flag = 0;
    uint32_t n_frames = 0;
    uint32_t seconds_flag = 0;
    uint32_t seconds_value = 0;
    uint32_t minutes_flag = 0;
    uint32_t minutes_value = 0;
    uint32_t hours_flag = 0;
    uint32_t hours_value = 0;
    uint32_t time_offset_length = 0;
    uint32_t time_offset_value = 0;
    // metadata_banding_hints() (Section 5.17.8)
    uint32_t coding_banding_present_flag = 0;
    uint32_t source_banding_present_flag = 0;
    uint32_t banding_hints_flag = 0;
    uint32_t three_color_components_flag = 0;
    std::vector<uint32_t> banding_in_component_present_flag;
    std::vector<uint32_t> max_band_width_minus_4;
    std::vector<uint32_t> max_band_step_minus_1;
    uint32_t band_units_information_present_flag = 0;
    uint32_t num_band_units_rows_minus_1 = 0;
    uint32_t num_band_units_cols_minus_1 = 0;
    uint32_t varying_size_band_units_flag = 0;
    uint32_t band_block_in_luma_samples = 0;
    std::vector<uint32_t> vert_size_in_band_blocks_minus_1;
    std::vector<uint32_t> horz_size_in_band_blocks_minus_1;
    std::vector<uint32_t> banding_in_band_unit_present_flag;
    // metadata_icc_profile() (Section 5.17.9)
    std::vector<uint8_t> icc_profile_data_payload_bytes;
    // metadata_scan_type() (Section 5.17.10)
    uint32_t mps_pic_struct_type = 0;
    uint32_t mps_source_scan_type_idc = 0;
    uint32_t mps_duplicate_flag = 0;
    // metadata_temporal_point_info() (Section 5.17.11)
    uint64_t frame_presentation_time = 0;
    // metadata_decoded_frame_hash() (Section 5.17.12)
    uint32_t hash_type = 0;
    uint32_t per_plane = 0;
    uint32_t has_grain = 0;
    uint32_t is_monochrome = 0;
    uint32_t reserved = 0;
    // frame_hash (or plane_hash[ i ]), 16 bytes each
    std::vector<std::vector<uint8_t>> hashes;
    // metadata_user_data_unregistered() (Section 5.17.13)
    std::vector<uint8_t> uuid_iso_iec_11578;
    std::vector<uint8_t> user_data_payload_byte;
    // the metadata_unit_remaining_bit bits (for an unknown metadata_type,
    // the whole unit)
    size_t num_remaining_bits = 0;
  };

  // The parsed state of a metadata short OBU.
  struct MetadataShortState {
    MetadataShortState() = default;
    ~MetadataShortState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    MetadataShortState(const MetadataShortState&) = delete;
    MetadataShortState(MetadataShortState&&) = delete;
    MetadataShortState& operator=(const MetadataShortState&) = delete;
    MetadataShortState& operator=(MetadataShortState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    uint32_t metadata_is_suffix = 0;
    uint32_t muh_layer_idc = 0;
    uint32_t muh_cancel_flag = 0;
    uint32_t muh_persistence_idc = 0;
    uint64_t metadata_type = 0;
    // the metadata unit (unless muh_cancel_flag), or nullptr
    std::unique_ptr<MetadataUnitState> metadata_unit;
  };

  // one metadata unit of a metadata group OBU, with its header
  struct MetadataGroupUnit {
    uint64_t metadata_type = 0;
    uint32_t muh_header_size = 0;
    uint32_t muh_cancel_flag = 0;
    uint64_t muh_payload_size = 0;
    uint32_t muh_layer_idc = 0;
    uint32_t muh_persistence_idc = 0;
    uint32_t muh_priority = 0;
    uint32_t muh_reserved_zero_2bits = 0;
    uint32_t muh_xlayer_map = 0;
    std::vector<uint32_t> muh_mlayer_map;
    std::vector<uint32_t> muh_header_extension_byte;
    std::unique_ptr<MetadataUnitState> metadata_unit;
  };

  // The parsed state of a metadata group OBU.
  struct MetadataGroupState {
    MetadataGroupState() = default;
    ~MetadataGroupState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    MetadataGroupState(const MetadataGroupState&) = delete;
    MetadataGroupState(MetadataGroupState&&) = delete;
    MetadataGroupState& operator=(const MetadataGroupState&) = delete;
    MetadataGroupState& operator=(MetadataGroupState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // input
    uint32_t obu_xlayer_id = 0;
    // contents
    uint32_t metadata_is_suffix = 0;
    uint32_t metadata_necessity_idc = 0;
    uint32_t metadata_application_id = 0;
    uint64_t metadata_unit_cnt_minus_1 = 0;
    std::vector<MetadataGroupUnit> units;
  };

  // Parse a metadata_unit( metadataPayloadSize ) of the given type.
  static std::unique_ptr<MetadataUnitState> ParseMetadataUnit(
      BitBuffer* bit_buffer, uint64_t metadata_type,
      uint64_t metadata_payload_size) noexcept;

  // Parse the metadata short OBU payload (obuPayloadSize bytes).
  static std::unique_ptr<MetadataShortState> ParseMetadataShort(
      const uint8_t* data, size_t length) noexcept;
  static std::unique_ptr<MetadataShortState> ParseMetadataShort(
      BitBuffer* bit_buffer, size_t obu_payload_size) noexcept;

  // Parse the metadata group OBU payload.
  static std::unique_ptr<MetadataGroupState> ParseMetadataGroup(
      const uint8_t* data, size_t length, uint32_t obu_xlayer_id) noexcept;
  static std::unique_ptr<MetadataGroupState> ParseMetadataGroup(
      BitBuffer* bit_buffer, uint32_t obu_xlayer_id) noexcept;
};

}  // namespace av2obu
