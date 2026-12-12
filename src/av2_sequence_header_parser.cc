/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_sequence_header_parser.h"

#include <stdio.h>

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"
#include "av2_seg_info_parser.h"
#include "av2_tile_info_parser.h"

namespace av2obu {

uint32_t Av2SequenceHeaderParser::SequenceHeaderState::GetSeqSbSize()
    const noexcept {
  // Section 5.18.7.6 ("Get sequence superblock size function").
  if (use_256x256_superblock) {
    return BLOCK_256X256;
  } else if (use_128x128_superblock) {
    return BLOCK_128X128;
  }
  return BLOCK_64X64;
}

// Parse the sequence header OBU from the supplied buffer.
std::unique_ptr<Av2SequenceHeaderParser::SequenceHeaderState>
Av2SequenceHeaderParser::ParseSequenceHeader(const uint8_t* data,
                                             size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseSequenceHeader(&bit_buffer);
}

std::unique_ptr<Av2SequenceHeaderParser::SequenceHeaderState>
Av2SequenceHeaderParser::ParseSequenceHeader(BitBuffer* bit_buffer) noexcept {
  // AV2 sequence_header_obu() parser.
  // Section 5.4.1 ("General sequence header OBU syntax") of the AV2 spec.
  auto sh = std::make_unique<SequenceHeaderState>();
  auto f = [bit_buffer](size_t n, uint32_t& value) {
    return ReadF(bit_buffer, n, value);
  };

  // seq_header_id  uvlc()
  if (!ReadUvlc(bit_buffer, sh->seq_header_id)) {
    return nullptr;
  }
  // Section 6.4.1: "It is a requirement of bitstream conformance that
  // seq_header_id is less than MAX_SEQ_NUM."
  if (sh->seq_header_id >= kMaxSeqNum) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid seq_header_id: %" PRIu32 "\n", sh->seq_header_id);
#endif  // FPRINT_ERRORS
    return nullptr;
  }

