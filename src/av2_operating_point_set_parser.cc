/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_operating_point_set_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

namespace {
using Ops = Av2OperatingPointSetParser;

// ops_seq_profile_tier_level_info( xId, opsID, i, j ) (Section 5.11.2)
bool ParsePtl(BitBuffer* bb, uint32_t xlayer_id,
              Ops::SeqProfileTierLevelInfo& ptl) {
  ptl.xlayer_id = xlayer_id;
  return ReadF(bb, 5, ptl.ops_seq_profile_idc) &&
         ReadF(bb, 5, ptl.ops_level_idx) && ReadF(bb, 1, ptl.ops_tier_flag) &&
         ReadF(bb, 3, ptl.ops_mlayer_count) &&
         ReadF(bb, 2, ptl.ops_ptl_reserved_2bits);
}

// ops_mlayer_info( obuXLId, opsID, opIndex, xLId ) (Section 5.11.5)
bool ParseMlayerInfo(BitBuffer* bb, uint32_t xlayer_id, Ops::MlayerInfo& info) {
  info.xlayer_id = xlayer_id;
  if (!ReadF(bb, 8, info.ops_mlayer_map)) {
    return false;
  }
  for (uint32_t j = 0; j < 8; j++) {
    if (info.ops_mlayer_map & (1u << j)) {
      uint32_t ops_tlayer_map;
      if (!ReadF(bb, 4, ops_tlayer_map)) {
        return false;
      }
      info.ops_tlayer_map.push_back(ops_tlayer_map);
    }
  }
  return true;
}
}  // namespace

// Parse the operating point set OBU from the supplied buffer.
std::unique_ptr<Av2OperatingPointSetParser::OperatingPointSetState>
Av2OperatingPointSetParser::ParseOperatingPointSet(
    const uint8_t* data, size_t length, uint32_t obu_xlayer_id) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseOperatingPointSet(&bit_buffer, obu_xlayer_id);
}

