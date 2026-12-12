/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_layer_config_record_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2LayerConfigRecordParserTest : public ::testing::Test {
 public:
  Av2LayerConfigRecordParserTest() {}
  ~Av2LayerConfigRecordParserTest() override {}
};

TEST_F(Av2LayerConfigRecordParserTest, TestSampleGlobal) {
  // layer_config_record_obu, global (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x20, 0x00, 0x00, 0x00, 0x7a, 0x00, 0x00, 0x00,
      0x20, 0x00, 0x04, 0x10, 0xe0, 0x16, 0x20, 0x24,
      0x75, 0xb9, 0x42, 0x80, 0x10, 0xd0, 0x10, 0x00,
      0x02, 0x01, 0x00, 0x00, 0x40
      // clang-format on
  };

  // fuzzer::conv: begin
  auto lcr = Av2LayerConfigRecordParser::ParseLayerConfigRecord(
      buffer, arraysize(buffer), kGlobalXlayerId);
  // fuzzer::conv: end

  ASSERT_TRUE(lcr != nullptr);

  EXPECT_EQ(1, lcr->lcr_global_config_record_id);
  EXPECT_EQ(1, lcr->lcr_xlayer_map);
  EXPECT_EQ(1, lcr->lcr_aggregate_info_present_flag);
  EXPECT_EQ(1, lcr->lcr_seq_profile_tier_level_info_present_flag);
  EXPECT_EQ(1, lcr->lcr_global_payload_present_flag);
  EXPECT_EQ(0, lcr->lcr_dependent_xlayers_flag);
  EXPECT_EQ(1, lcr->lcr_global_atlas_id_present_flag);
  EXPECT_EQ(0, lcr->lcr_global_purpose_id);
  EXPECT_EQ(0, lcr->lcr_doh_constraint_flag);
  EXPECT_EQ(0, lcr->lcr_enforce_tile_alignment_flag);
  EXPECT_EQ(0, lcr->lcr_global_atlas_id);
  EXPECT_EQ(0, lcr->lcr_config_idc);
  EXPECT_EQ(1, lcr->lcr_aggregate_level_idx);
  EXPECT_EQ(0, lcr->lcr_max_tier_flag);
  EXPECT_EQ(0, lcr->lcr_max_interop);
  ASSERT_EQ(1, lcr->global_payloads.size());
  const auto& payload = lcr->global_payloads[0];
  EXPECT_EQ(16, payload.num_remaining_payload_bits);
  EXPECT_EQ(176, payload.xlayer_info.rep_info.lcr_max_pic_width);
  EXPECT_EQ(4, payload.xlayer_info.rep_info.lcr_cropping_win_bottom_offset);
  EXPECT_EQ(13, payload.xlayer_info.color_info.layer_transfer_characteristics);
  EXPECT_TRUE(payload.xlayer_info.xlayer_atlas_present);
  EXPECT_EQ(2, payload.xlayer_info.lcr_xlayer_priority_order);
}

TEST_F(Av2LayerConfigRecordParserTest, TestSampleLocal) {
  // layer_config_record_obu, local (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x27, 0x00, 0x04, 0x00, 0xf0, 0x16, 0x20, 0x24,
      0x75, 0xb9, 0x42, 0x80, 0x10, 0xd0, 0x10, 0x01,
      0x10, 0x00, 0x10, 0x00, 0x00, 0x40, 0x30, 0x0b,
      0x10, 0x12, 0x20, 0x40
      // clang-format on
  };

  // fuzzer::conv: begin
  auto lcr = Av2LayerConfigRecordParser::ParseLayerConfigRecord(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(lcr != nullptr);

  EXPECT_EQ(1, lcr->lcr_global_id);
  EXPECT_EQ(1, lcr->lcr_local_id);
  EXPECT_EQ(1, lcr->lcr_profile_tier_level_info_present_flag);
  EXPECT_EQ(1, lcr->lcr_local_atlas_id_present_flag);
  EXPECT_EQ(0, lcr->lcr_local_atlas_id);
  const auto& info = lcr->local_xlayer_info;
  EXPECT_EQ(1, info.lcr_embedded_layer_info_present_flag);
  ASSERT_EQ(1, info.embedded_layers.size());
  EXPECT_EQ(4, info.embedded_layers[0].lcr_view_type);
  EXPECT_EQ(3, info.embedded_layers[0].lcr_view_id);
  EXPECT_EQ(144, info.embedded_layers[0].lcr_max_expected_height);
}

}  // namespace av2obu
