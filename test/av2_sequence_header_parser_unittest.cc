/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_sequence_header_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2SequenceHeaderParserTest : public ::testing::Test {
 public:
  Av2SequenceHeaderParserTest() {}
  ~Av2SequenceHeaderParserTest() override {}
};

TEST_F(Av2SequenceHeaderParserTest, TestSample420) {
  // sequence_header_obu (av2.420.8bit.ivf: avmenc, 176x144, 8-bit 4:2:0)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x80, 0x0a, 0x00, 0x1d, 0xeb, 0xe3, 0xc1, 0xe6,
      0x00, 0x00, 0x00, 0xe6, 0xee, 0x68, 0x09, 0xab,
      0xf3, 0xbb, 0xf5, 0x26, 0xe6, 0x56, 0x84
      // clang-format on
  };

  // fuzzer::conv: begin
  auto sequence_header =
      Av2SequenceHeaderParser::ParseSequenceHeader(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(sequence_header != nullptr);

  EXPECT_EQ(0, sequence_header->seq_header_id);
  EXPECT_EQ(0, sequence_header->seq_profile_idc);
  EXPECT_EQ(0, sequence_header->single_picture_header_flag);
  EXPECT_EQ(0, sequence_header->seq_level_idx);
  EXPECT_EQ(0, sequence_header->seq_tier);
  EXPECT_EQ(0, sequence_header->chroma_format_idc);
  EXPECT_EQ(1, sequence_header->bit_depth_idc);
  EXPECT_EQ(0, sequence_header->seq_lcr_id);
  EXPECT_EQ(0, sequence_header->still_picture);
  EXPECT_EQ(0, sequence_header->max_tlayer_id);
  EXPECT_EQ(0, sequence_header->max_mlayer_id);
  EXPECT_EQ(0, sequence_header->monotonic_output_order_flag);
  EXPECT_EQ(7, sequence_header->frame_width_bits_minus_1);
  EXPECT_EQ(7, sequence_header->frame_height_bits_minus_1);
  EXPECT_EQ(175, sequence_header->max_frame_width_minus_1);
  EXPECT_EQ(143, sequence_header->max_frame_height_minus_1);
  EXPECT_EQ(0, sequence_header->seq_cropping_window_present_flag);
  EXPECT_EQ(0, sequence_header->seq_initial_display_delay_present_flag);
  EXPECT_EQ(0, sequence_header->decoder_model_info_present_flag);
  EXPECT_EQ(0, sequence_header->use_256x256_superblock);
  EXPECT_EQ(0, sequence_header->use_128x128_superblock);
  EXPECT_EQ(1, sequence_header->enable_sdp);
  EXPECT_EQ(1, sequence_header->enable_extended_sdp);
  EXPECT_EQ(1, sequence_header->enable_ext_partitions);
  EXPECT_EQ(1, sequence_header->enable_uneven_4way_partitions);
  EXPECT_EQ(0, sequence_header->reduce_pb_aspect_ratio);
  EXPECT_EQ(0, sequence_header->enable_ext_seg);
  EXPECT_EQ(1, sequence_header->seq_seg_info_present_flag);
  EXPECT_EQ(1, sequence_header->seq_allow_seg_info_change);
  EXPECT_EQ(0, sequence_header->enable_dip);
  EXPECT_EQ(1, sequence_header->enable_intra_edge_filter);
  EXPECT_EQ(1, sequence_header->enable_mrls);
  EXPECT_EQ(1, sequence_header->enable_cfl_intra);
  EXPECT_EQ(0, sequence_header->cfl_ds_filter_index);
  EXPECT_EQ(1, sequence_header->enable_mhccp);
  EXPECT_EQ(1, sequence_header->enable_ibp);
  EXPECT_EQ(0, sequence_header->seq_frame_motion_modes_present_flag);
  EXPECT_EQ(1, sequence_header->enable_six_param_warp_delta);
  EXPECT_EQ(1, sequence_header->enable_masked_compound);
  EXPECT_EQ(1, sequence_header->enable_ref_frame_mvs);
  EXPECT_EQ(0, sequence_header->reduced_ref_frame_mvs_mode);
  EXPECT_EQ(6, sequence_header->order_hint_bits_minus_1);
  EXPECT_EQ(1, sequence_header->enable_refmvbank);
  EXPECT_EQ(0, sequence_header->disable_drl_reorder);
  EXPECT_EQ(0, sequence_header->constrain_drl_reorder);
  EXPECT_EQ(0, sequence_header->explicit_ref_frame_map);
  EXPECT_EQ(0, sequence_header->explicit_num_ref_frames);
  EXPECT_EQ(0, sequence_header->long_term_frame_id_bits);
  EXPECT_EQ(2, sequence_header->seq_max_drl_bits_minus_1);
  EXPECT_EQ(0, sequence_header->allow_frame_max_drl_bits);
  EXPECT_EQ(2, sequence_header->seq_max_bvp_drl_bits_minus_1);
  EXPECT_EQ(0, sequence_header->allow_frame_max_bvp_drl_bits);
  EXPECT_EQ(2, sequence_header->num_same_ref_compound);
  EXPECT_EQ(1, sequence_header->enable_tip);
  EXPECT_EQ(0, sequence_header->disable_tip_output);
  EXPECT_EQ(1, sequence_header->enable_tip_hole_fill);
  EXPECT_EQ(1, sequence_header->enable_mv_traj);
  EXPECT_EQ(1, sequence_header->enable_bawp);
  EXPECT_EQ(1, sequence_header->enable_cwp);
  EXPECT_EQ(1, sequence_header->enable_imp_msk_bld);
  EXPECT_EQ(1, sequence_header->enable_df_sub_pu);
  EXPECT_EQ(0, sequence_header->enable_tip_explicit_qp);
  EXPECT_EQ(1, sequence_header->enable_opfl_refine);
  EXPECT_EQ(1, sequence_header->enable_refinemv);
  EXPECT_EQ(1, sequence_header->enable_tip_refinemv);
  EXPECT_EQ(0, sequence_header->enable_bru);
  EXPECT_EQ(1, sequence_header->enable_adaptive_mvd);
  EXPECT_EQ(1, sequence_header->enable_mvd_sign_derive);
  EXPECT_EQ(1, sequence_header->enable_flex_mvres);
  EXPECT_EQ(0, sequence_header->enable_global_motion);
  EXPECT_EQ(1, sequence_header->enable_short_refresh_frame_flags);
  EXPECT_EQ(1, sequence_header->seq_choose_screen_content_tools);
  EXPECT_EQ(1, sequence_header->seq_choose_integer_mv);
  EXPECT_EQ(1, sequence_header->enable_fsc);
  EXPECT_EQ(1, sequence_header->enable_intra_ist);
  EXPECT_EQ(1, sequence_header->enable_inter_ist);
  EXPECT_EQ(0, sequence_header->enable_chroma_dctonly);
  EXPECT_EQ(1, sequence_header->enable_inter_ddt);
  EXPECT_EQ(0, sequence_header->reduced_tx_part_set);
  EXPECT_EQ(1, sequence_header->enable_cctx);
  EXPECT_EQ(0, sequence_header->enable_tcq);
  EXPECT_EQ(0, sequence_header->choose_tcq_per_frame);
  EXPECT_EQ(0, sequence_header->enable_parity_hiding);
  EXPECT_EQ(1, sequence_header->enable_avg_cdf);
  EXPECT_EQ(0, sequence_header->avg_cdf_type);
  EXPECT_EQ(0, sequence_header->separate_uv_delta_q);
  EXPECT_EQ(1, sequence_header->equal_ac_dc_q);
  EXPECT_EQ(23, sequence_header->base_uv_ac_delta_q);
  EXPECT_EQ(0, sequence_header->uv_ac_delta_q_enabled);
  EXPECT_EQ(0, sequence_header->disable_loopfilters_across_tiles);
  EXPECT_EQ(1, sequence_header->enable_cdef);
  EXPECT_EQ(1, sequence_header->enable_gdf);
  EXPECT_EQ(0, sequence_header->gdf_unit_matches_sb_size);
  EXPECT_EQ(0, sequence_header->enable_restoration);
  EXPECT_EQ(1, sequence_header->enable_ccso);
  EXPECT_EQ(0, sequence_header->ccso_unit_matches_sb_size);
  EXPECT_EQ(1, sequence_header->cdef_on_skip_txfm_always_on);
  EXPECT_EQ(1, sequence_header->df_par_bits_minus_2);
  EXPECT_EQ(1, sequence_header->seq_tile_info_present_flag);
  EXPECT_EQ(0, sequence_header->allow_tile_info_change);
  EXPECT_EQ(0, sequence_header->film_grain_params_present);
  EXPECT_EQ(8, sequence_header->BitDepth);
  EXPECT_EQ(3, sequence_header->NumPlanes);
  EXPECT_EQ(7, sequence_header->OrderHintBits);
  EXPECT_EQ(8, sequence_header->NumRefFrames);
  ASSERT_TRUE(sequence_header->seg_info != nullptr);
  ASSERT_TRUE(sequence_header->tile_params != nullptr);
  EXPECT_EQ(1, sequence_header->tile_params->TileCols);
  EXPECT_EQ(BLOCK_64X64, sequence_header->GetSeqSbSize());
}

