/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_layer_config_record_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

namespace {
// Section 6.8: lcr_layer_type AUX_LAYER, and lcr_view_type VIEW_EXPLICIT
const uint32_t kAuxLayer = 1;
const uint32_t kViewExplicit = 4;

using Lcr = Av2LayerConfigRecordParser;

// lcr_seq_profile_tier_level_info( i ) (Section 5.8.4)
bool ParseSeqProfileTierLevelInfo(BitBuffer* bb, uint32_t xlayer_id,
                                  Lcr::SeqProfileTierLevelInfo& ptl) {
  ptl.xlayer_id = xlayer_id;
  return ReadF(bb, 5, ptl.lcr_seq_profile_idc) &&
         ReadF(bb, 5, ptl.lcr_max_level_idx) &&
         ReadF(bb, 1, ptl.lcr_tier_flag) &&
         ReadF(bb, 3, ptl.lcr_max_mlayer_count) &&
         ReadF(bb, 2, ptl.lsptli_reserved_2bits);
}

// lcr_xlayer_info( isGlobal, xId ) (Section 5.8.6)
bool ParseXlayerInfo(BitBuffer* bb, uint32_t is_global, uint32_t xlayer_id,
                     uint32_t atlas_id_present, Lcr::XlayerInfo& info) {
  info.is_global = is_global;
  info.xlayer_id = xlayer_id;
  if (!ReadF(bb, 1, info.lcr_rep_info_present_flag) ||
      !ReadF(bb, 1, info.lcr_xlayer_purpose_present_flag) ||
      !ReadF(bb, 1, info.lcr_xlayer_color_info_present_flag) ||
      !ReadF(bb, 1, info.lcr_embedded_layer_info_present_flag)) {
    return false;
  }
  if (info.lcr_rep_info_present_flag) {
    // lcr_rep_info( isGlobal, xId ) (Section 5.8.7)
    auto& rep = info.rep_info;
    if (!ReadUvlc(bb, rep.lcr_max_pic_width) ||
        !ReadUvlc(bb, rep.lcr_max_pic_height) ||
        !ReadF(bb, 1, rep.lcr_format_info_present_flag) ||
        !ReadF(bb, 1, rep.lcr_cropping_window_present_flag)) {
      return false;
    }
    if (rep.lcr_format_info_present_flag) {
      if (!ReadUvlc(bb, rep.lcr_bit_depth_idc) ||
          !ReadUvlc(bb, rep.lcr_chroma_format_idc)) {
        return false;
      }
    }
    if (rep.lcr_cropping_window_present_flag) {
      if (!ReadUvlc(bb, rep.lcr_cropping_win_left_offset) ||
          !ReadUvlc(bb, rep.lcr_cropping_win_right_offset) ||
          !ReadUvlc(bb, rep.lcr_cropping_win_top_offset) ||
          !ReadUvlc(bb, rep.lcr_cropping_win_bottom_offset)) {
        return false;
      }
    }
  }
  if (info.lcr_xlayer_purpose_present_flag) {
    if (!ReadF(bb, 7, info.lcr_xlayer_purpose_id)) {
      return false;
    }
  }
  if (info.lcr_xlayer_color_info_present_flag) {
    // lcr_xlayer_color_info( isGlobal, xId ) (Section 5.8.9)
    auto& color = info.color_info;
    if (!ReadRg(bb, 2, color.layer_color_description_idc)) {
      return false;
    }
    if (color.layer_color_description_idc == 0) {
      if (!ReadF(bb, 8, color.layer_color_primaries) ||
          !ReadF(bb, 8, color.layer_transfer_characteristics) ||
          !ReadF(bb, 8, color.layer_matrix_coefficients)) {
        return false;
      }
    }
    if (!ReadF(bb, 1, color.layer_full_range_flag)) {
      return false;
    }
  }
  if (!byte_alignment(bb)) {
    return false;
  }
  if (info.lcr_embedded_layer_info_present_flag) {
    // lcr_embedded_layer_info( isGlobal, xId ) (Section 5.8.8)
    if (!ReadF(bb, 8, info.lcr_mlayer_map)) {
      return false;
    }
    for (uint32_t j = 0; j < 8; j++) {
      if ((info.lcr_mlayer_map & (1u << j)) == 0) {
        continue;
      }
      Lcr::EmbeddedLayer layer;
      layer.mlayer_id = j;
      if (!ReadF(bb, kMaxNumTlayers, layer.lcr_tlayer_map)) {
        return false;
      }
      layer.atlas_segment_present = atlas_id_present != 0;
      if (layer.atlas_segment_present) {
        if (!ReadF(bb, 8, layer.lcr_layer_atlas_segment_id) ||
            !ReadF(bb, 8, layer.lcr_priority_order) ||
            !ReadF(bb, 8, layer.lcr_rendering_method)) {
          return false;
        }
      }
      if (!ReadF(bb, 8, layer.lcr_layer_type)) {
        return false;
      }
      if (layer.lcr_layer_type == kAuxLayer) {
        if (!ReadF(bb, 8, layer.lcr_auxiliary_type)) {
          return false;
        }
      }
      if (!ReadF(bb, 8, layer.lcr_view_type)) {
        return false;
      }
      if (layer.lcr_view_type == kViewExplicit) {
        if (!ReadF(bb, 8, layer.lcr_view_id)) {
          return false;
        }
      }
      if (j > 0) {
        if (!ReadF(bb, j, layer.lcr_dependent_layer_map)) {
          return false;
        }
      }
      if (!ReadF(bb, 1, layer.lcr_same_sh_max_resolution_flag)) {
        return false;
      }
      if (!layer.lcr_same_sh_max_resolution_flag) {
        if (!ReadUvlc(bb, layer.lcr_max_expected_width) ||
            !ReadUvlc(bb, layer.lcr_max_expected_height)) {
          return false;
        }
      }
      if (!byte_alignment(bb)) {
        return false;
      }
      info.embedded_layers.push_back(layer);
    }
  } else if (is_global && atlas_id_present) {
    info.xlayer_atlas_present = true;
    if (!ReadF(bb, 8, info.lcr_xlayer_atlas_segment_id) ||
        !ReadF(bb, 8, info.lcr_xlayer_priority_order) ||
        !ReadF(bb, 8, info.lcr_xlayer_rendering_method)) {
      return false;
    }
  }
  return true;
}
}  // namespace

