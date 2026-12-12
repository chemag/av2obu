/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_ccso_params_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"

namespace av2obu {

namespace {
// Section 7.19 ("CCSO process"): CCSO_Quant_Sz[ ccso_scale_idx ]
// [ ccso_quant_idx ].
const uint32_t kCcsoQuantSz[4][4] = {
    {16, 8, 32, 0}, {56, 40, 64, 128}, {48, 24, 96, 192}, {80, 112, 160, 256}};
// Section 5.18.7.12: Ccso_Offset[ ccso_offset_idx ].
const int32_t kCcsoOffset[8] = {0, 1, -1, 3, -3, 7, -7, -10};
}  // namespace

// Parse the CCSO params from the supplied buffer.
std::unique_ptr<Av2CcsoParamsParser::CcsoParamsState>
Av2CcsoParamsParser::ParseCcsoParams(const uint8_t* data, size_t length,
                                     const CcsoParamsInput& input) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseCcsoParams(&bit_buffer, input);
}

std::unique_ptr<Av2CcsoParamsParser::CcsoParamsState>
Av2CcsoParamsParser::ParseCcsoParams(BitBuffer* bit_buffer,
                                     const CcsoParamsInput& input) noexcept {
  // AV2 ccso_params() parser.
  // Section 5.18.7.12 ("CCSO params syntax") of the AV2 spec.
  auto ccso = std::make_unique<CcsoParamsState>();
  ccso->num_planes = input.NumPlanes;
  if (input.NumPlanes > kMaxNumPlanes) {
    return nullptr;
  }
  for (uint32_t plane = 0; plane < input.NumPlanes; plane++) {
    ccso->ccso_planes[plane] = 0;
  }
  if (input.CodedLossless || !input.enable_ccso) {
    return ccso;
  }
  ccso->read = true;
  uint32_t a = 0;
  for (uint32_t i = 0; i < input.TileCols && i < input.MiColStarts.size();
       i++) {
    a |= input.MiColStarts[i];
  }
  for (uint32_t i = 0; i < input.TileRows && i < input.MiRowStarts.size();
       i++) {
    a |= input.MiRowStarts[i];
  }
  if (input.ccso_unit_matches_sb_size) {
    ccso->CcsoLumaSizeLog2 = SbSizeMiLog2(input.SbSize) + kMiSizeLog2;
  } else if ((a & 63U) == 0) {
    ccso->CcsoLumaSizeLog2 = 8;
  } else if ((a & 31U) == 0) {
    ccso->CcsoLumaSizeLog2 = 7;
  } else {
    ccso->CcsoLumaSizeLog2 = 6;
  }
  if (input.single_picture_header_flag) {
    ccso->ccso_frame_flag = 1;
  } else {
    ccso->ccso_frame_flag_coded = true;
    // ccso_frame_flag  f(1)
    if (!ReadF(bit_buffer, 1, ccso->ccso_frame_flag)) {
      return nullptr;
    }
  }
  if (!ccso->ccso_frame_flag) {
    return ccso;
  }
  for (uint32_t plane = 0; plane < input.NumPlanes; plane++) {
    auto& params = ccso->params[plane];
    params.CcsoLumaSizeLog2 = ccso->CcsoLumaSizeLog2;
    ccso->ccso_planes_coded[plane] = 1;
    // ccso_planes[ plane ]  f(1)
    if (!ReadF(bit_buffer, 1, ccso->ccso_planes[plane])) {
      return nullptr;
    }
    params.ccso_planes = ccso->ccso_planes[plane];
    if (ccso->ccso_planes[plane]) {
      if (input.FrameIsIntra || input.FrameType == SWITCH_FRAME) {
        ccso->reuse_ccso[plane] = 0;
        ccso->sb_reuse_ccso[plane] = 0;
      } else {
        ccso->reuse_coded[plane] = 1;
        // reuse_ccso[ plane ]  f(1)
        // sb_reuse_ccso[ plane ]  f(1)
        if (!ReadF(bit_buffer, 1, ccso->reuse_ccso[plane]) ||
            !ReadF(bit_buffer, 1, ccso->sb_reuse_ccso[plane])) {
          return nullptr;
        }
      }
      if (ccso->reuse_ccso[plane] || ccso->sb_reuse_ccso[plane]) {
        ccso->ccso_ref_idx_coded[plane] = 1;
        // ccso_ref_idx[ plane ]  f(CeilLog2(NumTotalRefs))
        if (!ReadF(bit_buffer, CeilLog2(input.NumTotalRefs),
                   ccso->ccso_ref_idx[plane])) {
          return nullptr;
        }
        // Section 6.17.7: "ccso_ref_idx[plane] is less than NumTotalRefs",
        // and "SavedCcsoPlanes[ idx ][ plane ] is equal to 1".
        uint32_t ref = ccso->ccso_ref_idx[plane];
        if (ref >= input.NumTotalRefs || ref >= input.ref_ccso_params.size() ||
            input.ref_ccso_params[ref] == nullptr ||
            (*input.ref_ccso_params[ref])[plane].ccso_planes != 1) {
#ifdef FPRINT_ERRORS
          fprintf(stderr, "invalid ccso_ref_idx[%" PRIu32 "]: %" PRIu32 "\n",
                  plane, ref);
#endif  // FPRINT_ERRORS
          return nullptr;
        }
        // load_ccso_params( idx, plane ), keeping CcsoLumaSizeLog2
        params = (*input.ref_ccso_params[ref])[plane];
        params.CcsoLumaSizeLog2 = ccso->CcsoLumaSizeLog2;
        ccso->ccso_planes[plane] = params.ccso_planes;
      }
    }
    if (ccso->ccso_planes[plane] && !ccso->reuse_ccso[plane]) {
      ccso->filter_coded[plane] = 1;
      // ccso_bo_only[ plane ]  f(1)
      // ccso_scale_idx[ plane ]  f(2)
      if (!ReadF(bit_buffer, 1, params.ccso_bo_only) ||
          !ReadF(bit_buffer, 2, params.ccso_scale_idx)) {
        return nullptr;
      }
      if (params.ccso_bo_only) {
        params.ccso_quant_idx = 0;
        params.ccso_ext_filter = 0;
        params.ccso_edge_clf = 0;
      } else {
        // ccso_quant_idx[ plane ]  f(2)
        // ccso_ext_filter[ plane ]  f(3)
        if (!ReadF(bit_buffer, 2, params.ccso_quant_idx) ||
            !ReadF(bit_buffer, 3, params.ccso_ext_filter)) {
          return nullptr;
        }
        // Section 6.17.7: "It is a requirement of bitstream conformance
        // that ccso_ext_filter is not equal to 7."
        if (params.ccso_ext_filter == 7) {
#ifdef FPRINT_ERRORS
          fprintf(stderr, "invalid ccso_ext_filter: 7\n");
#endif  // FPRINT_ERRORS
          return nullptr;
        }
        uint32_t quant_step =
            kCcsoQuantSz[params.ccso_scale_idx][params.ccso_quant_idx];
        if (quant_step == 0) {
          params.ccso_edge_clf = 0;
        } else {
          ccso->ccso_edge_clf_coded[plane] = 1;
          // ccso_edge_clf[ plane ]  f(1)
          if (!ReadF(bit_buffer, 1, params.ccso_edge_clf)) {
            return nullptr;
          }
        }
      }
      // ccso_max_band_log2[ plane ]  f(2 + ccso_bo_only[ plane ])
      if (!ReadF(bit_buffer, 2 + params.ccso_bo_only,
                 params.ccso_max_band_log2)) {
        return nullptr;
      }
      // Section 6.17.7: "1 << ccso_max_band_log2 is less than or equal to
      // CCSO_BAND_NUM."
      if ((1u << params.ccso_max_band_log2) > kCcsoBandNum) {
        return nullptr;
      }
      uint32_t max_edge_interval = kCcsoInputInterval - params.ccso_edge_clf;
      if (params.ccso_bo_only) {
        max_edge_interval = 1;
      }
      uint32_t max_band = 1u << params.ccso_max_band_log2;
      for (uint32_t d0 = 0; d0 < max_edge_interval; d0++) {
        for (uint32_t d1 = 0; d1 < max_edge_interval; d1++) {
          for (uint32_t band = 0; band < max_band; band++) {
            // ccso_offset_idx  tu(7)
            uint32_t ccso_offset_idx;
            if (!ReadTu(bit_buffer, 7, ccso_offset_idx)) {
              return nullptr;
            }
            ccso->ccso_offset_idx[plane].push_back(ccso_offset_idx);
            params.CcsoFilterOffset[band][d0][d1] =
                kCcsoOffset[ccso_offset_idx] *
                static_cast<int32_t>(params.ccso_scale_idx + 1);
          }
        }
      }
    }
  }

  return ccso;
}

