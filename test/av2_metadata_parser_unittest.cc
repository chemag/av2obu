/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_metadata_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2MetadataParserTest : public ::testing::Test {
 public:
  Av2MetadataParserTest() {}
  ~Av2MetadataParserTest() override {}
};

TEST_F(Av2MetadataParserTest, TestShortHdrCll) {
  // metadata_short_obu() with an HDR content light level unit
  // (av2.metadata.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x22, 0x01, 0x03, 0xe8, 0x01, 0x90, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata =
      Av2MetadataParser::ParseMetadataShort(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(metadata != nullptr);

  EXPECT_EQ(0, metadata->metadata_is_suffix);
  EXPECT_EQ(2, metadata->muh_layer_idc);
  EXPECT_EQ(0, metadata->muh_cancel_flag);
  EXPECT_EQ(2, metadata->muh_persistence_idc);
  EXPECT_EQ(METADATA_TYPE_HDR_CLL, metadata->metadata_type);
  ASSERT_TRUE(metadata->metadata_unit != nullptr);
  EXPECT_EQ(1000, metadata->metadata_unit->max_cll);
  EXPECT_EQ(400, metadata->metadata_unit->max_fall);
}

TEST_F(Av2MetadataParserTest, TestShortHdrMdcv) {
  // metadata_short_obu() with an HDR mastering display color volume
  // unit (av2.metadata.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x22, 0x02, 0x84, 0xd0, 0x3e, 0x80, 0x33, 0xc2,
      0x86, 0xc4, 0x1d, 0x4c, 0x0b, 0xb8, 0x3d, 0x13,
      0x40, 0x42, 0x00, 0x98, 0x96, 0x80, 0x00, 0x00,
      0x00, 0x01, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata =
      Av2MetadataParser::ParseMetadataShort(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(metadata != nullptr);

  ASSERT_TRUE(metadata->metadata_unit != nullptr);
  const auto& mu = *metadata->metadata_unit;
  EXPECT_THAT(mu.primary_chromaticity_x,
              ::testing::ElementsAreArray({34000, 13250, 7500}));
  EXPECT_THAT(mu.primary_chromaticity_y,
              ::testing::ElementsAreArray({16000, 34500, 3000}));
  EXPECT_EQ(15635, mu.white_point_chromaticity_x);
  EXPECT_EQ(16450, mu.white_point_chromaticity_y);
  EXPECT_EQ(10000000, mu.luminance_max);
  EXPECT_EQ(1, mu.luminance_min);
}

TEST_F(Av2MetadataParserTest, TestShortTimecode) {
  // metadata_short_obu() with a timecode unit (av2.metadata.ivf:
  // hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x22, 0x04, 0x04, 0x03, 0xbc, 0x28, 0x40, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata =
      Av2MetadataParser::ParseMetadataShort(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(metadata != nullptr);

  ASSERT_TRUE(metadata->metadata_unit != nullptr);
  const auto& mu = *metadata->metadata_unit;
  EXPECT_EQ(METADATA_TYPE_TIMECODE, mu.metadata_type);
  EXPECT_EQ(1, mu.full_timestamp_flag);
  EXPECT_EQ(7, mu.n_frames);
  EXPECT_EQ(30, mu.seconds_value);
  EXPECT_EQ(5, mu.minutes_value);
  EXPECT_EQ(1, mu.hours_value);
  EXPECT_EQ(0, mu.time_offset_length);
  EXPECT_EQ(1, mu.num_remaining_bits);
}

TEST_F(Av2MetadataParserTest, TestShortTemporalPointInfo) {
  // metadata_short_obu() with a temporal point info unit
  // (av2.metadata.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x22, 0x09, 0xe8, 0x07, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata =
      Av2MetadataParser::ParseMetadataShort(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(metadata != nullptr);

  ASSERT_TRUE(metadata->metadata_unit != nullptr);
  EXPECT_EQ(METADATA_TYPE_TEMPORAL_POINT_INFO,
            metadata->metadata_unit->metadata_type);
  EXPECT_EQ(1000, metadata->metadata_unit->frame_presentation_time);
}

TEST_F(Av2MetadataParserTest, TestShortBandingHints) {
  // metadata_short_obu() with a banding hints unit (av2.metadata.ivf:
  // hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x22, 0x06, 0xb9, 0x86, 0x9c, 0x70, 0x8a, 0x86,
      0x41, 0x0c, 0x8a, 0x80, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata =
      Av2MetadataParser::ParseMetadataShort(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(metadata != nullptr);

  ASSERT_TRUE(metadata->metadata_unit != nullptr);
  const auto& mu = *metadata->metadata_unit;
  EXPECT_EQ(METADATA_TYPE_BANDING_HINTS, mu.metadata_type);
  EXPECT_EQ(1, mu.coding_banding_present_flag);
  EXPECT_EQ(1, mu.three_color_components_flag);
  EXPECT_THAT(mu.banding_in_component_present_flag,
              ::testing::ElementsAreArray({1, 0, 1}));
  EXPECT_THAT(mu.max_band_width_minus_4,
              ::testing::ElementsAreArray({12, 0, 14}));
  EXPECT_EQ(1, mu.num_band_units_rows_minus_1);
  EXPECT_EQ(2, mu.num_band_units_cols_minus_1);
  EXPECT_THAT(mu.vert_size_in_band_blocks_minus_1,
              ::testing::ElementsAreArray({3, 4}));
  EXPECT_THAT(mu.horz_size_in_band_blocks_minus_1,
              ::testing::ElementsAreArray({2, 3, 4}));
  EXPECT_THAT(mu.banding_in_band_unit_present_flag,
              ::testing::ElementsAreArray({0, 1, 0, 1, 0, 1}));
}

TEST_F(Av2MetadataParserTest, TestGroupGlobal) {
  // metadata_group_obu() in the global extended layer, with ITU-T T.35
  // and user data unregistered units (av2.metadata.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x61, 0x01, 0x03, 0x12, 0x07, 0x64, 0x14, 0x00,
      0x00, 0x00, 0x03, 0x01, 0x03, 0xb5, 0x00, 0x3c,
      0x00, 0x01, 0x04, 0x01, 0x0a, 0x06, 0x16, 0x24,
      0x14, 0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6,
      0xa7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae,
      0xaf, 0x61, 0x76, 0x32, 0x6f, 0x62, 0x75, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata = Av2MetadataParser::ParseMetadataGroup(
      buffer, arraysize(buffer), kGlobalXlayerId);
  // fuzzer::conv: end

  ASSERT_TRUE(metadata != nullptr);

  EXPECT_EQ(0, metadata->metadata_is_suffix);
  EXPECT_EQ(3, metadata->metadata_necessity_idc);
  EXPECT_EQ(1, metadata->metadata_application_id);
  EXPECT_EQ(1, metadata->metadata_unit_cnt_minus_1);
  ASSERT_EQ(2, metadata->units.size());
  const auto& t35 = metadata->units[0];
  EXPECT_EQ(METADATA_TYPE_ITUT_T35, t35.metadata_type);
  EXPECT_EQ(9, t35.muh_header_size);
  EXPECT_EQ(7, t35.muh_payload_size);
  EXPECT_EQ(3, t35.muh_layer_idc);
  EXPECT_EQ(5, t35.muh_priority);
  EXPECT_EQ(3, t35.muh_xlayer_map);
  EXPECT_THAT(t35.muh_mlayer_map, ::testing::ElementsAreArray({1, 3}));
  ASSERT_TRUE(t35.metadata_unit != nullptr);
  EXPECT_EQ(181, t35.metadata_unit->itu_t_t35_country_code);
  EXPECT_THAT(
      t35.metadata_unit->itu_t_t35_payload_bytes,
      ::testing::ElementsAreArray({0x00, 0x3c, 0x00, 0x01, 0x04, 0x01}));
  const auto& udu = metadata->units[1];
  EXPECT_EQ(METADATA_TYPE_USER_DATA_UNREGISTERED, udu.metadata_type);
  ASSERT_TRUE(udu.metadata_unit != nullptr);
  EXPECT_EQ(16, udu.metadata_unit->uuid_iso_iec_11578.size());
  EXPECT_EQ(6, udu.metadata_unit->user_data_payload_byte.size());
}

TEST_F(Av2MetadataParserTest, TestGroupSuffix) {
  // metadata_group_obu() suffix, with decoded frame hash, user data
  // unregistered (and a header extension byte), and cancel units
  // (av2.metadata.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0xe1, 0x02, 0x05, 0x06, 0x31, 0x44, 0x14, 0x08,
      0x01, 0x04, 0x07, 0x0a, 0x0d, 0x10, 0x13, 0x16,
      0x19, 0x1c, 0x1f, 0x22, 0x25, 0x28, 0x2b, 0x2e,
      0x11, 0x14, 0x17, 0x1a, 0x1d, 0x20, 0x23, 0x26,
      0x29, 0x2c, 0x2f, 0x32, 0x35, 0x38, 0x3b, 0x3e,
      0x21, 0x24, 0x27, 0x2a, 0x2d, 0x30, 0x33, 0x36,
      0x39, 0x3c, 0x3f, 0x42, 0x45, 0x48, 0x4b, 0x4e,
      0x0a, 0x0a, 0x16, 0x64, 0x14, 0x01, 0x55, 0xa0,
      0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8,
      0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf, 0x61,
      0x76, 0x32, 0x6f, 0x62, 0x75, 0x08, 0x01, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata =
      Av2MetadataParser::ParseMetadataGroup(buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(metadata != nullptr);

  EXPECT_EQ(1, metadata->metadata_is_suffix);
  ASSERT_EQ(3, metadata->units.size());
  const auto& hash = metadata->units[0];
  EXPECT_EQ(METADATA_TYPE_DECODED_FRAME_HASH, hash.metadata_type);
  ASSERT_TRUE(hash.metadata_unit != nullptr);
  EXPECT_EQ(1, hash.metadata_unit->per_plane);
  ASSERT_EQ(3, hash.metadata_unit->hashes.size());
  EXPECT_EQ(0x01, hash.metadata_unit->hashes[0][0]);
  EXPECT_EQ(0x4e, hash.metadata_unit->hashes[2][15]);
  EXPECT_THAT(metadata->units[1].muh_header_extension_byte,
              ::testing::ElementsAreArray({0x55}));
  EXPECT_EQ(1, metadata->units[2].muh_cancel_flag);
  EXPECT_TRUE(metadata->units[2].metadata_unit == nullptr);
}

TEST_F(Av2MetadataParserTest, TestShortItuT35) {
  // metadata_short_obu() with an ITU-T T.35 unit: the country code 0xFF,
  // its extension byte, and 2 payload bytes (hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x22, 0x03, 0xff, 0x01, 0xab, 0xcd, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata =
      Av2MetadataParser::ParseMetadataShort(buffer, arraysize(buffer));
  // fuzzer::conv: end

  ASSERT_TRUE(metadata != nullptr);

  EXPECT_EQ(METADATA_TYPE_ITUT_T35, metadata->metadata_type);
  ASSERT_TRUE(metadata->metadata_unit != nullptr);
  EXPECT_EQ(4, metadata->metadata_unit->metadataPayloadSize);
  EXPECT_EQ(0xff, metadata->metadata_unit->itu_t_t35_country_code);
  EXPECT_EQ(0x01,
            metadata->metadata_unit->itu_t_t35_country_code_extension_byte);
  EXPECT_THAT(metadata->metadata_unit->itu_t_t35_payload_bytes,
              ::testing::ElementsAreArray({0xab, 0xcd}));
}

TEST_F(Av2MetadataParserTest, TestShortItuT35TooShort) {
  // metadata_short_obu() with ITU-T T.35 units too short for their country
  // code (metadataPayloadSize 0), and for the extension byte that country
  // code 0xFF needs (metadataPayloadSize 1). t35PayloadSize used to be
  // decremented even when the byte was not read, wrapping to 2^64 - 1
  // (an unsigned overflow report in the fuzzers).
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x22, 0x03, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto metadata =
      Av2MetadataParser::ParseMetadataShort(buffer, arraysize(buffer));
  // fuzzer::conv: end

  EXPECT_TRUE(metadata == nullptr);

  const uint8_t buffer_ff[] = {0x22, 0x03, 0xff, 0x80};
  auto metadata_ff =
      Av2MetadataParser::ParseMetadataShort(buffer_ff, sizeof(buffer_ff));
  EXPECT_TRUE(metadata_ff == nullptr);
}

}  // namespace av2obu