// Parse the layer configuration record OBU from the supplied buffer.
std::unique_ptr<Av2LayerConfigRecordParser::LayerConfigRecordState>
Av2LayerConfigRecordParser::ParseLayerConfigRecord(
    const uint8_t* data, size_t length, uint32_t obu_xlayer_id) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseLayerConfigRecord(&bit_buffer, obu_xlayer_id);
}

std::unique_ptr<Av2LayerConfigRecordParser::LayerConfigRecordState>
Av2LayerConfigRecordParser::ParseLayerConfigRecord(
    BitBuffer* bb, uint32_t obu_xlayer_id) noexcept {
  // AV2 layer_config_record_obu() parser.
  // Section 5.8 ("Layer config record OBU syntax") of the AV2 spec.
  auto lcr = std::make_unique<LayerConfigRecordState>();

  if (obu_xlayer_id != kGlobalXlayerId) {
    // lcr_local_info( obu_xlayer_id ) (Section 5.8.2)
    lcr->is_global = 0;
    if (!ReadF(bb, 3, lcr->lcr_global_id) || !ReadF(bb, 3, lcr->lcr_local_id) ||
        !ReadF(bb, 1, lcr->lcr_profile_tier_level_info_present_flag) ||
        !ReadF(bb, 1, lcr->lcr_local_atlas_id_present_flag)) {
      return nullptr;
    }
    if (lcr->lcr_profile_tier_level_info_present_flag) {
      SeqProfileTierLevelInfo ptl;
      if (!ParseSeqProfileTierLevelInfo(bb, obu_xlayer_id, ptl)) {
        return nullptr;
      }
      lcr->seq_profile_tier_level_info.push_back(ptl);
    }
    // lcr_local_atlas_id (or lcr_local_reserved_zero_3bits)  f(3)
    // lcr_local_reserved_zero_5bits  f(5)
    if (!ReadF(bb, 3, lcr->lcr_local_atlas_id) ||
        !ReadF(bb, 5, lcr->lcr_local_reserved_zero_5bits)) {
      return nullptr;
    }
    if (!ParseXlayerInfo(bb, 0, obu_xlayer_id,
                         lcr->lcr_local_atlas_id_present_flag,
                         lcr->local_xlayer_info)) {
      return nullptr;
    }
    return lcr;
  }

  // lcr_global_info() (Section 5.8.1)
  lcr->is_global = 1;
  if (!ReadF(bb, 3, lcr->lcr_global_config_record_id) ||
      !ReadF(bb, 31, lcr->lcr_xlayer_map)) {
    return nullptr;
  }
  for (uint32_t i = 0; i < 31; i++) {
    if (lcr->lcr_xlayer_map & (1u << i)) {
      lcr->LcrXLayerID.push_back(i);
    }
  }
  // lcr_global_atlas_id (or lcr_global_reserved_zero_3bits)  f(3)
  if (!ReadF(bb, 1, lcr->lcr_aggregate_info_present_flag) ||
      !ReadF(bb, 1, lcr->lcr_seq_profile_tier_level_info_present_flag) ||
      !ReadF(bb, 1, lcr->lcr_global_payload_present_flag) ||
      !ReadF(bb, 1, lcr->lcr_dependent_xlayers_flag) ||
      !ReadF(bb, 1, lcr->lcr_global_atlas_id_present_flag) ||
      !ReadF(bb, 7, lcr->lcr_global_purpose_id) ||
      !ReadF(bb, 1, lcr->lcr_doh_constraint_flag) ||
      !ReadF(bb, 1, lcr->lcr_enforce_tile_alignment_flag) ||
      !ReadF(bb, 3, lcr->lcr_global_atlas_id) ||
      !ReadF(bb, 5, lcr->lcr_global_reserved_zero_5bits)) {
    return nullptr;
  }
  if (lcr->lcr_aggregate_info_present_flag) {
    // lcr_aggregate_info() (Section 5.8.3)
    if (!ReadF(bb, 6, lcr->lcr_config_idc) ||
        !ReadF(bb, 5, lcr->lcr_aggregate_level_idx) ||
        !ReadF(bb, 1, lcr->lcr_max_tier_flag) ||
        !ReadF(bb, 4, lcr->lcr_max_interop)) {
      return nullptr;
    }
  }
  if (lcr->lcr_seq_profile_tier_level_info_present_flag) {
    for (uint32_t xlayer_id : lcr->LcrXLayerID) {
      SeqProfileTierLevelInfo ptl;
      if (!ParseSeqProfileTierLevelInfo(bb, xlayer_id, ptl)) {
        return nullptr;
      }
      lcr->seq_profile_tier_level_info.push_back(ptl);
    }
  }
  if (lcr->lcr_global_payload_present_flag) {
    for (uint32_t n : lcr->LcrXLayerID) {
      GlobalPayload payload;
      payload.xlayer_id = n;
      // lcr_data_size[ i ]  leb128()
      if (!ReadLeb128(bb, payload.lcr_data_size)) {
        return nullptr;
      }
      // lcr_global_payload( n, sz ) (Section 5.8.5)
      size_t start_position = get_position(bb);
      if (lcr->lcr_dependent_xlayers_flag && n > 0) {
        if (!ReadF(bb, n, payload.lcr_num_dependent_xlayer_map)) {
          return nullptr;
        }
      }
      if (!ParseXlayerInfo(bb, 1, n, lcr->lcr_global_atlas_id_present_flag,
                           payload.xlayer_info)) {
        return nullptr;
      }
      size_t parsed_bits = get_position(bb) - start_position;
      if (parsed_bits > payload.lcr_data_size * 8) {
#ifdef FPRINT_ERRORS
        fprintf(stderr, "invalid lcr_data_size: %" PRIu64 "\n",
                payload.lcr_data_size);
#endif  // FPRINT_ERRORS
        return nullptr;
      }
      payload.num_remaining_payload_bits =
          static_cast<size_t>(payload.lcr_data_size * 8 - parsed_bits);
      for (size_t j = 0; j < payload.num_remaining_payload_bits; j++) {
        // lcr_remaining_payload_bit  f(1)
        uint32_t lcr_remaining_payload_bit;
        if (!ReadF(bb, 1, lcr_remaining_payload_bit)) {
          return nullptr;
        }
      }
      lcr->global_payloads.push_back(payload);
    }
  }
  return lcr;
}