#ifdef FDUMP_DEFINE
void Av2CcsoParamsParser::CcsoParamsState::fdump(FILE* outfp,
                                                 int indent_level) const {
  fprintf(outfp, "ccso_params {");
  indent_level = indent_level_incr(indent_level);

  if (ccso_frame_flag_coded) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "ccso_frame_flag: %" PRIu32, ccso_frame_flag);
  }
  for (uint32_t plane = 0; plane < num_planes; plane++) {
    if (ccso_planes_coded[plane]) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "ccso_planes[%" PRIu32 "]: %" PRIu32, plane,
              ccso_planes[plane]);
    }
    if (reuse_coded[plane]) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "reuse_ccso[%" PRIu32 "]: %" PRIu32, plane,
              reuse_ccso[plane]);
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "sb_reuse_ccso[%" PRIu32 "]: %" PRIu32, plane,
              sb_reuse_ccso[plane]);
    }
    if (ccso_ref_idx_coded[plane]) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "ccso_ref_idx[%" PRIu32 "]: %" PRIu32, plane,
              ccso_ref_idx[plane]);
    }
    if (filter_coded[plane]) {
      const auto& p = params[plane];
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "ccso_bo_only[%" PRIu32 "]: %" PRIu32, plane,
              p.ccso_bo_only);
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "ccso_scale_idx[%" PRIu32 "]: %" PRIu32, plane,
              p.ccso_scale_idx);
      if (!p.ccso_bo_only) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "ccso_quant_idx[%" PRIu32 "]: %" PRIu32, plane,
                p.ccso_quant_idx);
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "ccso_ext_filter[%" PRIu32 "]: %" PRIu32, plane,
                p.ccso_ext_filter);
      }
      if (ccso_edge_clf_coded[plane]) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "ccso_edge_clf[%" PRIu32 "]: %" PRIu32, plane,
                p.ccso_edge_clf);
      }
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "ccso_max_band_log2[%" PRIu32 "]: %" PRIu32, plane,
              p.ccso_max_band_log2);
      char name[32];
      snprintf(name, sizeof(name), "ccso_offset_idx[%" PRIu32 "]", plane);
      fdump_uint32_vector(outfp, indent_level, name, ccso_offset_idx[plane]);
    }
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
