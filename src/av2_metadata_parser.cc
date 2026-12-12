/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_metadata_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>
#include <vector>

#include "av2_common.h"

namespace av2obu {

namespace {
// Section 6.16.3: muh_layer_idc LAYER_VALUES
const uint32_t kLayerValues = 3;

// read num_bytes bytes, one f(8) each
bool ReadBytes(BitBuffer* bb, uint64_t num_bytes, std::vector<uint8_t>& out) {
  if (num_bytes > bb->RemainingBitCount() / 8) {
    return false;
  }
  for (uint64_t i = 0; i < num_bytes; i++) {
    uint32_t byte;
    if (!ReadF(bb, 8, byte)) {
      return false;
    }
    out.push_back(static_cast<uint8_t>(byte));
  }
  return true;
}

bool ParseTimecode(BitBuffer* bb, Av2MetadataParser::MetadataUnitState& mu) {
  // metadata_timecode() (Section 5.17.7)
  if (!ReadF(bb, 5, mu.counting_type) ||
      !ReadF(bb, 1, mu.full_timestamp_flag) ||
      !ReadF(bb, 1, mu.discontinuity_flag) ||
      !ReadF(bb, 1, mu.cnt_dropped_flag) || !ReadF(bb, 9, mu.n_frames)) {
    return false;
  }
  if (mu.full_timestamp_flag) {
    if (!ReadF(bb, 6, mu.seconds_value) || !ReadF(bb, 6, mu.minutes_value) ||
        !ReadF(bb, 5, mu.hours_value)) {
      return false;
    }
  } else {
    if (!ReadF(bb, 1, mu.seconds_flag)) {
      return false;
    }
    if (mu.seconds_flag) {
      if (!ReadF(bb, 6, mu.seconds_value) || !ReadF(bb, 1, mu.minutes_flag)) {
        return false;
      }
      if (mu.minutes_flag) {
        if (!ReadF(bb, 6, mu.minutes_value) || !ReadF(bb, 1, mu.hours_flag)) {
          return false;
        }
        if (mu.hours_flag && !ReadF(bb, 5, mu.hours_value)) {
          return false;
        }
      }
    }
  }
  if (!ReadF(bb, 5, mu.time_offset_length)) {
    return false;
  }
  if (mu.time_offset_length > 0) {
    if (!ReadF(bb, mu.time_offset_length, mu.time_offset_value)) {
      return false;
    }
  }
  return true;
}

bool ParseBandingHints(BitBuffer* bb,
                       Av2MetadataParser::MetadataUnitState& mu) {
  // metadata_banding_hints() (Section 5.17.8)
  if (!ReadF(bb, 1, mu.coding_banding_present_flag) ||
      !ReadF(bb, 1, mu.source_banding_present_flag)) {
    return false;
  }
  if (!mu.coding_banding_present_flag) {
    return true;
  }
  if (!ReadF(bb, 1, mu.banding_hints_flag)) {
    return false;
  }
  if (!mu.banding_hints_flag) {
    return true;
  }
  if (!ReadF(bb, 1, mu.three_color_components_flag)) {
    return false;
  }
  uint32_t num_components = mu.three_color_components_flag ? 3 : 1;
  for (uint32_t plane = 0; plane < num_components; plane++) {
    uint32_t present, width = 0, step = 0;
    if (!ReadF(bb, 1, present)) {
      return false;
    }
    if (present) {
      if (!ReadF(bb, 6, width) || !ReadF(bb, 4, step)) {
        return false;
      }
    }
    mu.banding_in_component_present_flag.push_back(present);
    mu.max_band_width_minus_4.push_back(width);
    mu.max_band_step_minus_1.push_back(step);
  }
  if (!ReadF(bb, 1, mu.band_units_information_present_flag)) {
    return false;
  }
  if (!mu.band_units_information_present_flag) {
    return true;
  }
  if (!ReadF(bb, 5, mu.num_band_units_rows_minus_1) ||
      !ReadF(bb, 5, mu.num_band_units_cols_minus_1) ||
      !ReadF(bb, 1, mu.varying_size_band_units_flag)) {
    return false;
  }
  if (mu.varying_size_band_units_flag) {
    if (!ReadF(bb, 3, mu.band_block_in_luma_samples)) {
      return false;
    }
    for (uint32_t r = 0; r <= mu.num_band_units_rows_minus_1; r++) {
      uint32_t v;
      if (!ReadF(bb, 5, v)) {
        return false;
      }
      mu.vert_size_in_band_blocks_minus_1.push_back(v);
    }
    for (uint32_t c = 0; c <= mu.num_band_units_cols_minus_1; c++) {
      uint32_t v;
      if (!ReadF(bb, 5, v)) {
        return false;
      }
      mu.horz_size_in_band_blocks_minus_1.push_back(v);
    }
  }
  for (uint32_t r = 0; r <= mu.num_band_units_rows_minus_1; r++) {
    for (uint32_t c = 0; c <= mu.num_band_units_cols_minus_1; c++) {
      uint32_t v;
      if (!ReadF(bb, 1, v)) {
        return false;
      }
      mu.banding_in_band_unit_present_flag.push_back(v);
    }
  }
  return true;
}
}  // namespace

std::unique_ptr<Av2MetadataParser::MetadataUnitState>
Av2MetadataParser::ParseMetadataUnit(BitBuffer* bb, uint64_t metadata_type,
                                     uint64_t size) noexcept {
  // AV2 metadata_unit( metadataPayloadSize ) parser.
  // Section 5.17.1 ("Metadata unit syntax") of the AV2 spec.
  auto mu = std::make_unique<MetadataUnitState>();
  mu->metadata_type = static_cast<uint32_t>(metadata_type);
  mu->metadataPayloadSize = size;
  if (size > bb->RemainingBitCount() / 8) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid metadataPayloadSize: %" PRIu64 "\n", size);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  size_t start_position = get_position(bb);
  bool ok = true;
  switch (metadata_type) {
    case METADATA_TYPE_ITUT_T35: {
      // metadata_itut_t35( metadataPayloadSize ) (Section 5.17.4)
      // (each byte read is taken off t35PayloadSize only once it is read,
      // so a payload too short for it does not wrap the size)
      uint64_t t35_payload_size = size;
      ok = (t35_payload_size >= 1) && ReadF(bb, 8, mu->itu_t_t35_country_code);
      if (ok) {
        t35_payload_size -= 1;
      }
      if (ok && mu->itu_t_t35_country_code == 0xFF) {
        ok = (t35_payload_size >= 1) &&
             ReadF(bb, 8, mu->itu_t_t35_country_code_extension_byte);
        if (ok) {
          t35_payload_size -= 1;
        }
      }
      // itu_t_t35_payload_bytes  le(t35PayloadSize)
      ok = ok && ReadBytes(bb, t35_payload_size, mu->itu_t_t35_payload_bytes);
      break;
    }
    case METADATA_TYPE_HDR_CLL:
      // metadata_hdr_cll() (Section 5.17.5)
      ok = ReadF(bb, 16, mu->max_cll) && ReadF(bb, 16, mu->max_fall);
      break;
    case METADATA_TYPE_HDR_MDCV:
      // metadata_hdr_mdcv() (Section 5.17.6)
      for (uint32_t i = 0; i < 3 && ok; i++) {
        ok = ReadF(bb, 16, mu->primary_chromaticity_x[i]) &&
             ReadF(bb, 16, mu->primary_chromaticity_y[i]);
      }
      ok = ok && ReadF(bb, 16, mu->white_point_chromaticity_x) &&
           ReadF(bb, 16, mu->white_point_chromaticity_y) &&
           ReadF(bb, 32, mu->luminance_max) && ReadF(bb, 32, mu->luminance_min);
      break;
    case METADATA_TYPE_TIMECODE:
      ok = ParseTimecode(bb, *mu);
      break;
    case METADATA_TYPE_BANDING_HINTS:
      ok = ParseBandingHints(bb, *mu);
      break;
    case METADATA_TYPE_ICC_PROFILE:
      // metadata_icc_profile( metadataPayloadSize ) (Section 5.17.9)
      ok = ReadBytes(bb, size, mu->icc_profile_data_payload_bytes);
      break;
    case METADATA_TYPE_SCAN_TYPE:
      // metadata_scan_type() (Section 5.17.10)
      ok = ReadF(bb, 5, mu->mps_pic_struct_type) &&
           ReadF(bb, 2, mu->mps_source_scan_type_idc) &&
           ReadF(bb, 1, mu->mps_duplicate_flag);
      break;
    case METADATA_TYPE_TEMPORAL_POINT_INFO:
      // metadata_temporal_point_info() (Section 5.17.11)
      ok = ReadLeb128(bb, mu->frame_presentation_time);
      break;
    case METADATA_TYPE_DECODED_FRAME_HASH: {
      // metadata_decoded_frame_hash() (Section 5.17.12)
      ok = ReadF(bb, 4, mu->hash_type) && ReadF(bb, 1, mu->per_plane) &&
           ReadF(bb, 1, mu->has_grain) && ReadF(bb, 1, mu->is_monochrome) &&
           ReadF(bb, 1, mu->reserved);
      uint32_t num_hashes = mu->per_plane ? (mu->is_monochrome ? 1 : 3) : 1;
      for (uint32_t i = 0; i < num_hashes && ok; i++) {
        // plane_hash[ i ] (or frame_hash)  le(16)
        std::vector<uint8_t> hash;
        ok = ReadBytes(bb, 16, hash);
        mu->hashes.push_back(hash);
      }
      break;
    }
    case METADATA_TYPE_USER_DATA_UNREGISTERED:
      // metadata_user_data_unregistered( metadataPayloadSize ) (Section
      // 5.17.13)
      ok = (size >= 16) && ReadBytes(bb, 16, mu->uuid_iso_iec_11578) &&
           ReadBytes(bb, size - 16, mu->user_data_payload_byte);
      break;
    default:
      // reserved or user private metadata_type: the unit is ignored
      break;
  }
  if (!ok) {
    return nullptr;
  }
  size_t parsed_bits = get_position(bb) - start_position;
  if (parsed_bits > size * 8) {
#ifdef FPRINT_ERRORS
    fprintf(stderr,
            "error: metadata unit (type %" PRIu64
            ") larger than its metadataPayloadSize\n",
            metadata_type);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  mu->num_remaining_bits = static_cast<size_t>(size * 8 - parsed_bits);
  for (size_t j = 0; j < mu->num_remaining_bits; j++) {
    // metadata_unit_remaining_bit  f(1)
    uint32_t metadata_unit_remaining_bit;
    if (!ReadF(bb, 1, metadata_unit_remaining_bit)) {
      return nullptr;
    }
  }
  return mu;
}

std::unique_ptr<Av2MetadataParser::MetadataShortState>
Av2MetadataParser::ParseMetadataShort(const uint8_t* data,
                                      size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseMetadataShort(&bit_buffer, length);
}

std::unique_ptr<Av2MetadataParser::MetadataShortState>
Av2MetadataParser::ParseMetadataShort(BitBuffer* bb,
                                      size_t obu_payload_size) noexcept {
  // AV2 metadata_short_obu( obuPayloadSize ) parser.
  // Section 5.17.2 ("Metadata short OBU syntax") of the AV2 spec.
  auto ms = std::make_unique<MetadataShortState>();

  if (!ReadF(bb, 1, ms->metadata_is_suffix) ||
      !ReadF(bb, 3, ms->muh_layer_idc) || !ReadF(bb, 1, ms->muh_cancel_flag) ||
      !ReadF(bb, 3, ms->muh_persistence_idc)) {
    return nullptr;
  }
  // Section 6.16.2: "muh_layer_idc is less than 3"
  if (ms->muh_layer_idc >= 3) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid muh_layer_idc: %" PRIu32 "\n", ms->muh_layer_idc);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  // metadata_type  leb128()
  uint32_t leb128_bytes = 0;
  if (!ReadLeb128(bb, ms->metadata_type, &leb128_bytes)) {
    return nullptr;
  }
  if (ms->muh_cancel_flag) {
    return ms;
  }
  // metadataPayloadSize = obuPayloadSize - 2 - Leb128Bytes
  if (obu_payload_size < 2 + leb128_bytes) {
    return nullptr;
  }
  ms->metadata_unit = ParseMetadataUnit(bb, ms->metadata_type,
                                        obu_payload_size - 2 - leb128_bytes);
  if (ms->metadata_unit == nullptr) {
    return nullptr;
  }
  return ms;
}

std::unique_ptr<Av2MetadataParser::MetadataGroupState>
Av2MetadataParser::ParseMetadataGroup(const uint8_t* data, size_t length,
                                      uint32_t obu_xlayer_id) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseMetadataGroup(&bit_buffer, obu_xlayer_id);
}

std::unique_ptr<Av2MetadataParser::MetadataGroupState>
Av2MetadataParser::ParseMetadataGroup(BitBuffer* bb,
                                      uint32_t obu_xlayer_id) noexcept {
  // AV2 metadata_group_obu() parser.
  // Section 5.17.3 ("Metadata group OBU syntax") of the AV2 spec.
  auto mg = std::make_unique<MetadataGroupState>();
  mg->obu_xlayer_id = obu_xlayer_id;

  if (!ReadF(bb, 1, mg->metadata_is_suffix) ||
      !ReadF(bb, 2, mg->metadata_necessity_idc) ||
      !ReadF(bb, 5, mg->metadata_application_id) ||
      !ReadLeb128(bb, mg->metadata_unit_cnt_minus_1)) {
    return nullptr;
  }
  // Section 6.16.3: "metadata_unit_cnt_minus_1 is less than 16383"
  if (mg->metadata_unit_cnt_minus_1 >= 16383) {
    return nullptr;
  }
  for (uint64_t i = 0; i <= mg->metadata_unit_cnt_minus_1; i++) {
    MetadataGroupUnit unit;
    // metadata_type  leb128()
    // muh_header_size  f(7)
    // muh_cancel_flag  f(1)
    if (!ReadLeb128(bb, unit.metadata_type) ||
        !ReadF(bb, 7, unit.muh_header_size) ||
        !ReadF(bb, 1, unit.muh_cancel_flag)) {
      return nullptr;
    }
    // Section 6.16.11: temporal point info is only allowed in metadata
    // short OBUs
    if (unit.metadata_type == METADATA_TYPE_TEMPORAL_POINT_INFO) {
#ifdef FPRINT_ERRORS
      fprintf(stderr, "error: temporal point info in a metadata group\n");
#endif  // FPRINT_ERRORS
      return nullptr;
    }
    int64_t header_remaining_bytes = unit.muh_header_size;
    if (!unit.muh_cancel_flag) {
      uint32_t leb128_bytes = 0;
      if (!ReadLeb128(bb, unit.muh_payload_size, &leb128_bytes)) {
        return nullptr;
      }
      header_remaining_bytes -= leb128_bytes;
      if (!ReadF(bb, 3, unit.muh_layer_idc) ||
          !ReadF(bb, 3, unit.muh_persistence_idc) ||
          !ReadF(bb, 8, unit.muh_priority) ||
          !ReadF(bb, 2, unit.muh_reserved_zero_2bits)) {
        return nullptr;
      }
      header_remaining_bytes -= 2;
      if (unit.muh_layer_idc == kLayerValues) {
        if (obu_xlayer_id == kGlobalXlayerId) {
          if (!ReadF(bb, 32, unit.muh_xlayer_map)) {
            return nullptr;
          }
          header_remaining_bytes -= 4;
          for (uint32_t n = 0; n < 31; n++) {
            if (unit.muh_xlayer_map & (1u << n)) {
              uint32_t muh_mlayer_map;
              if (!ReadF(bb, 8, muh_mlayer_map)) {
                return nullptr;
              }
              unit.muh_mlayer_map.push_back(muh_mlayer_map);
              header_remaining_bytes -= 1;
            }
          }
        } else {
          uint32_t muh_mlayer_map;
          if (!ReadF(bb, 8, muh_mlayer_map)) {
            return nullptr;
          }
          unit.muh_mlayer_map.push_back(muh_mlayer_map);
          header_remaining_bytes -= 1;
        }
      }
    }
    if (header_remaining_bytes < 0) {
#ifdef FPRINT_ERRORS
      fprintf(stderr, "invalid muh_header_size: %" PRIu32 "\n",
              unit.muh_header_size);
#endif  // FPRINT_ERRORS
      return nullptr;
    }
    for (int64_t j = 0; j < header_remaining_bytes; j++) {
      // muh_header_extension_byte  f(8)
      uint32_t byte;
      if (!ReadF(bb, 8, byte)) {
        return nullptr;
      }
      unit.muh_header_extension_byte.push_back(byte);
    }
    if (!unit.muh_cancel_flag) {
      unit.metadata_unit =
          ParseMetadataUnit(bb, unit.metadata_type, unit.muh_payload_size);
      if (unit.metadata_unit == nullptr) {
        return nullptr;
      }
    }
    mg->units.push_back(std::move(unit));
  }
  return mg;
}

#ifdef FDUMP_DEFINE
namespace {
void fdump_bytes(FILE* outfp, int indent_level, const char* name,
                 const std::vector<uint8_t>& bytes) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "%s {", name);
  for (uint8_t byte : bytes) {
    fprintf(outfp, " %02x", byte);
  }
  fprintf(outfp, " }");
}
}  // namespace