#ifdef FDUMP_DEFINE
namespace {
void fdump_field(FILE* outfp, int indent_level, const char* name,
                 uint64_t value) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "%s: %" PRIu64, name, value);
}
#define FDUMP_FIELD(prefix, field) \
  fdump_field(outfp, indent_level, #field, (prefix).field)

void fdump_ptl(FILE* outfp, int indent_level,
               const Lcr::SeqProfileTierLevelInfo& ptl) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "lcr_seq_profile_tier_level_info[%" PRIu32 "] {",
          ptl.xlayer_id);
  indent_level = indent_level_incr(indent_level);
  FDUMP_FIELD(ptl, lcr_seq_profile_idc);
  FDUMP_FIELD(ptl, lcr_max_level_idx);
  FDUMP_FIELD(ptl, lcr_tier_flag);
  FDUMP_FIELD(ptl, lcr_max_mlayer_count);
  FDUMP_FIELD(ptl, lsptli_reserved_2bits);
  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
}  // namespace

void Av2LayerConfigRecordParser::XlayerInfo::fdump(FILE* outfp,
                                                   int indent_level) const {
  fprintf(outfp, "lcr_xlayer_info[%" PRIu32 "][%" PRIu32 "] {", is_global,
          xlayer_id);
  indent_level = indent_level_incr(indent_level);
  FDUMP_FIELD(*this, lcr_rep_info_present_flag);
  FDUMP_FIELD(*this, lcr_xlayer_purpose_present_flag);
  FDUMP_FIELD(*this, lcr_xlayer_color_info_present_flag);
  FDUMP_FIELD(*this, lcr_embedded_layer_info_present_flag);
  if (lcr_rep_info_present_flag) {
    FDUMP_FIELD(rep_info, lcr_max_pic_width);
    FDUMP_FIELD(rep_info, lcr_max_pic_height);
    FDUMP_FIELD(rep_info, lcr_format_info_present_flag);
    FDUMP_FIELD(rep_info, lcr_cropping_window_present_flag);
    if (rep_info.lcr_format_info_present_flag) {
      FDUMP_FIELD(rep_info, lcr_bit_depth_idc);
      FDUMP_FIELD(rep_info, lcr_chroma_format_idc);
    }
    if (rep_info.lcr_cropping_window_present_flag) {
      FDUMP_FIELD(rep_info, lcr_cropping_win_left_offset);
      FDUMP_FIELD(rep_info, lcr_cropping_win_right_offset);
      FDUMP_FIELD(rep_info, lcr_cropping_win_top_offset);
      FDUMP_FIELD(rep_info, lcr_cropping_win_bottom_offset);
    }
  }
  if (lcr_xlayer_purpose_present_flag) {
    FDUMP_FIELD(*this, lcr_xlayer_purpose_id);
  }
  if (lcr_xlayer_color_info_present_flag) {
    FDUMP_FIELD(color_info, layer_color_description_idc);
    if (color_info.layer_color_description_idc == 0) {
      FDUMP_FIELD(color_info, layer_color_primaries);
      FDUMP_FIELD(color_info, layer_transfer_characteristics);
      FDUMP_FIELD(color_info, layer_matrix_coefficients);
    }
    FDUMP_FIELD(color_info, layer_full_range_flag);
  }
  if (lcr_embedded_layer_info_present_flag) {
    FDUMP_FIELD(*this, lcr_mlayer_map);
    for (const auto& layer : embedded_layers) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "embedded_layer[%" PRIu32 "] {", layer.mlayer_id);
      indent_level = indent_level_incr(indent_level);
      FDUMP_FIELD(layer, lcr_tlayer_map);
      if (layer.atlas_segment_present) {
        FDUMP_FIELD(layer, lcr_layer_atlas_segment_id);
        FDUMP_FIELD(layer, lcr_priority_order);
        FDUMP_FIELD(layer, lcr_rendering_method);
      }
      FDUMP_FIELD(layer, lcr_layer_type);
      if (layer.lcr_layer_type == kAuxLayer) {
        FDUMP_FIELD(layer, lcr_auxiliary_type);
      }
      FDUMP_FIELD(layer, lcr_view_type);
      if (layer.lcr_view_type == kViewExplicit) {
        FDUMP_FIELD(layer, lcr_view_id);
      }
      if (layer.mlayer_id > 0) {
        FDUMP_FIELD(layer, lcr_dependent_layer_map);
      }
      FDUMP_FIELD(layer, lcr_same_sh_max_resolution_flag);
      if (!layer.lcr_same_sh_max_resolution_flag) {
        FDUMP_FIELD(layer, lcr_max_expected_width);
        FDUMP_FIELD(layer, lcr_max_expected_height);
      }
      indent_level = indent_level_decr(indent_level);
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "}");
    }
  } else if (xlayer_atlas_present) {
    FDUMP_FIELD(*this, lcr_xlayer_atlas_segment_id);
    FDUMP_FIELD(*this, lcr_xlayer_priority_order);
    FDUMP_FIELD(*this, lcr_xlayer_rendering_method);
  }
  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}