  // seq_profile_idc  f(5)
  if (!f(5, sh->seq_profile_idc)) {
    return nullptr;
  }
  // single_picture_header_flag  f(1)
  if (!f(1, sh->single_picture_header_flag)) {
    return nullptr;
  }
  // seq_level_idx  f(5)
  if (!f(5, sh->seq_level_idx)) {
    return nullptr;
  }
  if (sh->seq_level_idx > 3 && !sh->single_picture_header_flag) {
    // seq_tier  f(1)
    if (!f(1, sh->seq_tier)) {
      return nullptr;
    }
  } else {
    sh->seq_tier = 0;
  }
  // chroma_format_idc  uvlc()
  if (!ReadUvlc(bit_buffer, sh->chroma_format_idc)) {
    return nullptr;
  }
  // Section 6.4.1: "It is a requirement of bitstream conformance that
  // chroma_format_idc is less than or equal to 3."
  if (sh->chroma_format_idc > 3) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid chroma_format_idc: %" PRIu32 "\n",
            sh->chroma_format_idc);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  // bit_depth_idc  uvlc()
  if (!ReadUvlc(bit_buffer, sh->bit_depth_idc)) {
    return nullptr;
  }
  // Section 6.4.1: "It is a requirement of bitstream conformance that
  // bit_depth_idc is less than or equal to 1."
  if (sh->bit_depth_idc > 1) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid bit_depth_idc: %" PRIu32 "\n", sh->bit_depth_idc);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  // set_chroma_format_and_bit_depth() (Section 6.4.1)
  sh->SubsamplingX = (sh->chroma_format_idc == CHROMA_FORMAT_444) ? 0 : 1;
  sh->SubsamplingY = (sh->chroma_format_idc == CHROMA_FORMAT_444 ||
                      sh->chroma_format_idc == CHROMA_FORMAT_422)
                         ? 0
                         : 1;
  sh->BitDepth = BitDepthIdcToBitDepth(sh->bit_depth_idc);
  sh->MaxQ = (sh->bit_depth_idc == 0) ? kMaxqBits10 : kMaxqBits8;
  sh->Monochrome = (sh->chroma_format_idc == CHROMA_FORMAT_400) ? 1 : 0;
  sh->NumPlanes = sh->Monochrome ? 1 : 3;

  if (sh->single_picture_header_flag) {
    sh->seq_lcr_id = 0;
    sh->still_picture = 1;
    sh->max_tlayer_id = 0;
    sh->max_mlayer_id = 0;
    sh->SeqMaxMlayerCnt = 1;
    sh->monotonic_output_order_flag = 1;
  } else {
    // seq_lcr_id  f(3)
    if (!f(3, sh->seq_lcr_id)) {
      return nullptr;
    }
    // still_picture  f(1)
    if (!f(1, sh->still_picture)) {
      return nullptr;
    }
    // max_tlayer_id  f(2)
    if (!f(2, sh->max_tlayer_id)) {
      return nullptr;
    }
    // max_mlayer_id  f(3)
    if (!f(3, sh->max_mlayer_id)) {
      return nullptr;
    }
    if (sh->max_mlayer_id > 0) {
      // seq_max_mlayer_cnt_minus_1  f(CeilLog2(max_mlayer_id + 1))
      if (!f(CeilLog2(sh->max_mlayer_id + 1), sh->seq_max_mlayer_cnt_minus_1)) {
        return nullptr;
      }
      // Section 6.4.1: "It is a requirement of bitstream conformance that
      // the value of seq_max_mlayer_cnt_minus_1 is less than or equal to
      // max_mlayer_id."
      if (sh->seq_max_mlayer_cnt_minus_1 > sh->max_mlayer_id) {
#ifdef FPRINT_ERRORS
        fprintf(stderr, "invalid seq_max_mlayer_cnt_minus_1: %" PRIu32 "\n",
                sh->seq_max_mlayer_cnt_minus_1);
#endif  // FPRINT_ERRORS
        return nullptr;
      }
      sh->SeqMaxMlayerCnt = sh->seq_max_mlayer_cnt_minus_1 + 1;
    } else {
      sh->SeqMaxMlayerCnt = 1;
    }
    // monotonic_output_order_flag  f(1)
    if (!f(1, sh->monotonic_output_order_flag)) {
      return nullptr;
    }
  }

  // frame_width_bits_minus_1  f(4)
  if (!f(4, sh->frame_width_bits_minus_1)) {
    return nullptr;
  }
  // frame_height_bits_minus_1  f(4)
  if (!f(4, sh->frame_height_bits_minus_1)) {
    return nullptr;
  }
  // max_frame_width_minus_1  f(frame_width_bits_minus_1 + 1)
  if (!f(sh->frame_width_bits_minus_1 + 1, sh->max_frame_width_minus_1)) {
    return nullptr;
  }
  // max_frame_height_minus_1  f(frame_height_bits_minus_1 + 1)
  if (!f(sh->frame_height_bits_minus_1 + 1, sh->max_frame_height_minus_1)) {
    return nullptr;
  }
  // seq_cropping_window_present_flag  f(1)
  if (!f(1, sh->seq_cropping_window_present_flag)) {
    return nullptr;
  }
  if (sh->seq_cropping_window_present_flag) {
    // seq_cropping_win_left_offset  uvlc()
    // seq_cropping_win_right_offset  uvlc()
    // seq_cropping_win_top_offset  uvlc()
    // seq_cropping_win_bottom_offset  uvlc()
    if (!ReadUvlc(bit_buffer, sh->seq_cropping_win_left_offset) ||
        !ReadUvlc(bit_buffer, sh->seq_cropping_win_right_offset) ||
        !ReadUvlc(bit_buffer, sh->seq_cropping_win_top_offset) ||
        !ReadUvlc(bit_buffer, sh->seq_cropping_win_bottom_offset)) {
      return nullptr;
    }
    // Section 6.4.1: the offsets are at most max_frame_width_minus_1
    // (left, right) and max_frame_height_minus_1 (top, bottom).
    if (sh->seq_cropping_win_left_offset > sh->max_frame_width_minus_1 ||
        sh->seq_cropping_win_right_offset > sh->max_frame_width_minus_1 ||
        sh->seq_cropping_win_top_offset > sh->max_frame_height_minus_1 ||
        sh->seq_cropping_win_bottom_offset > sh->max_frame_height_minus_1) {
#ifdef FPRINT_ERRORS
      fprintf(stderr, "invalid sequence cropping window\n");
#endif  // FPRINT_ERRORS
      return nullptr;
    }
  }

  if (sh->single_picture_header_flag) {
    sh->decoder_model_info_present_flag = 0;
  } else {
    // seq_initial_display_delay_present_flag  f(1)
    if (!f(1, sh->seq_initial_display_delay_present_flag)) {
      return nullptr;
    }
    if (sh->seq_initial_display_delay_present_flag) {
      // seq_initial_display_delay_minus_1  f(4)
      if (!f(4, sh->seq_initial_display_delay_minus_1)) {
        return nullptr;
      }
    }
    // decoder_model_info_present_flag  f(1)
    if (!f(1, sh->decoder_model_info_present_flag)) {
      return nullptr;
    }
    if (sh->decoder_model_info_present_flag) {
      // num_units_in_decoding_tick  f(32)
      if (!f(32, sh->num_units_in_decoding_tick)) {
        return nullptr;
      }
      // seq_decoder_model_info_present_flag  f(1)
      if (!f(1, sh->seq_decoder_model_info_present_flag)) {
        return nullptr;
      }
      if (sh->seq_decoder_model_info_present_flag) {
        // seq_decoder_model_info() (Section 5.4.13)
        // decoder_buffer_delay  uvlc()
        // encoder_buffer_delay  uvlc()
        // low_delay_mode_flag  f(1)
        if (!ReadUvlc(bit_buffer, sh->decoder_buffer_delay) ||
            !ReadUvlc(bit_buffer, sh->encoder_buffer_delay) ||
            !f(1, sh->low_delay_mode_flag)) {
          return nullptr;
        }
      }
    }
  }

  // the default layer dependency maps
  for (uint32_t m_layer = 0; m_layer < kMaxNumMlayers; m_layer++) {
    for (uint32_t curr = 0; curr < kMaxNumTlayers; curr++) {
      for (uint32_t ref = 0; ref < kMaxNumTlayers; ref++) {
        sh->TLayerDependencyMap[m_layer][curr][ref] =
            (ref <= curr && curr <= sh->max_tlayer_id &&
             m_layer <= sh->max_mlayer_id)
                ? 1
                : 0;
      }
    }
  }
  for (uint32_t curr = 0; curr < kMaxNumMlayers; curr++) {
    for (uint32_t ref = 0; ref < kMaxNumMlayers; ref++) {
      sh->MLayerDependencyMap[curr][ref] =
          (ref <= curr && curr <= sh->max_mlayer_id) ? 1 : 0;
    }
  }
  if (sh->max_mlayer_id > 0) {
    // mlayer_dependency_present_flag  f(1)
    if (!f(1, sh->mlayer_dependency_present_flag)) {
      return nullptr;
    }
    if (sh->mlayer_dependency_present_flag) {
      for (uint32_t curr = 1; curr <= sh->max_mlayer_id; curr++) {
        for (int32_t ref = static_cast<int32_t>(curr); ref >= 0; ref--) {
          // mlayer_dependency_map  f(1)
          uint32_t mlayer_dependency_map;
          if (!f(1, mlayer_dependency_map)) {
            return nullptr;
          }
          sh->MLayerDependencyMap[curr][static_cast<uint32_t>(ref)] =
              mlayer_dependency_map;
        }
      }
    }
  }
  if (sh->max_tlayer_id > 0) {
    // tlayer_dependency_present_flag  f(1)
    if (!f(1, sh->tlayer_dependency_present_flag)) {
      return nullptr;
    }
    if (sh->tlayer_dependency_present_flag) {
      if (sh->max_mlayer_id > 0) {
        // multi_tlayer_dependency_map_present_flag  f(1)
        if (!f(1, sh->multi_tlayer_dependency_map_present_flag)) {
          return nullptr;
        }
      } else {
        sh->multi_tlayer_dependency_map_present_flag = 0;
      }
      for (uint32_t m_layer = 0; m_layer <= sh->max_mlayer_id; m_layer++) {
        for (uint32_t curr = 1; curr <= sh->max_tlayer_id; curr++) {
          for (int32_t ref = static_cast<int32_t>(curr); ref >= 0; ref--) {
            uint32_t uref = static_cast<uint32_t>(ref);
            if (sh->multi_tlayer_dependency_map_present_flag > 0 ||
                m_layer == 0) {
              // tlayer_dependency_map  f(1)
              uint32_t tlayer_dependency_map;
              if (!f(1, tlayer_dependency_map)) {
                return nullptr;
              }
              sh->TLayerDependencyMap[m_layer][curr][uref] =
                  tlayer_dependency_map;
            } else {
              sh->TLayerDependencyMap[m_layer][curr][uref] =
                  sh->TLayerDependencyMap[0][curr][uref];
            }
          }
        }
      }
    }
  }
  for (uint32_t mlayer_id = 0; mlayer_id < kMaxNumMlayers; mlayer_id++) {
    for (uint32_t ref = 0; ref < kMaxNumMlayers; ref++) {
      sh->MLayerPresenceMap[mlayer_id][ref] = 0;
      if (mlayer_id == ref || sh->MLayerDependencyMap[mlayer_id][ref]) {
        sh->MLayerPresenceMap[mlayer_id][ref] = 1;
        for (uint32_t dep = 0; dep < ref; dep++) {
          sh->MLayerPresenceMap[mlayer_id][dep] |=
              sh->MLayerPresenceMap[ref][dep];
        }
      }
    }
  }

  // sequence_partition_config() (Section 5.4.3)
  // use_256x256_superblock  f(1)
  if (!f(1, sh->use_256x256_superblock)) {
    return nullptr;
  }
  if (!sh->use_256x256_superblock) {
    // use_128x128_superblock  f(1)
    if (!f(1, sh->use_128x128_superblock)) {
      return nullptr;
    }
  }
  if (sh->Monochrome) {
    sh->enable_sdp = 0;
  } else {
    // enable_sdp  f(1)
    if (!f(1, sh->enable_sdp)) {
      return nullptr;
    }
  }
  if (sh->enable_sdp && !sh->single_picture_header_flag) {
    // enable_extended_sdp  f(1)
    if (!f(1, sh->enable_extended_sdp)) {
      return nullptr;
    }
  } else {
    sh->enable_extended_sdp = 0;
  }
  // enable_ext_partitions  f(1)
  if (!f(1, sh->enable_ext_partitions)) {
    return nullptr;
  }
  if (sh->enable_ext_partitions) {
    // enable_uneven_4way_partitions  f(1)
    if (!f(1, sh->enable_uneven_4way_partitions)) {
      return nullptr;
    }
  } else {
    sh->enable_uneven_4way_partitions = 0;
  }
  // reduce_pb_aspect_ratio  f(1)
  if (!f(1, sh->reduce_pb_aspect_ratio)) {
    return nullptr;
  }
  if (sh->reduce_pb_aspect_ratio) {
    // max_pb_aspect_ratio_log2_minus_1  f(1)
    if (!f(1, sh->max_pb_aspect_ratio_log2_minus_1)) {
      return nullptr;
    }
    sh->MaxPbAspectRatio = 1u << (sh->max_pb_aspect_ratio_log2_minus_1 + 1);
  } else {
    sh->MaxPbAspectRatio = 8;
  }

  // sequence_segment_config() (Section 5.4.4)
  // enable_ext_seg  f(1)
  if (!f(1, sh->enable_ext_seg)) {
    return nullptr;
  }
  sh->MaxSegments = sh->enable_ext_seg ? 16 : 8;
  // seq_seg_info_present_flag  f(1)
  if (!f(1, sh->seq_seg_info_present_flag)) {
    return nullptr;
  }
  if (sh->seq_seg_info_present_flag) {
    // seq_allow_seg_info_change  f(1)
    if (!f(1, sh->seq_allow_seg_info_change)) {
      return nullptr;
    }
    // seg_info( MaxSegments )
    sh->seg_info = Av2SegInfoParser::ParseSegInfo(bit_buffer, sh->MaxSegments);
    if (sh->seg_info == nullptr) {
      return nullptr;
    }
  }

  // sequence_intra_config() (Section 5.4.5)
  // enable_dip  f(1)
  // enable_intra_edge_filter  f(1)
  // enable_mrls  f(1)
  // enable_cfl_intra  f(1)
  if (!f(1, sh->enable_dip) || !f(1, sh->enable_intra_edge_filter) ||
      !f(1, sh->enable_mrls) || !f(1, sh->enable_cfl_intra)) {
    return nullptr;
  }
  if (sh->Monochrome) {
    sh->cfl_ds_filter_index = 0;
  } else {
    // cfl_ds_filter_index  f(2)
    if (!f(2, sh->cfl_ds_filter_index)) {
      return nullptr;
    }
  }
  // enable_mhccp  f(1)
  // enable_ibp  f(1)
  if (!f(1, sh->enable_mhccp) || !f(1, sh->enable_ibp)) {
    return nullptr;
  }

  // sequence_inter_config() (Section 5.4.6)
  if (sh->single_picture_header_flag) {
    sh->seq_enabled_motion_modes.fill(0);
    sh->enable_six_param_warp_delta = 0;
    sh->enable_masked_compound = 0;
    sh->enable_ref_frame_mvs = 0;
    sh->reduced_ref_frame_mvs_mode = 0;
    sh->OrderHintBits = 0;
    sh->enable_opfl_refine = REFINE_NONE;
    // enable_refmvbank  f(1)
    // disable_drl_reorder  f(1)
    if (!f(1, sh->enable_refmvbank) || !f(1, sh->disable_drl_reorder)) {
      return nullptr;
    }
    if (sh->disable_drl_reorder) {
      sh->DrlReorder = 0;  // DRL_REORDER_DISABLED
    } else {
      // constrain_drl_reorder  f(1)
      if (!f(1, sh->constrain_drl_reorder)) {
        return nullptr;
      }
      // DRL_REORDER_CONSTRAINT : DRL_REORDER_ALWAYS
      sh->DrlReorder = sh->constrain_drl_reorder ? 1 : 2;
    }
    // seq_max_bvp_drl_bits_minus_1  ns(MAX_REF_BV_STACK_SIZE - 1)
    // allow_frame_max_bvp_drl_bits  f(1)
    // enable_bawp  f(1)
    if (!ReadNs(bit_buffer, kMaxRefBvStackSize - 1,
                sh->seq_max_bvp_drl_bits_minus_1) ||
        !f(1, sh->allow_frame_max_bvp_drl_bits) || !f(1, sh->enable_bawp)) {
      return nullptr;
    }
    sh->enable_mv_traj = 0;
    sh->enable_imp_msk_bld = 0;
    sh->NumRefFrames = 2;
    sh->long_term_frame_id_bits = 0;
  } else {
    uint32_t motion_mode_enabled = 0;
    for (uint32_t mode = kInterIntra; mode < kMotionModes; mode++) {
      // seq_enabled_motion_modes[ mode ]  f(1)
      if (!f(1, sh->seq_enabled_motion_modes[mode])) {
        return nullptr;
      }
      motion_mode_enabled |= sh->seq_enabled_motion_modes[mode];
    }
    if (motion_mode_enabled) {
      // seq_frame_motion_modes_present_flag  f(1)
      if (!f(1, sh->seq_frame_motion_modes_present_flag)) {
        return nullptr;
      }
    } else {
      sh->seq_frame_motion_modes_present_flag = 0;
    }
    if (sh->seq_enabled_motion_modes[kDeltaWarp]) {
      // enable_six_param_warp_delta  f(1)
      if (!f(1, sh->enable_six_param_warp_delta)) {
        return nullptr;
      }
    } else {
      sh->enable_six_param_warp_delta = 0;
    }
    // enable_masked_compound  f(1)
    // enable_ref_frame_mvs  f(1)
    if (!f(1, sh->enable_masked_compound) || !f(1, sh->enable_ref_frame_mvs)) {
      return nullptr;
    }
    if (sh->enable_ref_frame_mvs) {
      // reduced_ref_frame_mvs_mode  f(1)
      if (!f(1, sh->reduced_ref_frame_mvs_mode)) {
        return nullptr;
      }
    } else {
      sh->reduced_ref_frame_mvs_mode = 0;
    }
    // order_hint_bits_minus_1  f(4)
    if (!f(4, sh->order_hint_bits_minus_1)) {
      return nullptr;
    }
    sh->OrderHintBits = sh->order_hint_bits_minus_1 + 1;
    // enable_refmvbank  f(1)
    // disable_drl_reorder  f(1)
    if (!f(1, sh->enable_refmvbank) || !f(1, sh->disable_drl_reorder)) {
      return nullptr;
    }
    if (sh->disable_drl_reorder) {
      sh->DrlReorder = 0;  // DRL_REORDER_DISABLED
    } else {
      // constrain_drl_reorder  f(1)
      if (!f(1, sh->constrain_drl_reorder)) {
        return nullptr;
      }
      // DRL_REORDER_CONSTRAINT : DRL_REORDER_ALWAYS
      sh->DrlReorder = sh->constrain_drl_reorder ? 1 : 2;
    }
    // explicit_ref_frame_map  f(1)
    // explicit_num_ref_frames  f(1)
    if (!f(1, sh->explicit_ref_frame_map) ||
        !f(1, sh->explicit_num_ref_frames)) {
      return nullptr;
    }
    if (sh->explicit_num_ref_frames) {
      // num_ref_frames_minus_1  f(4)
      if (!f(4, sh->num_ref_frames_minus_1)) {
        return nullptr;
      }
      sh->NumRefFrames = sh->num_ref_frames_minus_1 + 1;
    } else {
      sh->NumRefFrames = 8;
    }
    // long_term_frame_id_bits  f(3)
    if (!f(3, sh->long_term_frame_id_bits)) {
      return nullptr;
    }
    // seq_max_drl_bits_minus_1  ns(MAX_REF_MV_STACK_SIZE - 1)
    // allow_frame_max_drl_bits  f(1)
    // seq_max_bvp_drl_bits_minus_1  ns(MAX_REF_BV_STACK_SIZE - 1)
    // allow_frame_max_bvp_drl_bits  f(1)
    // num_same_ref_compound  f(2)
    // enable_tip  f(1)
    if (!ReadNs(bit_buffer, kMaxRefMvStackSize - 1,
                sh->seq_max_drl_bits_minus_1) ||
        !f(1, sh->allow_frame_max_drl_bits) ||
        !ReadNs(bit_buffer, kMaxRefBvStackSize - 1,
                sh->seq_max_bvp_drl_bits_minus_1) ||
        !f(1, sh->allow_frame_max_bvp_drl_bits) ||
        !f(2, sh->num_same_ref_compound) || !f(1, sh->enable_tip)) {
      return nullptr;
    }
    if (sh->enable_tip) {
      // disable_tip_output  f(1)
      // enable_tip_hole_fill  f(1)
      if (!f(1, sh->disable_tip_output) || !f(1, sh->enable_tip_hole_fill)) {
        return nullptr;
      }
      sh->EnableTipOutput = sh->disable_tip_output ? 0 : 1;
    } else {
      sh->enable_tip_hole_fill = 0;
      sh->EnableTipOutput = 0;
    }
    // enable_mv_traj  f(1)
    // enable_bawp  f(1)
    // enable_cwp  f(1)
    // enable_imp_msk_bld  f(1)
    // enable_df_sub_pu  f(1)
    if (!f(1, sh->enable_mv_traj) || !f(1, sh->enable_bawp) ||
        !f(1, sh->enable_cwp) || !f(1, sh->enable_imp_msk_bld) ||
        !f(1, sh->enable_df_sub_pu)) {
      return nullptr;
    }
    if (sh->EnableTipOutput && sh->enable_df_sub_pu) {
      // enable_tip_explicit_qp  f(1)
      if (!f(1, sh->enable_tip_explicit_qp)) {
        return nullptr;
      }
    } else {
      sh->enable_tip_explicit_qp = 0;
    }
    // enable_opfl_refine  f(2)
    // enable_refinemv  f(1)
    if (!f(2, sh->enable_opfl_refine) || !f(1, sh->enable_refinemv)) {
      return nullptr;
    }
    if (sh->enable_tip &&
        (sh->enable_opfl_refine != REFINE_NONE || sh->enable_refinemv)) {
      // enable_tip_refinemv  f(1)
      if (!f(1, sh->enable_tip_refinemv)) {
        return nullptr;
      }
    } else {
      sh->enable_tip_refinemv = 0;
    }
    // enable_bru  f(1)
    // enable_adaptive_mvd  f(1)
    // enable_mvd_sign_derive  f(1)
    // enable_flex_mvres  f(1)
    if (!f(1, sh->enable_bru) || !f(1, sh->enable_adaptive_mvd) ||
        !f(1, sh->enable_mvd_sign_derive) || !f(1, sh->enable_flex_mvres)) {
      return nullptr;
    }
    // (single_picture_header_flag is 0 here)
    // enable_global_motion  f(1)
    // enable_short_refresh_frame_flags  f(1)
    if (!f(1, sh->enable_global_motion) ||
        !f(1, sh->enable_short_refresh_frame_flags)) {
      return nullptr;
    }
  }
  sh->ActiveNumRefFrames = std::min(kRefsPerFrame, sh->NumRefFrames);

  // sequence_scc_config() (Section 5.4.7)
  if (sh->single_picture_header_flag) {
    sh->seq_force_screen_content_tools = kSelectScreenContentTools;
    sh->seq_force_integer_mv = kSelectIntegerMv;
  } else {
    // seq_choose_screen_content_tools  f(1)
    if (!f(1, sh->seq_choose_screen_content_tools)) {
      return nullptr;
    }
    if (sh->seq_choose_screen_content_tools) {
      sh->seq_force_screen_content_tools = kSelectScreenContentTools;
    } else {
      // seq_force_screen_content_tools  f(1)
      if (!f(1, sh->seq_force_screen_content_tools)) {
        return nullptr;
      }
    }
    if (sh->seq_force_screen_content_tools > 0) {
      // seq_choose_integer_mv  f(1)
      if (!f(1, sh->seq_choose_integer_mv)) {
        return nullptr;
      }
      if (sh->seq_choose_integer_mv) {
        sh->seq_force_integer_mv = kSelectIntegerMv;
      } else {
        // seq_force_integer_mv  f(1)
        if (!f(1, sh->seq_force_integer_mv)) {
          return nullptr;
        }
      }
    } else {
      sh->seq_force_integer_mv = kSelectIntegerMv;
    }
  }

  // sequence_transform_quant_entropy_config() (Section 5.4.8)
  // enable_fsc  f(1)
  if (!f(1, sh->enable_fsc)) {
    return nullptr;
  }
  if (sh->enable_fsc) {
    sh->enable_idtx_intra = 1;
  } else {
    // enable_idtx_intra  f(1)
    if (!f(1, sh->enable_idtx_intra)) {
      return nullptr;
    }
  }
  // enable_intra_ist  f(1)
  // enable_inter_ist  f(1)
  if (!f(1, sh->enable_intra_ist) || !f(1, sh->enable_inter_ist)) {
    return nullptr;
  }
  if (sh->Monochrome) {
    sh->enable_chroma_dctonly = 0;
  } else {
    // enable_chroma_dctonly  f(1)
    if (!f(1, sh->enable_chroma_dctonly)) {
      return nullptr;
    }
  }
  if (!sh->single_picture_header_flag) {
    // enable_inter_ddt  f(1)
    if (!f(1, sh->enable_inter_ddt)) {
      return nullptr;
    }
  }
  // reduced_tx_part_set  f(1)
  if (!f(1, sh->reduced_tx_part_set)) {
    return nullptr;
  }
  if (sh->Monochrome) {
    sh->enable_cctx = 0;
  } else {
    // enable_cctx  f(1)
    if (!f(1, sh->enable_cctx)) {
      return nullptr;
    }
  }
  // enable_tcq  f(1)
  if (!f(1, sh->enable_tcq)) {
    return nullptr;
  }
  if (sh->enable_tcq && !sh->single_picture_header_flag) {
    // choose_tcq_per_frame  f(1)
    if (!f(1, sh->choose_tcq_per_frame)) {
      return nullptr;
    }
  } else {
    sh->choose_tcq_per_frame = 0;
  }
  if (sh->enable_tcq && !sh->choose_tcq_per_frame) {
    sh->enable_parity_hiding = 0;
  } else {
    // enable_parity_hiding  f(1)
    if (!f(1, sh->enable_parity_hiding)) {
      return nullptr;
    }
  }
  if (sh->single_picture_header_flag) {
    sh->enable_avg_cdf = 1;
    sh->avg_cdf_type = 1;
  } else {
    // enable_avg_cdf  f(1)
    if (!f(1, sh->enable_avg_cdf)) {
      return nullptr;
    }
    if (sh->enable_avg_cdf) {
      // avg_cdf_type  f(1)
      if (!f(1, sh->avg_cdf_type)) {
        return nullptr;
      }
    }
  }
  if (sh->Monochrome) {
    sh->separate_uv_delta_q = 0;
  } else {
    // separate_uv_delta_q  f(1)
    if (!f(1, sh->separate_uv_delta_q)) {
      return nullptr;
    }
  }
  sh->BaseYDcDeltaQ = 0;
  sh->BaseUVDcDeltaQ = 0;
  sh->BaseUVAcDeltaQ = 0;
  // equal_ac_dc_q  f(1)
  if (!f(1, sh->equal_ac_dc_q)) {
    return nullptr;
  }
  if (!sh->equal_ac_dc_q) {
    // base_y_dc_delta_q  f(5)
    // y_dc_delta_q_enabled  f(1)
    if (!f(5, sh->base_y_dc_delta_q) || !f(1, sh->y_dc_delta_q_enabled)) {
      return nullptr;
    }
    sh->BaseYDcDeltaQ =
        kDeltaDcquantMin + static_cast<int32_t>(sh->base_y_dc_delta_q);
  }
  if (!sh->Monochrome) {
    if (!sh->equal_ac_dc_q) {
      // base_uv_dc_delta_q  f(5)
      // uv_dc_delta_q_enabled  f(1)
      if (!f(5, sh->base_uv_dc_delta_q) || !f(1, sh->uv_dc_delta_q_enabled)) {
        return nullptr;
      }
      sh->BaseUVDcDeltaQ =
          kDeltaDcquantMin + static_cast<int32_t>(sh->base_uv_dc_delta_q);
    }
    // base_uv_ac_delta_q  f(5)
    // uv_ac_delta_q_enabled  f(1)
    if (!f(5, sh->base_uv_ac_delta_q) || !f(1, sh->uv_ac_delta_q_enabled)) {
      return nullptr;
    }
    sh->BaseUVAcDeltaQ =
        kDeltaDcquantMin + static_cast<int32_t>(sh->base_uv_ac_delta_q);
    if (sh->equal_ac_dc_q) {
      sh->BaseUVDcDeltaQ = sh->BaseUVAcDeltaQ;
    }
  }

  // sequence_filter_config() (Section 5.4.10)
  // disable_loopfilters_across_tiles  f(1)
  // enable_cdef  f(1)
  // enable_gdf  f(1)
  if (!f(1, sh->disable_loopfilters_across_tiles) || !f(1, sh->enable_cdef) ||
      !f(1, sh->enable_gdf)) {
    return nullptr;
  }
  if (sh->enable_gdf && sh->GetSeqSbSize() == BLOCK_64X64) {
    // gdf_unit_matches_sb_size  f(1)
    if (!f(1, sh->gdf_unit_matches_sb_size)) {
      return nullptr;
    }
  } else {
    sh->gdf_unit_matches_sb_size = 0;
  }
  // enable_restoration  f(1)
  if (!f(1, sh->enable_restoration)) {
    return nullptr;
  }
  if (sh->enable_restoration) {
    // lr_tools_disable[ 0 ][ RESTORE_PC_WIENER ]  f(1)
    // lr_tools_disable[ 0 ][ RESTORE_WIENER_NONSEP ]  f(1)
    if (!f(1, sh->lr_tools_disable[0][RESTORE_PC_WIENER]) ||
        !f(1, sh->lr_tools_disable[0][RESTORE_WIENER_NONSEP])) {
      return nullptr;
    }
    sh->lr_tools_disable[1][RESTORE_PC_WIENER] = 1;
    // lr_tools_uv_present  f(1)
    if (!f(1, sh->lr_tools_uv_present)) {
      return nullptr;
    }
    if (sh->lr_tools_uv_present) {
      // lr_tools_disable[ 1 ][ RESTORE_WIENER_NONSEP ]  f(1)
      if (!f(1, sh->lr_tools_disable[1][RESTORE_WIENER_NONSEP])) {
        return nullptr;
      }
    } else {
      sh->lr_tools_disable[1][RESTORE_WIENER_NONSEP] =
          sh->lr_tools_disable[0][RESTORE_WIENER_NONSEP];
    }
  }
  // enable_ccso  f(1)
  if (!f(1, sh->enable_ccso)) {
    return nullptr;
  }
  if (sh->enable_ccso) {
    // ccso_unit_matches_sb_size  f(1)
    if (!f(1, sh->ccso_unit_matches_sb_size)) {
      return nullptr;
    }
  } else {
    sh->ccso_unit_matches_sb_size = 0;
  }
  if (sh->single_picture_header_flag) {
    sh->CdefOnSkipTxfm = CDEF_ON_SKIP_TXFM_ADAPTIVE;
  } else {
    // cdef_on_skip_txfm_always_on  f(1)
    if (!f(1, sh->cdef_on_skip_txfm_always_on)) {
      return nullptr;
    }
    if (sh->cdef_on_skip_txfm_always_on) {
      sh->CdefOnSkipTxfm = CDEF_ON_SKIP_TXFM_ALWAYS_ON;
    } else {
      // cdef_on_skip_txfm_disabled  f(1)
      if (!f(1, sh->cdef_on_skip_txfm_disabled)) {
        return nullptr;
      }
      sh->CdefOnSkipTxfm = sh->cdef_on_skip_txfm_disabled
                               ? CDEF_ON_SKIP_TXFM_DISABLED
                               : CDEF_ON_SKIP_TXFM_ADAPTIVE;
    }
  }
  // df_par_bits_minus_2  f(2)
  if (!f(2, sh->df_par_bits_minus_2)) {
    return nullptr;
  }

  // sequence_tile_config() (Section 5.4.2)
  // seq_tile_info_present_flag  f(1)
  if (!f(1, sh->seq_tile_info_present_flag)) {
    return nullptr;
  }
  if (sh->seq_tile_info_present_flag) {
    // allow_tile_info_change  f(1)
    if (!f(1, sh->allow_tile_info_change)) {
      return nullptr;
    }
    // tile_params( max_frame_width_minus_1 + 1,
    //     max_frame_height_minus_1 + 1, seqSbSize, seqSbSize, 0 )
    Av2TileInfoParser::TileParamsInput input;
    input.frame_width = sh->max_frame_width_minus_1 + 1;
    input.frame_height = sh->max_frame_height_minus_1 + 1;
    input.uniform_sb_size = sh->GetSeqSbSize();
    input.sb_size = sh->GetSeqSbSize();
    input.is_bridge = 0;
    input.seq_level_idx = sh->seq_level_idx;
    input.seq_tier = sh->seq_tier;
    sh->tile_params = Av2TileInfoParser::ParseTileParams(bit_buffer, input);
    if (sh->tile_params == nullptr) {
      return nullptr;
    }
  }

  // film_grain_params_present  f(1)
  if (!f(1, sh->film_grain_params_present)) {
    return nullptr;
  }

  return sh;
}

