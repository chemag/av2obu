/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_atlas_segment_info_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

namespace {
// Section 6.9.6 ("Atlas basic info semantics"), which Sections 6.9.3.2 and
// 6.9.4 refer to for the enhanced and the multistream atlas: "It is a
// requirement of bitstream conformance that ats_num_atlas_segments_minus_1
// is less than MAX_NUM_ATLAS_SEGMENTS."
bool CheckNumAtlasSegments(uint32_t num_atlas_segments_minus_1) noexcept {
  if (num_atlas_segments_minus_1 >= kMaxNumAtlasSegments) {
#ifdef FPRINT_ERRORS
    fprintf(stderr,
            "invalid ats_num_atlas_segments_minus_1: %" PRIu32
            " (must be less than %" PRIu32 ")\n",
            num_atlas_segments_minus_1, kMaxNumAtlasSegments);
#endif  // FPRINT_ERRORS
    return false;
  }
  return true;
}
}  // namespace

// Parse the atlas segment info OBU from the supplied buffer.
std::unique_ptr<Av2AtlasSegmentInfoParser::AtlasSegmentInfoState>
Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
    const uint8_t* data, size_t length, uint32_t obu_xlayer_id) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseAtlasSegmentInfo(&bit_buffer, obu_xlayer_id);
}