TEST_F(Av2SequenceHeaderParserTest, TestSampleStillPicture) {
  // sequence_header_obu (av2.still.ivf: single_picture_header_flag)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x82, 0x0a, 0x77, 0xaf, 0x8f, 0x1c, 0x39, 0xcd,
      0xe4, 0x6e, 0x64, 0x88
      // clang-format on
  };

  // fuzzer::conv: begin
  auto sequence_header =
      Av2SequenceHeaderParser::ParseSequenceHeader(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(sequence_header != nullptr);

  EXPECT_EQ(0, sequence_header->seq_header_id);
  EXPECT_EQ(0, sequence_header->seq_profile_idc);
  EXPECT_EQ(1, sequence_header->single_picture_header_flag);
  EXPECT_EQ(0, sequence_header->seq_level_idx);
  EXPECT_EQ(0, sequence_header->seq_tier);
  EXPECT_EQ(0, sequence_header->chroma_format_idc);
  EXPECT_EQ(1, sequence_header->bit_depth_idc);
  EXPECT_EQ(7, sequence_header->frame_width_bits_minus_1);
  EXPECT_EQ(7, sequence_header->frame_height_bits_minus_1);
  EXPECT_EQ(175, sequence_header->max_frame_width_minus_1);
  EXPECT_EQ(143, sequence_header->max_frame_height_minus_1);
  EXPECT_EQ(0, sequence_header->seq_cropping_window_present_flag);
  EXPECT_EQ(0, sequence_header->use_256x256_superblock);
  EXPECT_EQ(0, sequence_header->use_128x128_superblock);
  EXPECT_EQ(1, sequence_header->enable_sdp);
  EXPECT_EQ(0, sequence_header->enable_extended_sdp);
  EXPECT_EQ(1, sequence_header->enable_ext_partitions);
  EXPECT_EQ(1, sequence_header->enable_uneven_4way_partitions);
  EXPECT_EQ(0, sequence_header->reduce_pb_aspect_ratio);
  EXPECT_EQ(0, sequence_header->enable_ext_seg);
  EXPECT_EQ(0, sequence_header->seq_seg_info_present_flag);
  EXPECT_EQ(0, sequence_header->enable_dip);
  EXPECT_EQ(1, sequence_header->enable_intra_edge_filter);
  EXPECT_EQ(1, sequence_header->enable_mrls);
  EXPECT_EQ(1, sequence_header->enable_cfl_intra);
  EXPECT_EQ(0, sequence_header->cfl_ds_filter_index);
  EXPECT_EQ(1, sequence_header->enable_mhccp);
  EXPECT_EQ(1, sequence_header->enable_ibp);
  EXPECT_EQ(1, sequence_header->enable_refmvbank);
  EXPECT_EQ(0, sequence_header->disable_drl_reorder);
  EXPECT_EQ(0, sequence_header->constrain_drl_reorder);
  EXPECT_EQ(2, sequence_header->seq_max_bvp_drl_bits_minus_1);
  EXPECT_EQ(0, sequence_header->allow_frame_max_bvp_drl_bits);
  EXPECT_EQ(1, sequence_header->enable_bawp);
  EXPECT_EQ(1, sequence_header->enable_fsc);
  EXPECT_EQ(1, sequence_header->enable_intra_ist);
  EXPECT_EQ(1, sequence_header->enable_inter_ist);
  EXPECT_EQ(0, sequence_header->enable_chroma_dctonly);
  EXPECT_EQ(0, sequence_header->reduced_tx_part_set);
  EXPECT_EQ(1, sequence_header->enable_cctx);
  EXPECT_EQ(0, sequence_header->enable_tcq);
  EXPECT_EQ(0, sequence_header->choose_tcq_per_frame);
  EXPECT_EQ(0, sequence_header->enable_parity_hiding);
  EXPECT_EQ(0, sequence_header->separate_uv_delta_q);
  EXPECT_EQ(1, sequence_header->equal_ac_dc_q);
  EXPECT_EQ(23, sequence_header->base_uv_ac_delta_q);
  EXPECT_EQ(0, sequence_header->uv_ac_delta_q_enabled);
  EXPECT_EQ(0, sequence_header->disable_loopfilters_across_tiles);
  EXPECT_EQ(1, sequence_header->enable_cdef);
  EXPECT_EQ(1, sequence_header->enable_gdf);
  EXPECT_EQ(0, sequence_header->gdf_unit_matches_sb_size);
  EXPECT_EQ(0, sequence_header->enable_restoration);
  EXPECT_EQ(1, sequence_header->enable_ccso);
  EXPECT_EQ(0, sequence_header->ccso_unit_matches_sb_size);
  EXPECT_EQ(1, sequence_header->df_par_bits_minus_2);
  EXPECT_EQ(0, sequence_header->seq_tile_info_present_flag);
  EXPECT_EQ(0, sequence_header->film_grain_params_present);
  EXPECT_EQ(8, sequence_header->BitDepth);
  EXPECT_EQ(3, sequence_header->NumPlanes);
  EXPECT_EQ(0, sequence_header->OrderHintBits);
  EXPECT_EQ(2, sequence_header->NumRefFrames);
}