std::unique_ptr<Av2OperatingPointSetParser::OperatingPointSetState>
Av2OperatingPointSetParser::ParseOperatingPointSet(
    BitBuffer* bb, uint32_t obu_xlayer_id) noexcept {
  // AV2 operating_point_set_obu() parser.
  // Section 5.10 ("Operating point set OBU syntax") of the AV2 spec.
  auto ops = std::make_unique<OperatingPointSetState>();
  ops->obu_xlayer_id = obu_xlayer_id;
  bool global = (obu_xlayer_id == kGlobalXlayerId);

  if (!ReadF(bb, 1, ops->ops_reset_flag) || !ReadF(bb, 4, ops->ops_id) ||
      !ReadF(bb, 3, ops->ops_cnt)) {
    return nullptr;
  }
  if (ops->ops_cnt == 0) {
    return ops;
  }
  // ops_mlayer_info_idc[ opsID ] (global) or ops_reserved_2bits  f(2)
  if (!ReadF(bb, 4, ops->ops_priority) || !ReadF(bb, 7, ops->ops_intent) ||
      !ReadF(bb, 1, ops->ops_intent_present_flag) ||
      !ReadF(bb, 1, ops->ops_ptl_present_flag) ||
      !ReadF(bb, 1, ops->ops_color_info_present_flag) ||
      !ReadF(bb, 2, ops->ops_mlayer_info_idc)) {
    return nullptr;
  }
  for (uint32_t i = 0; i < ops->ops_cnt; i++) {
    // operating_point_payload( obu_xlayer_id, opsID, i ) (Section 5.11)
    OperatingPoint op;
    // ops_data_size[ xId ][ opsID ][ i ]  leb128()
    if (!ReadLeb128(bb, op.ops_data_size)) {
      return nullptr;
    }
    size_t start_pos = get_position(bb);
    if (ops->ops_intent_present_flag && !ReadF(bb, 7, op.ops_op_intent)) {
      return nullptr;
    }
    if (ops->ops_ptl_present_flag) {
      if (global) {
        // ops_aggregate_info( opsID, i ) (Section 5.11.1)
        if (!ReadF(bb, 6, op.ops_config_idc) ||
            !ReadF(bb, 5, op.ops_aggregate_level_idx) ||
            !ReadF(bb, 1, op.ops_max_tier_flag) ||
            !ReadF(bb, 4, op.ops_max_interop)) {
          return nullptr;
        }
      } else if (!ParsePtl(bb, obu_xlayer_id, op.ptl)) {
        return nullptr;
      }
    }
    if (ops->ops_color_info_present_flag) {
      // ops_color_info( opsID, i ) (Section 5.11.4)
      if (!ReadRg(bb, 2, op.ops_color_description_idc)) {
        return nullptr;
      }
      if (op.ops_color_description_idc == 0) {
        if (!ReadF(bb, 8, op.ops_color_primaries) ||
            !ReadF(bb, 8, op.ops_transfer_characteristics) ||
            !ReadF(bb, 8, op.ops_matrix_coefficients)) {
          return nullptr;
        }
      }
      if (!ReadF(bb, 1, op.ops_full_range_flag)) {
        return nullptr;
      }
    }
    if (!ReadF(bb, 1, op.ops_decoder_model_info_for_this_op_present_flag)) {
      return nullptr;
    }
    if (op.ops_decoder_model_info_for_this_op_present_flag) {
      // ops_decoder_model_info( opsID, i ) (Section 5.11.3)
      if (!ReadUvlc(bb, op.ops_decoder_buffer_delay) ||
          !ReadUvlc(bb, op.ops_encoder_buffer_delay) ||
          !ReadF(bb, 1, op.ops_low_delay_mode_flag)) {
        return nullptr;
      }
    }
    if (!ReadF(bb, 1, op.ops_initial_display_delay_present_flag)) {
      return nullptr;
    }
    if (op.ops_initial_display_delay_present_flag &&
        !ReadF(bb, 4, op.ops_initial_display_delay_minus_1)) {
      return nullptr;
    }
    if (global) {
      if (!ReadF(bb, 31, op.ops_xlayer_map)) {
        return nullptr;
      }
      for (uint32_t j = 0; j < 31; j++) {
        if ((op.ops_xlayer_map & (1u << j)) == 0) {
          continue;
        }
        XlayerEntry entry;
        entry.xlayer_id = j;
        if (ops->ops_ptl_present_flag) {
          entry.ptl_present = true;
          if (!ParsePtl(bb, j, entry.ptl)) {
            return nullptr;
          }
        }
        uint32_t idc = ops->ops_mlayer_info_idc;
        if (idc == 1) {
          entry.mlayer_info_present = true;
          if (!ParseMlayerInfo(bb, j, entry.mlayer_info)) {
            return nullptr;
          }
        } else if (idc == 2) {
          entry.mlayer_explicit_info_flag_coded = true;
          if (!ReadF(bb, 1, entry.ops_mlayer_explicit_info_flag)) {
            return nullptr;
          }
          if (entry.ops_mlayer_explicit_info_flag) {
            entry.mlayer_info_present = true;
            if (!ParseMlayerInfo(bb, j, entry.mlayer_info)) {
              return nullptr;
            }
          } else if (!ReadF(bb, 4, entry.ops_embedded_ops_id) ||
                     !ReadF(bb, 3, entry.ops_embedded_op_index)) {
            return nullptr;
          }
        }
        op.xlayers.push_back(entry);
      }
    } else if (!ParseMlayerInfo(bb, obu_xlayer_id, op.mlayer_info)) {
      return nullptr;
    }
    // byte_alignment()
    if (!byte_alignment(bb)) {
      return nullptr;
    }
    op.opsBytes = (get_position(bb) - start_pos) >> 3U;
    ops->operating_points.push_back(op);
  }
  return ops;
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
               const Ops::SeqProfileTierLevelInfo& ptl) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "ops_seq_profile_tier_level_info[%" PRIu32 "] {",
          ptl.xlayer_id);
  indent_level = indent_level_incr(indent_level);
  FDUMP_FIELD(ptl, ops_seq_profile_idc);
  FDUMP_FIELD(ptl, ops_level_idx);
  FDUMP_FIELD(ptl, ops_tier_flag);
  FDUMP_FIELD(ptl, ops_mlayer_count);
  FDUMP_FIELD(ptl, ops_ptl_reserved_2bits);
  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}