#ifdef FDUMP_DEFINE
namespace {
void fdump_field(FILE* outfp, int indent_level, const char* name,
                 uint32_t value) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "%s: %" PRIu32, name, value);
}
}  // namespace

void Av2SequenceHeaderParser::SequenceHeaderState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "sequence_header_obu {");
  indent_level = indent_level_incr(indent_level);
#define FDUMP_FIELD(field) fdump_field(outfp, indent_level, #field, field)

  FDUMP_FIELD(seq_header_id);
  FDUMP_FIELD(seq_profile_idc);
  FDUMP_FIELD(single_picture_header_flag);
  FDUMP_FIELD(seq_level_idx);
  FDUMP_FIELD(seq_tier);
  FDUMP_FIELD(chroma_format_idc);
  FDUMP_FIELD(bit_depth_idc);
  if (!single_picture_header_flag) {
    FDUMP_FIELD(seq_lcr_id);
    FDUMP_FIELD(still_picture);
    FDUMP_FIELD(max_tlayer_id);
    FDUMP_FIELD(max_mlayer_id);
    if (max_mlayer_id > 0) {
      FDUMP_FIELD(seq_max_mlayer_cnt_minus_1);
    }
    FDUMP_FIELD(monotonic_output_order_flag);
  }
  FDUMP_FIELD(frame_width_bits_minus_1);
  FDUMP_FIELD(frame_height_bits_minus_1);
  FDUMP_FIELD(max_frame_width_minus_1);
  FDUMP_FIELD(max_frame_height_minus_1);
  FDUMP_FIELD(seq_cropping_window_present_flag);
  if (seq_cropping_window_present_flag) {
    FDUMP_FIELD(seq_cropping_win_left_offset);
    FDUMP_FIELD(seq_cropping_win_right_offset);
    FDUMP_FIELD(seq_cropping_win_top_offset);
    FDUMP_FIELD(seq_cropping_win_bottom_offset);
  }
  if (!single_picture_header_flag) {
    FDUMP_FIELD(seq_initial_display_delay_present_flag);
    if (seq_initial_display_delay_present_flag) {
      FDUMP_FIELD(seq_initial_display_delay_minus_1);
    }
    FDUMP_FIELD(decoder_model_info_present_flag);
    if (decoder_model_info_present_flag) {
      FDUMP_FIELD(num_units_in_decoding_tick);
      FDUMP_FIELD(seq_decoder_model_info_present_flag);
      if (seq_decoder_model_info_present_flag) {
        FDUMP_FIELD(decoder_buffer_delay);
        FDUMP_FIELD(encoder_buffer_delay);
        FDUMP_FIELD(low_delay_mode_flag);
      }
    }
  }
  if (max_mlayer_id > 0) {
    FDUMP_FIELD(mlayer_dependency_present_flag);
  }
  if (max_tlayer_id > 0) {
    FDUMP_FIELD(tlayer_dependency_present_flag);
    if (tlayer_dependency_present_flag && max_mlayer_id > 0) {
      FDUMP_FIELD(multi_tlayer_dependency_map_present_flag);
    }
  }
  if (mlayer_dependency_present_flag) {
    for (uint32_t curr = 1; curr <= max_mlayer_id; curr++) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "MLayerDependencyMap[%" PRIu32 "] {", curr);
      for (uint32_t ref = 0; ref <= curr; ref++) {
        fprintf(outfp, " %" PRIu32, MLayerDependencyMap[curr][ref]);
      }
      fprintf(outfp, " }");
    }
  }
  if (tlayer_dependency_present_flag) {
    for (uint32_t m_layer = 0; m_layer <= max_mlayer_id; m_layer++) {
      for (uint32_t curr = 1; curr <= max_tlayer_id; curr++) {
        fdump_indent_level(outfp, indent_level);
        fprintf(outfp, "TLayerDependencyMap[%" PRIu32 "][%" PRIu32 "] {",
                m_layer, curr);
        for (uint32_t ref = 0; ref <= curr; ref++) {
          fprintf(outfp, " %" PRIu32, TLayerDependencyMap[m_layer][curr][ref]);
        }
        fprintf(outfp, " }");
      }
    }
  }

  // sequence_partition_config()
  FDUMP_FIELD(use_256x256_superblock);
  if (!use_256x256_superblock) {
    FDUMP_FIELD(use_128x128_superblock);
  }
  FDUMP_FIELD(enable_sdp);
  FDUMP_FIELD(enable_extended_sdp);
  FDUMP_FIELD(enable_ext_partitions);
  FDUMP_FIELD(enable_uneven_4way_partitions);
  FDUMP_FIELD(reduce_pb_aspect_ratio);
  if (reduce_pb_aspect_ratio) {
    FDUMP_FIELD(max_pb_aspect_ratio_log2_minus_1);
  }

  // sequence_segment_config()
  FDUMP_FIELD(enable_ext_seg);
  FDUMP_FIELD(seq_seg_info_present_flag);
  if (seq_seg_info_present_flag) {
    FDUMP_FIELD(seq_allow_seg_info_change);
    if (seg_info != nullptr) {
      fdump_indent_level(outfp, indent_level);
      seg_info->fdump(outfp, indent_level);
    }
  }

  // sequence_intra_config()
  FDUMP_FIELD(enable_dip);
  FDUMP_FIELD(enable_intra_edge_filter);
  FDUMP_FIELD(enable_mrls);
  FDUMP_FIELD(enable_cfl_intra);
  FDUMP_FIELD(cfl_ds_filter_index);
  FDUMP_FIELD(enable_mhccp);
  FDUMP_FIELD(enable_ibp);

  // sequence_inter_config()
  if (!single_picture_header_flag) {
    fdump_uint32_array(outfp, indent_level, "seq_enabled_motion_modes",
                       seq_enabled_motion_modes.data() + kInterIntra,
                       kMotionModes - kInterIntra);
    FDUMP_FIELD(seq_frame_motion_modes_present_flag);
    FDUMP_FIELD(enable_six_param_warp_delta);
    FDUMP_FIELD(enable_masked_compound);
    FDUMP_FIELD(enable_ref_frame_mvs);
    FDUMP_FIELD(reduced_ref_frame_mvs_mode);
    FDUMP_FIELD(order_hint_bits_minus_1);
  }
  FDUMP_FIELD(enable_refmvbank);
  FDUMP_FIELD(disable_drl_reorder);
  if (!disable_drl_reorder) {
    FDUMP_FIELD(constrain_drl_reorder);
  }
  if (!single_picture_header_flag) {
    FDUMP_FIELD(explicit_ref_frame_map);
    FDUMP_FIELD(explicit_num_ref_frames);
    if (explicit_num_ref_frames) {
      FDUMP_FIELD(num_ref_frames_minus_1);
    }
    FDUMP_FIELD(long_term_frame_id_bits);
    FDUMP_FIELD(seq_max_drl_bits_minus_1);
    FDUMP_FIELD(allow_frame_max_drl_bits);
  }
  FDUMP_FIELD(seq_max_bvp_drl_bits_minus_1);
  FDUMP_FIELD(allow_frame_max_bvp_drl_bits);
  if (single_picture_header_flag) {
    FDUMP_FIELD(enable_bawp);
  } else {
    FDUMP_FIELD(num_same_ref_compound);
    FDUMP_FIELD(enable_tip);
    if (enable_tip) {
      FDUMP_FIELD(disable_tip_output);
      FDUMP_FIELD(enable_tip_hole_fill);
    }
    FDUMP_FIELD(enable_mv_traj);
    FDUMP_FIELD(enable_bawp);
    FDUMP_FIELD(enable_cwp);
    FDUMP_FIELD(enable_imp_msk_bld);
    FDUMP_FIELD(enable_df_sub_pu);
    FDUMP_FIELD(enable_tip_explicit_qp);
    FDUMP_FIELD(enable_opfl_refine);
    FDUMP_FIELD(enable_refinemv);
    FDUMP_FIELD(enable_tip_refinemv);
    FDUMP_FIELD(enable_bru);
    FDUMP_FIELD(enable_adaptive_mvd);
    FDUMP_FIELD(enable_mvd_sign_derive);
    FDUMP_FIELD(enable_flex_mvres);
    FDUMP_FIELD(enable_global_motion);
    FDUMP_FIELD(enable_short_refresh_frame_flags);

    // sequence_scc_config()
    FDUMP_FIELD(seq_choose_screen_content_tools);
    if (!seq_choose_screen_content_tools) {
      FDUMP_FIELD(seq_force_screen_content_tools);
    }
    if (seq_force_screen_content_tools > 0) {
      FDUMP_FIELD(seq_choose_integer_mv);
      if (!seq_choose_integer_mv) {
        FDUMP_FIELD(seq_force_integer_mv);
      }
    }
  }

  // sequence_transform_quant_entropy_config()
  FDUMP_FIELD(enable_fsc);
  if (!enable_fsc) {
    FDUMP_FIELD(enable_idtx_intra);
  }
  FDUMP_FIELD(enable_intra_ist);
  FDUMP_FIELD(enable_inter_ist);
  FDUMP_FIELD(enable_chroma_dctonly);
  if (!single_picture_header_flag) {
    FDUMP_FIELD(enable_inter_ddt);
  }
  FDUMP_FIELD(reduced_tx_part_set);
  FDUMP_FIELD(enable_cctx);
  FDUMP_FIELD(enable_tcq);
  FDUMP_FIELD(choose_tcq_per_frame);
  FDUMP_FIELD(enable_parity_hiding);
  if (!single_picture_header_flag) {
    FDUMP_FIELD(enable_avg_cdf);
    if (enable_avg_cdf) {
      FDUMP_FIELD(avg_cdf_type);
    }
  }
  FDUMP_FIELD(separate_uv_delta_q);
  FDUMP_FIELD(equal_ac_dc_q);
  if (!equal_ac_dc_q) {
    FDUMP_FIELD(base_y_dc_delta_q);
    FDUMP_FIELD(y_dc_delta_q_enabled);
  }
  if (!Monochrome) {
    if (!equal_ac_dc_q) {
      FDUMP_FIELD(base_uv_dc_delta_q);
      FDUMP_FIELD(uv_dc_delta_q_enabled);
    }
    FDUMP_FIELD(base_uv_ac_delta_q);
    FDUMP_FIELD(uv_ac_delta_q_enabled);
  }

  // sequence_filter_config()
  FDUMP_FIELD(disable_loopfilters_across_tiles);
  FDUMP_FIELD(enable_cdef);
  FDUMP_FIELD(enable_gdf);
  FDUMP_FIELD(gdf_unit_matches_sb_size);
  FDUMP_FIELD(enable_restoration);
  if (enable_restoration) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "lr_tools_disable[0] { %" PRIu32 " %" PRIu32 " }",
            lr_tools_disable[0][RESTORE_PC_WIENER],
            lr_tools_disable[0][RESTORE_WIENER_NONSEP]);
    FDUMP_FIELD(lr_tools_uv_present);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "lr_tools_disable[1] { %" PRIu32 " %" PRIu32 " }",
            lr_tools_disable[1][RESTORE_PC_WIENER],
            lr_tools_disable[1][RESTORE_WIENER_NONSEP]);
  }
  FDUMP_FIELD(enable_ccso);
  FDUMP_FIELD(ccso_unit_matches_sb_size);
  if (!single_picture_header_flag) {
    FDUMP_FIELD(cdef_on_skip_txfm_always_on);
    if (!cdef_on_skip_txfm_always_on) {
      FDUMP_FIELD(cdef_on_skip_txfm_disabled);
    }
  }
  FDUMP_FIELD(df_par_bits_minus_2);

  // sequence_tile_config()
  FDUMP_FIELD(seq_tile_info_present_flag);
  if (seq_tile_info_present_flag) {
    FDUMP_FIELD(allow_tile_info_change);
    if (tile_params != nullptr) {
      fdump_indent_level(outfp, indent_level);
      tile_params->fdump(outfp, indent_level);
    }
  }

  FDUMP_FIELD(film_grain_params_present);

  // derived values
  FDUMP_FIELD(BitDepth);
  FDUMP_FIELD(NumPlanes);
  FDUMP_FIELD(OrderHintBits);
  FDUMP_FIELD(NumRefFrames);
#undef FDUMP_FIELD

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