TEST_F(Av2SequenceHeaderParserTest, TestSample444Sb256) {
  // sequence_header_obu (av2.sb256.ivf: 256x256 superblocks)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x80, 0x0a, 0x00, 0x1d, 0xeb, 0xe3, 0xc7, 0xcc,
      0x00, 0x00, 0x01, 0xcd, 0xdc, 0xd0, 0x13, 0x57,
      0xe7, 0x77, 0xea, 0x4d, 0xcd, 0x5a, 0x40
      // clang-format on
  };

  // fuzzer::conv: begin
  auto sequence_header =
      Av2SequenceHeaderParser::ParseSequenceHeader(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(sequence_header != nullptr);

  EXPECT_EQ(0, sequence_header->seq_header_id);
  EXPECT_EQ(0, sequence_header->seq_profile_idc);
  EXPECT_EQ(0, sequence_header->single_picture_header_flag);
  EXPECT_EQ(0, sequence_header->seq_level_idx);
  EXPECT_EQ(0, sequence_header->seq_tier);
  EXPECT_EQ(0, sequence_header->chroma_format_idc);
  EXPECT_EQ(1, sequence_header->bit_depth_idc);
  EXPECT_EQ(0, sequence_header->seq_lcr_id);
  EXPECT_EQ(0, sequence_header->still_picture);
  EXPECT_EQ(0, sequence_header->max_tlayer_id);
  EXPECT_EQ(0, sequence_header->max_mlayer_id);
  EXPECT_EQ(0, sequence_header->monotonic_output_order_flag);
  EXPECT_EQ(7, sequence_header->frame_width_bits_minus_1);
  EXPECT_EQ(7, sequence_header->frame_height_bits_minus_1);
  EXPECT_EQ(175, sequence_header->max_frame_width_minus_1);
  EXPECT_EQ(143, sequence_header->max_frame_height_minus_1);
  EXPECT_EQ(0, sequence_header->seq_cropping_window_present_flag);
  EXPECT_EQ(0, sequence_header->seq_initial_display_delay_present_flag);
  EXPECT_EQ(0, sequence_header->decoder_model_info_present_flag);
  EXPECT_EQ(1, sequence_header->use_256x256_superblock);
  EXPECT_EQ(1, sequence_header->enable_sdp);
  EXPECT_EQ(1, sequence_header->enable_extended_sdp);
  EXPECT_EQ(1, sequence_header->enable_ext_partitions);
  EXPECT_EQ(1, sequence_header->enable_uneven_4way_partitions);
  EXPECT_EQ(0, sequence_header->reduce_pb_aspect_ratio);
  EXPECT_EQ(0, sequence_header->enable_ext_seg);
  EXPECT_EQ(1, sequence_header->seq_seg_info_present_flag);
  EXPECT_EQ(1, sequence_header->seq_allow_seg_info_change);
  EXPECT_EQ(0, sequence_header->enable_dip);
  EXPECT_EQ(1, sequence_header->enable_intra_edge_filter);
  EXPECT_EQ(1, sequence_header->enable_mrls);
  EXPECT_EQ(1, sequence_header->enable_cfl_intra);
  EXPECT_EQ(0, sequence_header->cfl_ds_filter_index);
  EXPECT_EQ(1, sequence_header->enable_mhccp);
  EXPECT_EQ(1, sequence_header->enable_ibp);
  EXPECT_EQ(0, sequence_header->seq_frame_motion_modes_present_flag);
  EXPECT_EQ(1, sequence_header->enable_six_param_warp_delta);
  EXPECT_EQ(1, sequence_header->enable_masked_compound);
  EXPECT_EQ(1, sequence_header->enable_ref_frame_mvs);
  EXPECT_EQ(0, sequence_header->reduced_ref_frame_mvs_mode);
  EXPECT_EQ(6, sequence_header->order_hint_bits_minus_1);
  EXPECT_EQ(1, sequence_header->enable_refmvbank);
  EXPECT_EQ(0, sequence_header->disable_drl_reorder);
  EXPECT_EQ(0, sequence_header->constrain_drl_reorder);
  EXPECT_EQ(0, sequence_header->explicit_ref_frame_map);
  EXPECT_EQ(0, sequence_header->explicit_num_ref_frames);
  EXPECT_EQ(0, sequence_header->long_term_frame_id_bits);
  EXPECT_EQ(2, sequence_header->seq_max_drl_bits_minus_1);
  EXPECT_EQ(0, sequence_header->allow_frame_max_drl_bits);
  EXPECT_EQ(2, sequence_header->seq_max_bvp_drl_bits_minus_1);
  EXPECT_EQ(0, sequence_header->allow_frame_max_bvp_drl_bits);
  EXPECT_EQ(2, sequence_header->num_same_ref_compound);
  EXPECT_EQ(1, sequence_header->enable_tip);
  EXPECT_EQ(0, sequence_header->disable_tip_output);
  EXPECT_EQ(1, sequence_header->enable_tip_hole_fill);
  EXPECT_EQ(1, sequence_header->enable_mv_traj);
  EXPECT_EQ(1, sequence_header->enable_bawp);
  EXPECT_EQ(1, sequence_header->enable_cwp);
  EXPECT_EQ(1, sequence_header->enable_imp_msk_bld);
  EXPECT_EQ(1, sequence_header->enable_df_sub_pu);
  EXPECT_EQ(0, sequence_header->enable_tip_explicit_qp);
  EXPECT_EQ(1, sequence_header->enable_opfl_refine);
  EXPECT_EQ(1, sequence_header->enable_refinemv);
  EXPECT_EQ(1, sequence_header->enable_tip_refinemv);
  EXPECT_EQ(0, sequence_header->enable_bru);
  EXPECT_EQ(1, sequence_header->enable_adaptive_mvd);
  EXPECT_EQ(1, sequence_header->enable_mvd_sign_derive);
  EXPECT_EQ(1, sequence_header->enable_flex_mvres);
  EXPECT_EQ(0, sequence_header->enable_global_motion);
  EXPECT_EQ(1, sequence_header->enable_short_refresh_frame_flags);
  EXPECT_EQ(1, sequence_header->seq_choose_screen_content_tools);
  EXPECT_EQ(1, sequence_header->seq_choose_integer_mv);
  EXPECT_EQ(1, sequence_header->enable_fsc);
  EXPECT_EQ(1, sequence_header->enable_intra_ist);
  EXPECT_EQ(1, sequence_header->enable_inter_ist);
  EXPECT_EQ(0, sequence_header->enable_chroma_dctonly);
  EXPECT_EQ(1, sequence_header->enable_inter_ddt);
  EXPECT_EQ(0, sequence_header->reduced_tx_part_set);
  EXPECT_EQ(1, sequence_header->enable_cctx);
  EXPECT_EQ(0, sequence_header->enable_tcq);
  EXPECT_EQ(0, sequence_header->choose_tcq_per_frame);
  EXPECT_EQ(0, sequence_header->enable_parity_hiding);
  EXPECT_EQ(1, sequence_header->enable_avg_cdf);
  EXPECT_EQ(0, sequence_header->avg_cdf_type);
  EXPECT_EQ(0, sequence_header->separate_uv_delta_q);
  EXPECT_EQ(1, sequence_header->equal_ac_dc_q);
  EXPECT_EQ(23, sequence_header->base_uv_ac_delta_q);
  EXPECT_EQ(0, sequence_header->uv_ac_delta_q_enabled);
  EXPECT_EQ(0, sequence_header->disable_loopfilters_across_tiles);
  EXPECT_EQ(1, sequence_header->enable_cdef);
  EXPECT_EQ(1, sequence_header->enable_gdf);
  EXPECT_EQ(0, sequence_header->gdf_unit_matches_sb_size);
  EXPECT_EQ(0, sequence_header->enable_restoration);
  EXPECT_EQ(1, sequence_header->enable_ccso);
  EXPECT_EQ(0, sequence_header->ccso_unit_matches_sb_size);
  EXPECT_EQ(1, sequence_header->cdef_on_skip_txfm_always_on);
  EXPECT_EQ(1, sequence_header->df_par_bits_minus_2);
  EXPECT_EQ(1, sequence_header->seq_tile_info_present_flag);
  EXPECT_EQ(0, sequence_header->allow_tile_info_change);
  EXPECT_EQ(0, sequence_header->film_grain_params_present);
  EXPECT_EQ(8, sequence_header->BitDepth);
  EXPECT_EQ(3, sequence_header->NumPlanes);
  EXPECT_EQ(7, sequence_header->OrderHintBits);
  EXPECT_EQ(8, sequence_header->NumRefFrames);
}

}  // namespace av2obu
