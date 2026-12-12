/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <array>
#include <memory>

#include "av2_common.h"
#include "av2_seg_info_parser.h"
#include "av2_tile_info_parser.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out a sequence header OBU (`sequence_header_obu()`, as
// defined in Section 5.4.1 of the AV2 spec), with all its sub-structures:
// the partition, segment, intra, inter, screen content, transform quant
// entropy, filter, and tile configs (Sections 5.4.2 to 5.4.10), and the
// decoder model info (Section 5.4.13).
class Av2SequenceHeaderParser {
 public:
  // The parsed state of the sequence header OBU. It is saved by
  // seq_header_id (save_sequence_header()), and loaded by the frame headers
  // (load_sequence_header()).
  struct SequenceHeaderState {
    SequenceHeaderState() = default;
    ~SequenceHeaderState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    SequenceHeaderState(const SequenceHeaderState&) = delete;
    SequenceHeaderState(SequenceHeaderState&&) = delete;
    SequenceHeaderState& operator=(const SequenceHeaderState&) = delete;
    SequenceHeaderState& operator=(SequenceHeaderState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // get_seq_sb_size() (Section 5.18.7.6)
    uint32_t GetSeqSbSize() const noexcept;

    // sequence_header_obu() (Section 5.4.1)
    uint32_t seq_header_id = 0;
    uint32_t seq_profile_idc = 0;
    uint32_t single_picture_header_flag = 0;
    uint32_t seq_level_idx = 0;
    uint32_t seq_tier = 0;
    uint32_t chroma_format_idc = 0;
    uint32_t bit_depth_idc = 0;
    uint32_t seq_lcr_id = 0;
    uint32_t still_picture = 0;
    uint32_t max_tlayer_id = 0;
    uint32_t max_mlayer_id = 0;
    uint32_t seq_max_mlayer_cnt_minus_1 = 0;
    uint32_t monotonic_output_order_flag = 0;
    uint32_t frame_width_bits_minus_1 = 0;
    uint32_t frame_height_bits_minus_1 = 0;
    uint32_t max_frame_width_minus_1 = 0;
    uint32_t max_frame_height_minus_1 = 0;
    uint32_t seq_cropping_window_present_flag = 0;
    uint32_t seq_cropping_win_left_offset = 0;
    uint32_t seq_cropping_win_right_offset = 0;
    uint32_t seq_cropping_win_top_offset = 0;
    uint32_t seq_cropping_win_bottom_offset = 0;
    uint32_t seq_initial_display_delay_present_flag = 0;
    uint32_t seq_initial_display_delay_minus_1 = 0;
    uint32_t decoder_model_info_present_flag = 0;
    uint32_t num_units_in_decoding_tick = 0;
    uint32_t seq_decoder_model_info_present_flag = 0;
    // seq_decoder_model_info() (Section 5.4.13)
    uint32_t decoder_buffer_delay = 0;
    uint32_t encoder_buffer_delay = 0;
    uint32_t low_delay_mode_flag = 0;
    uint32_t mlayer_dependency_present_flag = 0;
    uint32_t tlayer_dependency_present_flag = 0;
    uint32_t multi_tlayer_dependency_map_present_flag = 0;

    // sequence_partition_config() (Section 5.4.3)
    uint32_t use_256x256_superblock = 0;
    uint32_t use_128x128_superblock = 0;
    uint32_t enable_sdp = 0;
    uint32_t enable_extended_sdp = 0;
    uint32_t enable_ext_partitions = 0;
    uint32_t enable_uneven_4way_partitions = 0;
    uint32_t reduce_pb_aspect_ratio = 0;
    uint32_t max_pb_aspect_ratio_log2_minus_1 = 0;

    // sequence_segment_config() (Section 5.4.4)
    uint32_t enable_ext_seg = 0;
    uint32_t seq_seg_info_present_flag = 0;
    uint32_t seq_allow_seg_info_change = 0;
    // seg_info( MaxSegments ) (SeqFeatureEnabled, SeqFeatureData)
    std::unique_ptr<struct Av2SegInfoParser::SegInfoState> seg_info;

    // sequence_intra_config() (Section 5.4.5)
    uint32_t enable_dip = 0;
    uint32_t enable_intra_edge_filter = 0;
    uint32_t enable_mrls = 0;
    uint32_t enable_cfl_intra = 0;
    uint32_t cfl_ds_filter_index = 0;
    uint32_t enable_mhccp = 0;
    uint32_t enable_ibp = 0;

    // sequence_inter_config() (Section 5.4.6)
    std::array<uint32_t, kMotionModes> seq_enabled_motion_modes = {};
    uint32_t seq_frame_motion_modes_present_flag = 0;
    uint32_t enable_six_param_warp_delta = 0;
    uint32_t enable_masked_compound = 0;
    uint32_t enable_ref_frame_mvs = 0;
    uint32_t reduced_ref_frame_mvs_mode = 0;
    uint32_t order_hint_bits_minus_1 = 0;
    uint32_t enable_refmvbank = 0;
    uint32_t disable_drl_reorder = 0;
    uint32_t constrain_drl_reorder = 0;
    uint32_t explicit_ref_frame_map = 0;
    uint32_t explicit_num_ref_frames = 0;
    uint32_t num_ref_frames_minus_1 = 0;
    uint32_t long_term_frame_id_bits = 0;
    uint32_t seq_max_drl_bits_minus_1 = 0;
    uint32_t allow_frame_max_drl_bits = 0;
    uint32_t seq_max_bvp_drl_bits_minus_1 = 0;
    uint32_t allow_frame_max_bvp_drl_bits = 0;
    uint32_t num_same_ref_compound = 0;
    uint32_t enable_tip = 0;
    uint32_t disable_tip_output = 0;
    uint32_t enable_tip_hole_fill = 0;
    uint32_t enable_mv_traj = 0;
    uint32_t enable_bawp = 0;
    uint32_t enable_cwp = 0;
    uint32_t enable_imp_msk_bld = 0;
    uint32_t enable_df_sub_pu = 0;
    uint32_t enable_tip_explicit_qp = 0;
    uint32_t enable_opfl_refine = 0;
    uint32_t enable_refinemv = 0;
    uint32_t enable_tip_refinemv = 0;
    uint32_t enable_bru = 0;
    uint32_t enable_adaptive_mvd = 0;
    uint32_t enable_mvd_sign_derive = 0;
    uint32_t enable_flex_mvres = 0;
    uint32_t enable_global_motion = 0;
    uint32_t enable_short_refresh_frame_flags = 0;

    // sequence_scc_config() (Section 5.4.7)
    uint32_t seq_choose_screen_content_tools = 0;
    uint32_t seq_force_screen_content_tools = 0;
    uint32_t seq_choose_integer_mv = 0;
    uint32_t seq_force_integer_mv = 0;

    // sequence_transform_quant_entropy_config() (Section 5.4.8)
    uint32_t enable_fsc = 0;
    uint32_t enable_idtx_intra = 0;
    uint32_t enable_intra_ist = 0;
    uint32_t enable_inter_ist = 0;
    uint32_t enable_chroma_dctonly = 0;
    uint32_t enable_inter_ddt = 0;
    uint32_t reduced_tx_part_set = 0;
    uint32_t enable_cctx = 0;
    uint32_t enable_tcq = 0;
    uint32_t choose_tcq_per_frame = 0;
    uint32_t enable_parity_hiding = 0;
    uint32_t enable_avg_cdf = 0;
    uint32_t avg_cdf_type = 0;
    uint32_t separate_uv_delta_q = 0;
    uint32_t equal_ac_dc_q = 0;
    uint32_t base_y_dc_delta_q = 0;
    uint32_t y_dc_delta_q_enabled = 0;
    uint32_t base_uv_dc_delta_q = 0;
    uint32_t uv_dc_delta_q_enabled = 0;
    uint32_t base_uv_ac_delta_q = 0;
    uint32_t uv_ac_delta_q_enabled = 0;

    // sequence_filter_config() (Section 5.4.10)
    uint32_t disable_loopfilters_across_tiles = 0;
    uint32_t enable_cdef = 0;
    uint32_t enable_gdf = 0;
    uint32_t gdf_unit_matches_sb_size = 0;
    uint32_t enable_restoration = 0;
    // lr_tools_disable[ plane > 0 ][ RESTORE_* ]
    std::array<std::array<uint32_t, RESTORE_SWITCHABLE_TYPES>, 2>
        lr_tools_disable = {};
    uint32_t lr_tools_uv_present = 0;
    uint32_t enable_ccso = 0;
    uint32_t ccso_unit_matches_sb_size = 0;
    uint32_t cdef_on_skip_txfm_always_on = 0;
    uint32_t cdef_on_skip_txfm_disabled = 0;
    uint32_t df_par_bits_minus_2 = 0;

    // sequence_tile_config() (Section 5.4.2)
    uint32_t seq_tile_info_present_flag = 0;
    uint32_t allow_tile_info_change = 0;
    std::unique_ptr<struct Av2TileInfoParser::TileParamsState> tile_params;

    uint32_t film_grain_params_present = 0;

    // derived values
    uint32_t SubsamplingX = 0;
    uint32_t SubsamplingY = 0;
    uint32_t Monochrome = 0;
    uint32_t NumPlanes = 0;
    uint32_t BitDepth = 0;
    uint32_t MaxQ = 0;
    uint32_t SeqMaxMlayerCnt = 0;
    uint32_t MaxPbAspectRatio = 0;
    uint32_t MaxSegments = 0;
    uint32_t OrderHintBits = 0;
    uint32_t NumRefFrames = 0;
    uint32_t ActiveNumRefFrames = 0;
    uint32_t DrlReorder = 0;
    uint32_t EnableTipOutput = 0;
    uint32_t CdefOnSkipTxfm = 0;
    int32_t BaseYDcDeltaQ = 0;
    int32_t BaseUVDcDeltaQ = 0;
    int32_t BaseUVAcDeltaQ = 0;
    // TLayerDependencyMap[ mLayer ][ currTLayer ][ refTLayer ],
    // MLayerDependencyMap[ currLayer ][ refLayer ], and
    // MLayerPresenceMap[ mlayerId ][ refMlayer ]
    std::array<std::array<std::array<uint32_t, kMaxNumTlayers>, kMaxNumTlayers>,
               kMaxNumMlayers>
        TLayerDependencyMap = {};
    std::array<std::array<uint32_t, kMaxNumMlayers>, kMaxNumMlayers>
        MLayerDependencyMap = {};
    std::array<std::array<uint32_t, kMaxNumMlayers>, kMaxNumMlayers>
        MLayerPresenceMap = {};
  };

  // Parse the sequence header OBU from the supplied buffer.
  static std::unique_ptr<SequenceHeaderState> ParseSequenceHeader(
      const uint8_t* data, size_t length) noexcept;
  static std::unique_ptr<SequenceHeaderState> ParseSequenceHeader(
      BitBuffer* bit_buffer) noexcept;
};

}  // namespace av2obu