std::unique_ptr<Av2AtlasSegmentInfoParser::AtlasSegmentInfoState>
Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
    BitBuffer* bb, uint32_t obu_xlayer_id) noexcept {
  // AV2 atlas_segment_info_obu() parser.
  // Section 5.9 ("Atlas segment info OBU syntax") of the AV2 spec.
  auto ats = std::make_unique<AtlasSegmentInfoState>();

  // atlas_segment_id[ obu_xlayer_id ]  f(3)
  // ats_atlas_segment_mode_idc[ xAId ]  uvlc()
  if (!ReadF(bb, 3, ats->atlas_segment_id) ||
      !ReadUvlc(bb, ats->ats_atlas_segment_mode_idc)) {
    return nullptr;
  }
  uint32_t mode = ats->ats_atlas_segment_mode_idc;
  // Section 6.9: the multistream modes are only allowed in the global
  // extended layer
  if ((mode == MULTISTREAM_ATLAS || mode == MULTISTREAM_ALPHA_ATLAS) &&
      obu_xlayer_id != kGlobalXlayerId) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid ats_atlas_segment_mode_idc: %" PRIu32 "\n", mode);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  if (mode == ENHANCED_ATLAS) {
    // ats_region_info( xAId ) (Section 5.9.2.1)
    if (!ReadUvlc(bb, ats->ats_num_region_columns_minus_1)) {
      return nullptr;
    }
    // Section 6.9.3.1: "It is a requirement of bitstream conformance that
    // ats_num_region_columns_minus_1 is less than MAX_ATLAS_COLS."
    if (ats->ats_num_region_columns_minus_1 >= kMaxAtlasCols) {
#ifdef FPRINT_ERRORS
      fprintf(stderr,
              "invalid ats_num_region_columns_minus_1: %" PRIu32
              " (must be less than %" PRIu32 ")\n",
              ats->ats_num_region_columns_minus_1, kMaxAtlasCols);
#endif  // FPRINT_ERRORS
      return nullptr;
    }
    if (!ReadUvlc(bb, ats->ats_num_region_rows_minus_1)) {
      return nullptr;
    }
    // Section 6.9.3.1: "It is a requirement of bitstream conformance that
    // ats_num_region_rows_minus_1 is less than MAX_ATLAS_ROWS."
    if (ats->ats_num_region_rows_minus_1 >= kMaxAtlasRows) {
#ifdef FPRINT_ERRORS
      fprintf(stderr,
              "invalid ats_num_region_rows_minus_1: %" PRIu32
              " (must be less than %" PRIu32 ")\n",
              ats->ats_num_region_rows_minus_1, kMaxAtlasRows);
#endif  // FPRINT_ERRORS
      return nullptr;
    }
    if (!ReadF(bb, 1, ats->ats_uniform_spacing_flag)) {
      return nullptr;
    }
    // at most MAX_ATLAS_COLS x MAX_ATLAS_ROWS (4096) regions
    uint32_t cols = ats->ats_num_region_columns_minus_1 + 1;
    uint32_t rows = ats->ats_num_region_rows_minus_1 + 1;
    // NumRegionsInAtlas[ xAId ]
    uint32_t num_regions = cols * rows;
    if (!ats->ats_uniform_spacing_flag) {
      ats->ats_column_width_minus_1.reserve(cols);
      ats->ats_row_height_minus_1.reserve(rows);
      for (uint32_t i = 0; i < cols; i++) {
        uint32_t v;
        if (!ReadUvlc(bb, v)) {
          return nullptr;
        }
        ats->ats_column_width_minus_1.push_back(v);
        ats->AtlasWidth += uint64_t{v} + 1;
      }
      for (uint32_t i = 0; i < rows; i++) {
        uint32_t v;
        if (!ReadUvlc(bb, v)) {
          return nullptr;
        }
        ats->ats_row_height_minus_1.push_back(v);
        ats->AtlasHeight += uint64_t{v} + 1;
      }
    } else {
      if (!ReadUvlc(bb, ats->ats_region_width_minus_1) ||
          !ReadUvlc(bb, ats->ats_region_height_minus_1)) {
        return nullptr;
      }
      ats->AtlasWidth = (uint64_t{ats->ats_region_width_minus_1} + 1) * cols;
      ats->AtlasHeight = (uint64_t{ats->ats_region_height_minus_1} + 1) * rows;
    }
    // ats_region_to_segment_mapping( xAId ) (Section 5.9.2.2)
    if (!ReadF(bb, 1, ats->ats_single_region_per_atlas_segment_flag)) {
      return nullptr;
    }
    if (!ats->ats_single_region_per_atlas_segment_flag) {
      if (!ReadUvlc(bb, ats->num_atlas_segments_minus_1) ||
          !CheckNumAtlasSegments(ats->num_atlas_segments_minus_1)) {
        return nullptr;
      }
      ats->region_segments.reserve(ats->num_atlas_segments_minus_1 + 1);
      for (uint32_t i = 0; i <= ats->num_atlas_segments_minus_1; i++) {
        RegionSegment segment;
        if (!ReadUvlc(bb, segment.ats_top_left_region_column) ||
            !ReadUvlc(bb, segment.ats_top_left_region_row) ||
            !ReadUvlc(bb, segment.ats_bottom_right_region_column_off) ||
            !ReadUvlc(bb, segment.ats_bottom_right_region_row_off)) {
          return nullptr;
        }
        ats->region_segments.push_back(segment);
      }
    } else {
      // Section 6.9.3.2: "If ats_single_region_per_atlas_segment_flag[ xAId ]
      // is equal to 1, it is a requirement of bitstream conformance that
      // NumRegionsInAtlas[ xAId ] is less than or equal to
      // MAX_NUM_ATLAS_SEGMENTS."
      if (num_regions > kMaxNumAtlasSegments) {
#ifdef FPRINT_ERRORS
        fprintf(stderr,
                "invalid NumRegionsInAtlas: %" PRIu32
                " (must be at most %" PRIu32
                " with ats_single_region_per_atlas_segment_flag)\n",
                num_regions, kMaxNumAtlasSegments);
#endif  // FPRINT_ERRORS
        return nullptr;
      }
      ats->num_atlas_segments_minus_1 = num_regions - 1;
    }
    ats->NumSegments = ats->num_atlas_segments_minus_1 + 1;
  } else if (mode == BASIC_ATLAS) {
    // ats_basic_info( xAId ) (Section 5.9.5)
    if (!ReadF(bb, 1, ats->ats_stream_id_present) ||
        !ReadUvlc(bb, ats->width) || !ReadUvlc(bb, ats->height) ||
        !ReadUvlc(bb, ats->num_atlas_segments_minus_1) ||
        !CheckNumAtlasSegments(ats->num_atlas_segments_minus_1)) {
      return nullptr;
    }
    ats->AtlasWidth = ats->width;
    ats->AtlasHeight = ats->height;
    ats->segments.reserve(ats->num_atlas_segments_minus_1 + 1);
    for (uint32_t i = 0; i <= ats->num_atlas_segments_minus_1; i++) {
      Segment segment;
      if (ats->ats_stream_id_present &&
          !ReadF(bb, 5, segment.input_stream_id)) {
        return nullptr;
      }
      if (!ReadUvlc(bb, segment.top_left_pos_x) ||
          !ReadUvlc(bb, segment.top_left_pos_y) ||
          !ReadUvlc(bb, segment.width) || !ReadUvlc(bb, segment.height)) {
        return nullptr;
      }
      ats->segments.push_back(segment);
    }
    ats->NumSegments = ats->num_atlas_segments_minus_1 + 1;
  } else if (mode == SINGLE_ATLAS) {
    ats->NumSegments = 1;
    if (!ReadUvlc(bb, ats->ats_nominal_width_minus_1) ||
        !ReadUvlc(bb, ats->ats_nominal_height_minus_1)) {
      return nullptr;
    }
  } else if (mode == MULTISTREAM_ATLAS || mode == MULTISTREAM_ALPHA_ATLAS) {
    // ats_multistream_info( xlayerId, xAId ) (Section 5.9.3), and
    // ats_multistream_with_alpha_info( xlayerId, xAId ) (Section 5.9.4)
    bool alpha = (mode == MULTISTREAM_ALPHA_ATLAS);
    if (!ReadUvlc(bb, ats->width) || !ReadUvlc(bb, ats->height) ||
        !ReadUvlc(bb, ats->num_atlas_segments_minus_1) ||
        !CheckNumAtlasSegments(ats->num_atlas_segments_minus_1)) {
      return nullptr;
    }
    ats->AtlasWidth = ats->width;
    ats->AtlasHeight = ats->height;
    if (alpha && !ReadF(bb, 1, ats->ats_msi_alpha_segments_present_flag)) {
      return nullptr;
    }
    if (!ReadF(bb, 1, ats->ats_msi_background_info_present_flag)) {
      return nullptr;
    }
    if (ats->ats_msi_background_info_present_flag) {
      if (!ReadF(bb, 8, ats->ats_msi_background_red_value) ||
          !ReadF(bb, 8, ats->ats_msi_background_green_value) ||
          !ReadF(bb, 8, ats->ats_msi_background_blue_value)) {
        return nullptr;
      }
    }
    ats->segments.reserve(ats->num_atlas_segments_minus_1 + 1);
    for (uint32_t i = 0; i <= ats->num_atlas_segments_minus_1; i++) {
      Segment segment;
      if (!ReadF(bb, 5, segment.input_stream_id) ||
          !ReadUvlc(bb, segment.top_left_pos_x) ||
          !ReadUvlc(bb, segment.top_left_pos_y) ||
          !ReadUvlc(bb, segment.width) || !ReadUvlc(bb, segment.height)) {
        return nullptr;
      }
      if (alpha && ats->ats_msi_alpha_segments_present_flag &&
          i != ats->num_atlas_segments_minus_1) {
        if (!ReadF(bb, 1, segment.alpha_segment_flag)) {
          return nullptr;
        }
      }
      ats->segments.push_back(segment);
    }
    ats->NumSegments = ats->num_atlas_segments_minus_1 + 1;
  } else {
    // reserved ats_atlas_segment_mode_idc: the number of segments is not
    // defined
    report_unimplemented("ats_atlas_segment_mode_idc (reserved value)",
                         "atlas_segment_info_obu()");
    return nullptr;
  }

  // ats_label_segment_info( obu_xlayer_id, xAId, numSegments ) (Section
  // 5.9.1)
  if (!ReadF(bb, 1, ats->ats_signaled_atlas_segment_ids_flag)) {
    return nullptr;
  }
  // NumSegments is at most MAX_NUM_ATLAS_SEGMENTS (256) in every mode. With
  // ats_signaled_atlas_segment_ids_flag equal to 0 the ids are not coded,
  // and the loop reads no bits: the vector is filled with the inferred ids
  // (ats_atlas_segment_id[ i ] = i), for API stability.
  ats->ats_atlas_segment_id.reserve(ats->NumSegments);
  for (uint32_t i = 0; i < ats->NumSegments; i++) {
    uint32_t id = i;
    if (ats->ats_signaled_atlas_segment_ids_flag && !ReadF(bb, 8, id)) {
      return nullptr;
    }
    ats->ats_atlas_segment_id.push_back(id);
  }
  return ats;
}

