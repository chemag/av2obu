/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <array>
#include <memory>
#include <vector>

#include "av2_ccso_params_parser.h"
#include "av2_common.h"
#include "av2_filter_params_parser.h"
#include "av2_global_motion_params_parser.h"
#include "av2_lr_params_parser.h"
#include "av2_multi_frame_header_parser.h"
#include "av2_quantization_params_parser.h"
#include "av2_segmentation_params_parser.h"
#include "av2_sequence_header_parser.h"
#include "av2_tile_info_parser.h"
#include "rtc_common.h"

namespace av2obu {

struct Av2XlayerContext;

// The state of a reference frame slot (Section 7.23, "Reference frame update
// process"), restricted to the values that header parsing needs: no frame
// store, motion vectors, segment ids, or CDFs.
struct Av2RefFrameState {
  uint32_t RefValid = 0;
  uint32_t RefCounter = 0;
  uint32_t RefFrameType = 0;
  // RESTRICTED_OH (-1) after a restricted prediction switch frame
  int32_t RefOrderHint = 0;
  uint32_t RefOrderHintLsbs = 0;
  uint32_t RefFrameWidth = 0;
  uint32_t RefFrameHeight = 0;
  uint32_t RefMiCols = 0;
  uint32_t RefMiRows = 0;
  uint32_t RefBaseQIdx = 0;
  int32_t RefDeltaQUAc = 0;
  int32_t RefDeltaQVAc = 0;
  int32_t RefLongTermId = -1;
  uint32_t RefTLayerId = 0;
  uint32_t RefMLayerId = 0;
  uint32_t RefImplicitOutputFrame = 0;
  uint32_t RefImmediateOutputFrame = 0;
  // RefNumTotalRefs, SavedGmParams, and SavedOrderHints
  Av2GlobalMotionParamsParser::GmRefState gm;
  // RefFrameFiltersOn, RefNumFilterClasses, and RefFrameLrWienerNs
  Av2LrParamsParser::LrRefState lr;
  // save_ccso_params( i, plane )
  std::array<Av2CcsoParamsParser::CcsoPlaneParams, kMaxNumPlanes> ccso;
};

// A class for parsing out a frame header (`frame_header( isFirst )` and
// `frame_header_info()`, as defined in Sections 5.18.1 and 5.18.2 of the AV2
// spec), with all its sub-structures.
class Av2FrameHeaderParser {
 public:
  // The parsed state of the frame header.
  struct FrameHeaderState {
    FrameHeaderState() = default;
    ~FrameHeaderState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    FrameHeaderState(const FrameHeaderState&) = delete;
    FrameHeaderState(FrameHeaderState&&) = delete;
    FrameHeaderState& operator=(const FrameHeaderState&) = delete;
    FrameHeaderState& operator=(FrameHeaderState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // inputs (the OBU header)
    uint32_t obu_type = 0;
    uint32_t obu_tlayer_id = 0;
    uint32_t obu_mlayer_id = 0;
    // the sequence header loaded by the frame header
    std::shared_ptr<struct Av2SequenceHeaderParser::SequenceHeaderState>
        sequence_header;
    // the multi frame header cur_mfh_id (nullptr if cur_mfh_id is 0)
    std::shared_ptr<struct Av2MultiFrameHeaderParser::MultiFrameHeaderState>
        multi_frame_header;

    // frame_header_info() (Section 5.18.2)
    uint32_t cur_mfh_id = 0;
    uint32_t seq_header_id_in_frame_header = 0;
    uint32_t bridge_frame_ref_idx = 0;
    uint32_t frame_to_show_map_idx = 0;
    uint32_t derive_sef_order_hint = 0;
    uint32_t sef_order_hint = 0;
    uint32_t restricted_prediction_switch = 0;
    uint32_t frame_is_inter = 0;
    uint32_t long_term_id_plus_1 = 0;
    uint32_t num_key_ref_frames = 0;
    std::vector<uint32_t> ref_long_term_id;
    uint32_t immediate_output_frame = 0;
    uint32_t implicit_output_frame = 0;
    uint32_t frame_size_override_flag = 0;
    uint32_t order_hint = 0;
    uint32_t signal_primary_ref_frame = 0;
    uint32_t disable_cross_frame_cdf_init = 0;
    uint32_t primary_ref_frame = kPrimaryRefNone;
    // the coded primary_ref_frame (if signal_primary_ref_frame)
    uint32_t primary_ref_frame_coded = 0;
    uint32_t bridge_frame_overwrite_flag = 0;
    uint32_t frame_to_refresh = 0;
    uint32_t has_refresh_frame_flags = 0;
    uint32_t refresh_frame_flags = 0;
    // frame_size(), frame_size_with_refs(), frame_size_with_bridge()
    uint32_t frame_width_minus_1 = 0;
    uint32_t frame_height_minus_1 = 0;
    uint32_t bridge_frame_width_minus_1 = 0;
    uint32_t bridge_frame_height_minus_1 = 0;
    std::vector<uint32_t> found_ref;
    // screen_content_params() (Section 5.18.3.3)
    uint32_t allow_screen_content_tools = 0;
    uint32_t force_integer_mv = 0;
    // intrabc_params() (Section 5.18.3.4)
    uint32_t allow_intrabc = 0;
    uint32_t allow_global_intrabc = 0;
    uint32_t allow_local_intrabc = 0;
    uint32_t change_bvp_drl = 0;
    uint32_t max_bvp_drl_bits_minus_1 = 0;
    uint32_t frame_explicit_ref_frame_map = 0;
    uint32_t num_total_refs = 0;
    std::array<uint32_t, kRefsPerFrame> ref_frame_idx = {};
    uint32_t use_bru = 0;
    uint32_t bru_ref = 0;
    uint32_t bru_inactive = 0;
    uint32_t use_ref_frame_mvs = 0;
    uint32_t tmvp_sample_step_minus_1 = 0;
    uint32_t tip_frame_mode = 0;
    // frame_opfl_refine_type() (Section 5.18.3.2)
    uint32_t opfl_refine_type = 0;
    uint32_t opfl_refine_all = 0;
    uint32_t allow_tip_hole_fill = 0;
    uint32_t tip_global_wtd_index = 0;
    uint32_t tip_mv_zero = 0;
    uint32_t tip_mv_row = 0;
    uint32_t tip_mv_col = 0;
    uint32_t tip_mv_row_sign = 0;
    uint32_t tip_mv_col_sign = 0;
    uint32_t tip_sharp = 0;
    uint32_t tip_regular = 0;
    uint32_t change_drl = 0;
    uint32_t max_drl_bits_minus_1 = 0;
    uint32_t use_qtr_precision_mv = 0;
    uint32_t allow_high_precision_mv = 0;
    // read_interpolation_filter() (Section 5.18.5.1)
    uint32_t is_filter_switchable = 0;
    uint32_t interpolation_filter = 0;
    std::array<uint32_t, kMotionModes> frame_enabled_motion_modes = {};
    uint32_t allow_df_sub_pu = 0;
    uint32_t apply_deblocking_filter_tip = 0;
    uint32_t disable_cdf_update = 0;
    std::unique_ptr<struct Av2TileInfoParser::TileInfoState> tile_info;
    std::unique_ptr<struct Av2QuantizationParamsParser::QuantizationParamsState>
        quantization_params;
    std::unique_ptr<struct Av2SegmentationParamsParser::SegmentationParamsState>
        segmentation_params;
    // setup_qm_params() (Section 5.18.6.2)
    uint32_t using_qmatrix = 0;
    uint32_t pic_qm_num_minus_1 = 0;
    std::vector<uint32_t> qm_y;
    std::vector<uint32_t> qm_uv_same_as_y;
    std::vector<uint32_t> qm_u;
    std::vector<uint32_t> qm_v;
    // delta_q_params() (Section 5.18.7.8)
    uint32_t delta_q_present = 0;
    uint32_t delta_q_res = 0;
    // qm_index, for each segment that is not lossless
    std::vector<uint32_t> qm_index;
    uint32_t allow_tcq = 0;
    uint32_t allow_parity_hiding = 0;
    std::unique_ptr<struct Av2FilterParamsParser::DeblockingFilterParamsState>
        deblocking_filter_params;
    std::unique_ptr<struct Av2FilterParamsParser::GdfParamsState> gdf_params;
    std::unique_ptr<struct Av2FilterParamsParser::CdefParamsState> cdef_params;
    std::unique_ptr<struct Av2LrParamsParser::LrParamsState> lr_params;
    std::unique_ptr<struct Av2CcsoParamsParser::CcsoParamsState> ccso_params;
    // read_tx_mode() (Section 5.18.8.1)
    uint32_t tx_mode_select = 0;
    // frame_reference_mode() (Section 5.18.8.3)
    uint32_t reference_select = 0;
    // skip_mode_params() (Section 5.18.8.2)
    uint32_t skip_mode_present = 0;
    uint32_t allow_bawp = 0;
    uint32_t allow_warpmv_mode = 0;
    uint32_t reduced_tx_set = 0;
    std::unique_ptr<struct Av2GlobalMotionParamsParser::GlobalMotionParamsState>
        global_motion_params;
    // film_grain_config() (Section 5.18.10.1)
    uint32_t apply_grain = 0;
    uint32_t fgm_id = 0;
    uint32_t grain_seed = 0;

    // the syntax elements that were coded (for the dump)
    bool cur_mfh_id_coded = false;
    bool seq_header_id_coded = false;
    bool frame_is_inter_coded = false;
    bool restricted_prediction_switch_coded = false;
    bool long_term_id_plus_1_coded = false;
    bool num_key_ref_frames_coded = false;
    bool immediate_output_frame_coded = false;
    bool implicit_output_frame_coded = false;
    bool frame_size_override_flag_coded = false;
    bool order_hint_coded = false;
    bool signal_primary_ref_frame_coded = false;
    bool disable_cross_frame_cdf_init_coded = false;
    bool frame_to_refresh_coded = false;
    bool has_refresh_frame_flags_coded = false;
    bool refresh_frame_flags_coded = false;
    bool frame_size_coded = false;
    bool bridge_frame_size_coded = false;
    bool allow_screen_content_tools_coded = false;
    bool force_integer_mv_coded = false;
    bool intrabc_params_read = false;
    bool frame_explicit_ref_frame_map_coded = false;
    bool num_total_refs_coded = false;
    bool ref_frame_idx_coded = false;
    bool use_bru_coded = false;
    bool use_ref_frame_mvs_coded = false;
    bool tmvp_sample_step_minus_1_coded = false;
    bool tip_frame_mode_coded = false;
    bool opfl_refine_type_coded = false;
    bool opfl_refine_all_coded = false;
    bool allow_tip_hole_fill_coded = false;
    bool tip_global_wtd_index_coded = false;
    bool tip_mv_coded = false;
    bool inter_tools_read = false;
    bool change_drl_coded = false;
    bool use_qtr_precision_mv_coded = false;
    bool allow_high_precision_mv_coded = false;
    std::array<uint32_t, kMotionModes> frame_enabled_motion_modes_coded = {};
    bool tip_allow_df_sub_pu_coded = false;
    bool apply_deblocking_filter_tip_coded = false;
    bool disable_cdf_update_coded = false;
    bool full_header_read = false;
    bool allow_tcq_coded = false;
    bool allow_parity_hiding_coded = false;
    bool tx_mode_select_coded = false;
    bool reference_select_coded = false;
    bool skip_mode_present_coded = false;
    bool allow_bawp_coded = false;
    bool allow_warpmv_mode_coded = false;
    bool apply_grain_coded = false;

    // derived
    // the number of bits of frame_header_info() (NumFrameHeaderBits)
    size_t NumFrameHeaderBits = 0;
    uint32_t IsRegular = 0;
    uint32_t IsBridge = 0;
    uint32_t ShowExistingFrame = 0;
    uint32_t FrameType = KEY_FRAME;
    uint32_t FrameIsIntra = 1;
    int32_t LongTermId = -1;
    uint32_t SbSize = BLOCK_64X64;
    uint32_t OrderHintLsbs = 0;
    int32_t OrderHint = 0;
    uint32_t FrameWidth = 0;
    uint32_t FrameHeight = 0;
    uint32_t MiCols = 0;
    uint32_t MiRows = 0;
    uint32_t CropWidth = 0;
    uint32_t CropHeight = 0;
    uint32_t NumTotalRefs = 0;
    uint32_t NumPastRefs = 0;
    uint32_t NumFutureRefs = 0;
    uint32_t TipFrameMode = TIP_FRAME_DISABLED;
    uint32_t DerivedPrimaryRefFrame = kPrimaryRefNone;
    uint32_t CodedLossless = 0;
    uint32_t TxMode = ONLY_4X4;
    // OrderHints[ i ] of each reference (RESTRICTED_OH is -1)
    std::array<int32_t, kRefsPerFrame> OrderHints = {};
    // base_q_idx, DeltaQUAc, and DeltaQVAc (saved in the reference slots),
    // also for the frames that copy them from their references
    uint32_t BaseQIdx = 0;
    int32_t DeltaQUAc = 0;
    int32_t DeltaQVAc = 0;
    // whether the frame is complete after its header (decode_frame_wrapup()
    // is invoked from frame_header(): show existing, TIP output, inactive
    // BRU, and bridge frames)
    bool header_only = false;
  };

  // Parse a frame header (frame_header( 1 )) from the supplied buffer. The
  // context of the extended layer (sequence headers, multi frame headers,
  // and reference frame state) is read, and updated where the frame header
  // syntax updates it (e.g. RefValid at a closed loop key frame). The
  // reference frame update (UpdateReferenceFrames()) is not done here.
  static std::shared_ptr<FrameHeaderState> ParseFrameHeader(
      BitBuffer* bit_buffer, uint32_t obu_type, uint32_t obu_tlayer_id,
      uint32_t obu_mlayer_id, uint32_t first_picture_in_tu,
      Av2XlayerContext* context) noexcept;

  // Section 7.23 ("Reference frame update process"): save the state of
  // the frame in the reference slots of its refresh_frame_flags.
  static void UpdateReferenceFrames(const FrameHeaderState& frame_header,
                                    Av2XlayerContext* context) noexcept;
};

}  // namespace av2obu