void fdump_mlayer_info(FILE* outfp, int indent_level,
                       const Ops::MlayerInfo& info) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "ops_mlayer_info[%" PRIu32 "] {", info.xlayer_id);
  indent_level = indent_level_incr(indent_level);
  FDUMP_FIELD(info, ops_mlayer_map);
  fdump_uint32_vector(outfp, indent_level, "ops_tlayer_map",
                      info.ops_tlayer_map);
  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
}  // namespace

void Av2OperatingPointSetParser::OperatingPointSetState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "operating_point_set_obu {");
  indent_level = indent_level_incr(indent_level);
  bool global = (obu_xlayer_id == kGlobalXlayerId);

  FDUMP_FIELD(*this, ops_reset_flag);
  FDUMP_FIELD(*this, ops_id);
  FDUMP_FIELD(*this, ops_cnt);
  if (ops_cnt > 0) {
    FDUMP_FIELD(*this, ops_priority);
    FDUMP_FIELD(*this, ops_intent);
    FDUMP_FIELD(*this, ops_intent_present_flag);
    FDUMP_FIELD(*this, ops_ptl_present_flag);
    FDUMP_FIELD(*this, ops_color_info_present_flag);
    if (global) {
      FDUMP_FIELD(*this, ops_mlayer_info_idc);
    }
  }
  uint32_t index = 0;
  for (const auto& op : operating_points) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "operating_point_payload[%" PRIu32 "] {", index++);
    indent_level = indent_level_incr(indent_level);
    FDUMP_FIELD(op, ops_data_size);
    if (ops_intent_present_flag) {
      FDUMP_FIELD(op, ops_op_intent);
    }
    if (ops_ptl_present_flag) {
      if (global) {
        FDUMP_FIELD(op, ops_config_idc);
        FDUMP_FIELD(op, ops_aggregate_level_idx);
        FDUMP_FIELD(op, ops_max_tier_flag);
        FDUMP_FIELD(op, ops_max_interop);
      } else {
        fdump_ptl(outfp, indent_level, op.ptl);
      }
    }
    if (ops_color_info_present_flag) {
      FDUMP_FIELD(op, ops_color_description_idc);
      if (op.ops_color_description_idc == 0) {
        FDUMP_FIELD(op, ops_color_primaries);
        FDUMP_FIELD(op, ops_transfer_characteristics);
        FDUMP_FIELD(op, ops_matrix_coefficients);
      }
      FDUMP_FIELD(op, ops_full_range_flag);
    }
    FDUMP_FIELD(op, ops_decoder_model_info_for_this_op_present_flag);
    if (op.ops_decoder_model_info_for_this_op_present_flag) {
      FDUMP_FIELD(op, ops_decoder_buffer_delay);
      FDUMP_FIELD(op, ops_encoder_buffer_delay);
      FDUMP_FIELD(op, ops_low_delay_mode_flag);
    }
    FDUMP_FIELD(op, ops_initial_display_delay_present_flag);
    if (op.ops_initial_display_delay_present_flag) {
      FDUMP_FIELD(op, ops_initial_display_delay_minus_1);
    }
    if (global) {
      FDUMP_FIELD(op, ops_xlayer_map);
      for (const auto& entry : op.xlayers) {
        if (entry.ptl_present) {
          fdump_ptl(outfp, indent_level, entry.ptl);
        }
        if (entry.mlayer_explicit_info_flag_coded) {
          FDUMP_FIELD(entry, ops_mlayer_explicit_info_flag);
          if (!entry.ops_mlayer_explicit_info_flag) {
            FDUMP_FIELD(entry, ops_embedded_ops_id);
            FDUMP_FIELD(entry, ops_embedded_op_index);
          }
        }
        if (entry.mlayer_info_present) {
          fdump_mlayer_info(outfp, indent_level, entry.mlayer_info);
        }
      }
    } else {
      fdump_mlayer_info(outfp, indent_level, op.mlayer_info);
    }
    indent_level = indent_level_decr(indent_level);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "}");
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#undef FDUMP_FIELD
#endif  // FDUMP_DEFINE

}  // namespace av2obu