#ifdef FDUMP_DEFINE
void Av2AtlasSegmentInfoParser::AtlasSegmentInfoState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "atlas_segment_info_obu {");
  indent_level = indent_level_incr(indent_level);
#define FDUMP_FIELD(field)                                  \
  do {                                                      \
    fdump_indent_level(outfp, indent_level);                \
    fprintf(outfp, #field ": %" PRIu32, (uint32_t)(field)); \
  } while (0)

  FDUMP_FIELD(atlas_segment_id);
  FDUMP_FIELD(ats_atlas_segment_mode_idc);
  uint32_t mode = ats_atlas_segment_mode_idc;
  if (mode == ENHANCED_ATLAS) {
    FDUMP_FIELD(ats_num_region_columns_minus_1);
    FDUMP_FIELD(ats_num_region_rows_minus_1);
    FDUMP_FIELD(ats_uniform_spacing_flag);
    if (!ats_uniform_spacing_flag) {
      fdump_uint32_vector(outfp, indent_level, "ats_column_width_minus_1",
                          ats_column_width_minus_1);
      fdump_uint32_vector(outfp, indent_level, "ats_row_height_minus_1",
                          ats_row_height_minus_1);
    } else {
      FDUMP_FIELD(ats_region_width_minus_1);
      FDUMP_FIELD(ats_region_height_minus_1);
    }
    FDUMP_FIELD(ats_single_region_per_atlas_segment_flag);
    if (!ats_single_region_per_atlas_segment_flag) {
      FDUMP_FIELD(num_atlas_segments_minus_1);
      for (const auto& segment : region_segments) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp,
                "region_segment { %" PRIu32 " %" PRIu32 " %" PRIu32 " %" PRIu32
                " }",
                segment.ats_top_left_region_column,
                segment.ats_top_left_region_row,
                segment.ats_bottom_right_region_column_off,
                segment.ats_bottom_right_region_row_off);
      }
    }
  } else if (mode == SINGLE_ATLAS) {
    FDUMP_FIELD(ats_nominal_width_minus_1);
    FDUMP_FIELD(ats_nominal_height_minus_1);
  } else {
    if (mode == BASIC_ATLAS) {
      FDUMP_FIELD(ats_stream_id_present);
    }
    FDUMP_FIELD(width);
    FDUMP_FIELD(height);
    FDUMP_FIELD(num_atlas_segments_minus_1);
    if (mode == MULTISTREAM_ALPHA_ATLAS) {
      FDUMP_FIELD(ats_msi_alpha_segments_present_flag);
    }
    if (mode != BASIC_ATLAS) {
      FDUMP_FIELD(ats_msi_background_info_present_flag);
      if (ats_msi_background_info_present_flag) {
        FDUMP_FIELD(ats_msi_background_red_value);
        FDUMP_FIELD(ats_msi_background_green_value);
        FDUMP_FIELD(ats_msi_background_blue_value);
      }
    }
    for (const auto& segment : segments) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp,
              "segment { input_stream_id: %" PRIu32 " pos: %" PRIu32 " %" PRIu32
              " size: %" PRIu32 " %" PRIu32 " alpha: %" PRIu32 " }",
              segment.input_stream_id, segment.top_left_pos_x,
              segment.top_left_pos_y, segment.width, segment.height,
              segment.alpha_segment_flag);
    }
  }
  FDUMP_FIELD(ats_signaled_atlas_segment_ids_flag);
  fdump_uint32_vector(outfp, indent_level, "ats_atlas_segment_id",
                      ats_atlas_segment_id);
#undef FDUMP_FIELD

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
