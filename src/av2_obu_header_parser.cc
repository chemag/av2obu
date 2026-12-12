/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_obu_header_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

// Parse the OBU header from the supplied buffer.
std::unique_ptr<Av2ObuHeaderParser::ObuHeaderState>
Av2ObuHeaderParser::ParseObuHeader(const uint8_t* data,
                                   size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseObuHeader(&bit_buffer);
}

bool Av2ObuHeaderParser::GetObuType(const uint8_t* data, size_t length,
                                    uint32_t& obu_type) noexcept {
  BitBuffer bit_buffer(data, length);
  auto obu_header = ParseObuHeader(&bit_buffer);
  if (obu_header == nullptr) {
    return false;
  }
  obu_type = obu_header->obu_type;
  return true;
}

std::unique_ptr<Av2ObuHeaderParser::ObuHeaderState>
Av2ObuHeaderParser::ParseObuHeader(BitBuffer* bit_buffer) noexcept {
  // AV2 obu_header() parser.
  // Section 5.2.2 ("OBU header syntax") of the AV2 spec.
  auto obu_header = std::make_unique<ObuHeaderState>();

  // obu_header_extension_flag  f(1)
  if (!ReadF(bit_buffer, 1, obu_header->obu_header_extension_flag)) {
    return nullptr;
  }

  // obu_type  f(5)
  if (!ReadF(bit_buffer, 5, obu_header->obu_type)) {
    return nullptr;
  }

  // obu_tlayer_id  f(2)
  if (!ReadF(bit_buffer, 2, obu_header->obu_tlayer_id)) {
    return nullptr;
  }

  if (obu_header->obu_header_extension_flag == 1) {
    // obu_mlayer_id  f(3)
    if (!ReadF(bit_buffer, 3, obu_header->obu_mlayer_id)) {
      return nullptr;
    }
    // obu_xlayer_id  f(5)
    if (!ReadF(bit_buffer, 5, obu_header->obu_xlayer_id)) {
      return nullptr;
    }
  } else {
    obu_header->obu_mlayer_id = 0;
    obu_header->obu_xlayer_id = (obu_header->obu_type == OBU_MSDO ||
                                 obu_header->obu_type == OBU_TEMPORAL_DELIMITER)
                                    ? kGlobalXlayerId
                                    : 0;
  }

  // Section 6.2.2: "If obu_xlayer_id is equal to GLOBAL_XLAYER_ID, it is a
  // requirement of bitstream conformance that both obu_mlayer_id and
  // obu_tlayer_id are equal to 0."
  if (obu_header->obu_xlayer_id == kGlobalXlayerId &&
      (obu_header->obu_mlayer_id != 0 || obu_header->obu_tlayer_id != 0)) {
#ifdef FPRINT_ERRORS
    fprintf(stderr,
            "invalid obu_header: obu_xlayer_id %" PRIu32
            " with obu_mlayer_id %" PRIu32 " obu_tlayer_id %" PRIu32 "\n",
            obu_header->obu_xlayer_id, obu_header->obu_mlayer_id,
            obu_header->obu_tlayer_id);
#endif  // FPRINT_ERRORS
    return nullptr;
  }

  // Section 6.2.2: "If obu_type is equal to OBU_MSDO or
  // OBU_TEMPORAL_DELIMITER, it is a requirement of bitstream conformance
  // that obu_xlayer_id is equal to GLOBAL_XLAYER_ID."
  if ((obu_header->obu_type == OBU_MSDO ||
       obu_header->obu_type == OBU_TEMPORAL_DELIMITER) &&
      obu_header->obu_xlayer_id != kGlobalXlayerId) {
#ifdef FPRINT_ERRORS
    fprintf(stderr,
            "invalid obu_header: obu_type %" PRIu32
            " with obu_xlayer_id %" PRIu32 "\n",
            obu_header->obu_type, obu_header->obu_xlayer_id);
#endif  // FPRINT_ERRORS
    return nullptr;
  }

  // Section 6.2.2: "If obu_xlayer_id is equal to GLOBAL_XLAYER_ID, it is a
  // requirement of bitstream conformance that obu_type is equal to one of
  // OBU_TEMPORAL_DELIMITER, OBU_BUFFER_REMOVAL_TIMING, OBU_METADATA_SHORT,
  // OBU_METADATA_GROUP, OBU_LAYER_CONFIGURATION_RECORD, OBU_ATLAS_SEGMENT,
  // OBU_OPERATING_POINT_SET, OBU_MSDO, or OBU_PADDING." Reserved OBU types
  // are let through: they are ignored anyway.
  if (obu_header->obu_xlayer_id == kGlobalXlayerId) {
    switch (obu_header->obu_type) {
      case OBU_TEMPORAL_DELIMITER:
      case OBU_BUFFER_REMOVAL_TIMING:
      case OBU_METADATA_SHORT:
      case OBU_METADATA_GROUP:
      case OBU_LAYER_CONFIGURATION_RECORD:
      case OBU_ATLAS_SEGMENT:
      case OBU_OPERATING_POINT_SET:
      case OBU_MSDO:
      case OBU_PADDING:
        break;
      default:
        if (obu_header->obu_type != OBU_RESERVED_0 &&
            obu_header->obu_type <= OBU_PADDING) {
#ifdef FPRINT_ERRORS
          fprintf(stderr,
                  "invalid obu_header: obu_type %" PRIu32
                  " with obu_xlayer_id GLOBAL_XLAYER_ID\n",
                  obu_header->obu_type);
#endif  // FPRINT_ERRORS
          return nullptr;
        }
        break;
    }
  }

  return obu_header;
}

#ifdef FDUMP_DEFINE
void Av2ObuHeaderParser::ObuHeaderState::fdump(FILE* outfp,
                                               int indent_level) const {
  fprintf(outfp, "obu_header {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "obu_header_extension_flag: %" PRIu32,
          obu_header_extension_flag);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "obu_type: %" PRIu32, obu_type);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "obu_tlayer_id: %" PRIu32, obu_tlayer_id);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "obu_mlayer_id: %" PRIu32, obu_mlayer_id);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "obu_xlayer_id: %" PRIu32, obu_xlayer_id);

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