void Av2MetadataParser::MetadataUnitState::fdump(FILE* outfp,
                                                 int indent_level) const {
  fprintf(outfp, "metadata_unit {");
  indent_level = indent_level_incr(indent_level);
#define FDUMP_FIELD(field)                                             \
  do {                                                                 \
    fdump_indent_level(outfp, indent_level);                           \
    fprintf(outfp, #field ": %" PRIu64, static_cast<uint64_t>(field)); \
  } while (0)

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "metadata_type: %" PRIu32 " (%s)", metadata_type,
          MetadataTypeToString(metadata_type).c_str());
  switch (metadata_type) {
    case METADATA_TYPE_ITUT_T35:
      FDUMP_FIELD(itu_t_t35_country_code);
      if (itu_t_t35_country_code == 0xFF) {
        FDUMP_FIELD(itu_t_t35_country_code_extension_byte);
      }
      fdump_bytes(outfp, indent_level, "itu_t_t35_payload_bytes",
                  itu_t_t35_payload_bytes);
      break;
    case METADATA_TYPE_HDR_CLL:
      FDUMP_FIELD(max_cll);
      FDUMP_FIELD(max_fall);
      break;
    case METADATA_TYPE_HDR_MDCV:
      fdump_uint32_array(outfp, indent_level, "primary_chromaticity_x",
                         primary_chromaticity_x.data(), 3);
      fdump_uint32_array(outfp, indent_level, "primary_chromaticity_y",
                         primary_chromaticity_y.data(), 3);
      FDUMP_FIELD(white_point_chromaticity_x);
      FDUMP_FIELD(white_point_chromaticity_y);
      FDUMP_FIELD(luminance_max);
      FDUMP_FIELD(luminance_min);
      break;
    case METADATA_TYPE_TIMECODE:
      FDUMP_FIELD(counting_type);
      FDUMP_FIELD(full_timestamp_flag);
      FDUMP_FIELD(discontinuity_flag);
      FDUMP_FIELD(cnt_dropped_flag);
      FDUMP_FIELD(n_frames);
      if (!full_timestamp_flag) {
        FDUMP_FIELD(seconds_flag);
      }
      if (full_timestamp_flag || seconds_flag) {
        FDUMP_FIELD(seconds_value);
      }
      if (!full_timestamp_flag && seconds_flag) {
        FDUMP_FIELD(minutes_flag);
      }
      if (full_timestamp_flag || minutes_flag) {
        FDUMP_FIELD(minutes_value);
      }
      if (!full_timestamp_flag && minutes_flag) {
        FDUMP_FIELD(hours_flag);
      }
      if (full_timestamp_flag || hours_flag) {
        FDUMP_FIELD(hours_value);
      }
      FDUMP_FIELD(time_offset_length);
      if (time_offset_length > 0) {
        FDUMP_FIELD(time_offset_value);
      }
      break;
    case METADATA_TYPE_BANDING_HINTS:
      FDUMP_FIELD(coding_banding_present_flag);
      FDUMP_FIELD(source_banding_present_flag);
      if (coding_banding_present_flag) {
        FDUMP_FIELD(banding_hints_flag);
      }
      if (banding_hints_flag) {
        FDUMP_FIELD(three_color_components_flag);
        fdump_uint32_vector(outfp, indent_level,
                            "banding_in_component_present_flag",
                            banding_in_component_present_flag);
        fdump_uint32_vector(outfp, indent_level, "max_band_width_minus_4",
                            max_band_width_minus_4);
        fdump_uint32_vector(outfp, indent_level, "max_band_step_minus_1",
                            max_band_step_minus_1);
        FDUMP_FIELD(band_units_information_present_flag);
        if (band_units_information_present_flag) {
          FDUMP_FIELD(num_band_units_rows_minus_1);
          FDUMP_FIELD(num_band_units_cols_minus_1);
          FDUMP_FIELD(varying_size_band_units_flag);
          if (varying_size_band_units_flag) {
            FDUMP_FIELD(band_block_in_luma_samples);
            fdump_uint32_vector(outfp, indent_level,
                                "vert_size_in_band_blocks_minus_1",
                                vert_size_in_band_blocks_minus_1);
            fdump_uint32_vector(outfp, indent_level,
                                "horz_size_in_band_blocks_minus_1",
                                horz_size_in_band_blocks_minus_1);
          }
          fdump_uint32_vector(outfp, indent_level,
                              "banding_in_band_unit_present_flag",
                              banding_in_band_unit_present_flag);
        }
      }
      break;
    case METADATA_TYPE_ICC_PROFILE:
      fdump_bytes(outfp, indent_level, "icc_profile_data_payload_bytes",
                  icc_profile_data_payload_bytes);
      break;
    case METADATA_TYPE_SCAN_TYPE:
      FDUMP_FIELD(mps_pic_struct_type);
      FDUMP_FIELD(mps_source_scan_type_idc);
      FDUMP_FIELD(mps_duplicate_flag);
      break;
    case METADATA_TYPE_TEMPORAL_POINT_INFO:
      FDUMP_FIELD(frame_presentation_time);
      break;
    case METADATA_TYPE_DECODED_FRAME_HASH:
      FDUMP_FIELD(hash_type);
      FDUMP_FIELD(per_plane);
      FDUMP_FIELD(has_grain);
      FDUMP_FIELD(is_monochrome);
      FDUMP_FIELD(reserved);
      for (const auto& hash : hashes) {
        fdump_bytes(outfp, indent_level,
                    per_plane ? "plane_hash" : "frame_hash", hash);
      }
      break;
    case METADATA_TYPE_USER_DATA_UNREGISTERED:
      fdump_bytes(outfp, indent_level, "uuid_iso_iec_11578",
                  uuid_iso_iec_11578);
      fdump_bytes(outfp, indent_level, "user_data_payload_byte",
                  user_data_payload_byte);
      break;
    default:
      break;
  }
  if (num_remaining_bits > 0) {
    FDUMP_FIELD(num_remaining_bits);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}

void Av2MetadataParser::MetadataShortState::fdump(FILE* outfp,
                                                  int indent_level) const {
  fprintf(outfp, "metadata_short_obu {");
  indent_level = indent_level_incr(indent_level);

  FDUMP_FIELD(metadata_is_suffix);
  FDUMP_FIELD(muh_layer_idc);
  FDUMP_FIELD(muh_cancel_flag);
  FDUMP_FIELD(muh_persistence_idc);
  FDUMP_FIELD(metadata_type);
  if (metadata_unit != nullptr) {
    fdump_indent_level(outfp, indent_level);
    metadata_unit->fdump(outfp, indent_level);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}

void Av2MetadataParser::MetadataGroupState::fdump(FILE* outfp,
                                                  int indent_level) const {
  fprintf(outfp, "metadata_group_obu {");
  indent_level = indent_level_incr(indent_level);

  FDUMP_FIELD(metadata_is_suffix);
  FDUMP_FIELD(metadata_necessity_idc);
  FDUMP_FIELD(metadata_application_id);
  FDUMP_FIELD(metadata_unit_cnt_minus_1);
#define FDUMP_UNIT_FIELD(field)                                             \
  do {                                                                      \
    fdump_indent_level(outfp, indent_level);                                \
    fprintf(outfp, #field ": %" PRIu64, static_cast<uint64_t>(unit.field)); \
  } while (0)
  for (const auto& unit : units) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "metadata_group_unit {");
    indent_level = indent_level_incr(indent_level);
    FDUMP_UNIT_FIELD(metadata_type);
    FDUMP_UNIT_FIELD(muh_header_size);
    FDUMP_UNIT_FIELD(muh_cancel_flag);
    if (!unit.muh_cancel_flag) {
      FDUMP_UNIT_FIELD(muh_payload_size);
      FDUMP_UNIT_FIELD(muh_layer_idc);
      FDUMP_UNIT_FIELD(muh_persistence_idc);
      FDUMP_UNIT_FIELD(muh_priority);
      FDUMP_UNIT_FIELD(muh_reserved_zero_2bits);
      if (unit.muh_layer_idc == kLayerValues) {
        if (obu_xlayer_id == kGlobalXlayerId) {
          FDUMP_UNIT_FIELD(muh_xlayer_map);
        }
        fdump_uint32_vector(outfp, indent_level, "muh_mlayer_map",
                            unit.muh_mlayer_map);
      }
    }
    if (!unit.muh_header_extension_byte.empty()) {
      fdump_uint32_vector(outfp, indent_level, "muh_header_extension_byte",
                          unit.muh_header_extension_byte);
    }
    if (unit.metadata_unit != nullptr) {
      fdump_indent_level(outfp, indent_level);
      unit.metadata_unit->fdump(outfp, indent_level);
    }
    indent_level = indent_level_decr(indent_level);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "}");
  }
#undef FDUMP_UNIT_FIELD
#undef FDUMP_FIELD

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