void Av2LayerConfigRecordParser::LayerConfigRecordState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "layer_config_record_obu {");
  indent_level = indent_level_incr(indent_level);

  if (is_global) {
    FDUMP_FIELD(*this, lcr_global_config_record_id);
    FDUMP_FIELD(*this, lcr_xlayer_map);
    FDUMP_FIELD(*this, lcr_aggregate_info_present_flag);
    FDUMP_FIELD(*this, lcr_seq_profile_tier_level_info_present_flag);
    FDUMP_FIELD(*this, lcr_global_payload_present_flag);
    FDUMP_FIELD(*this, lcr_dependent_xlayers_flag);
    FDUMP_FIELD(*this, lcr_global_atlas_id_present_flag);
    FDUMP_FIELD(*this, lcr_global_purpose_id);
    FDUMP_FIELD(*this, lcr_doh_constraint_flag);
    FDUMP_FIELD(*this, lcr_enforce_tile_alignment_flag);
    if (lcr_global_atlas_id_present_flag) {
      FDUMP_FIELD(*this, lcr_global_atlas_id);
    }
    if (lcr_aggregate_info_present_flag) {
      FDUMP_FIELD(*this, lcr_config_idc);
      FDUMP_FIELD(*this, lcr_aggregate_level_idx);
      FDUMP_FIELD(*this, lcr_max_tier_flag);
      FDUMP_FIELD(*this, lcr_max_interop);
    }
    for (const auto& ptl : seq_profile_tier_level_info) {
      fdump_ptl(outfp, indent_level, ptl);
    }
    for (const auto& payload : global_payloads) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "lcr_global_payload[%" PRIu32 "] {", payload.xlayer_id);
      indent_level = indent_level_incr(indent_level);
      FDUMP_FIELD(payload, lcr_data_size);
      if (lcr_dependent_xlayers_flag && payload.xlayer_id > 0) {
        FDUMP_FIELD(payload, lcr_num_dependent_xlayer_map);
      }
      fdump_indent_level(outfp, indent_level);
      payload.xlayer_info.fdump(outfp, indent_level);
      indent_level = indent_level_decr(indent_level);
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "}");
    }
  } else {
    FDUMP_FIELD(*this, lcr_global_id);
    FDUMP_FIELD(*this, lcr_local_id);
    FDUMP_FIELD(*this, lcr_profile_tier_level_info_present_flag);
    FDUMP_FIELD(*this, lcr_local_atlas_id_present_flag);
    for (const auto& ptl : seq_profile_tier_level_info) {
      fdump_ptl(outfp, indent_level, ptl);
    }
    if (lcr_local_atlas_id_present_flag) {
      FDUMP_FIELD(*this, lcr_local_atlas_id);
    }
    fdump_indent_level(outfp, indent_level);
    local_xlayer_info.fdump(outfp, indent_level);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#undef FDUMP_FIELD
#endif  // FDUMP_DEFINE

}  // namespace av2obu
