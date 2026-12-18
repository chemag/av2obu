/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_atlas_segment_info_parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "av2_common.h"
#include "rtc_common.h"

namespace av2obu {

class Av2AtlasSegmentInfoParserTest : public ::testing::Test {
 public:
  Av2AtlasSegmentInfoParserTest() {}
  ~Av2AtlasSegmentInfoParserTest() override {}
};

namespace {

// A bit writer for the spec-built atlas_segment_info_obu() buffers of the
// bound tests.
class BitWriter {
 public:
  // f(n)
  BitWriter& F(uint32_t n, uint32_t value) {
    for (uint32_t i = n; i > 0; i--) {
      bits_.push_back(((value >> (i - 1)) & 1U) != 0);
    }
    return *this;
  }
  // uvlc() (Section 4.11.3): leadingZeros zero bits, a one bit, and then
  // value - ((1 << leadingZeros) - 1) in leadingZeros bits, i.e., value + 1
  // in leadingZeros + 1 bits
  BitWriter& Uvlc(uint32_t value) {
    const uint64_t value_plus1 = uint64_t{value} + 1;
    uint32_t leading_zeros = 0;
    while ((value_plus1 >> (leading_zeros + 1)) != 0) {
      leading_zeros++;
    }
    for (uint32_t i = 0; i < leading_zeros; i++) {
      bits_.push_back(false);
    }
    for (uint32_t i = leading_zeros + 1; i > 0; i--) {
      bits_.push_back(((value_plus1 >> (i - 1)) & 1U) != 0);
    }
    return *this;
  }
  // the bits, zero-padded to a byte boundary
  std::vector<uint8_t> Bytes() const {
    std::vector<uint8_t> bytes((bits_.size() + 7) / 8, 0);
    for (size_t i = 0; i < bits_.size(); i++) {
      if (bits_[i]) {
        bytes[i / 8] = static_cast<uint8_t>(bytes[i / 8] | (0x80U >> (i % 8)));
      }
    }
    return bytes;
  }

 private:
  std::vector<bool> bits_;
};

// ats_atlas_segment_mode_idc values
const uint32_t kEnhanced = Av2AtlasSegmentInfoParser::ENHANCED_ATLAS;
const uint32_t kBasic = Av2AtlasSegmentInfoParser::BASIC_ATLAS;
const uint32_t kMultistream = Av2AtlasSegmentInfoParser::MULTISTREAM_ATLAS;
const uint32_t kMultistreamAlpha =
    Av2AtlasSegmentInfoParser::MULTISTREAM_ALPHA_ATLAS;

// An ENHANCED_ATLAS atlas_segment_info_obu() with a uniform grid of
// cols x rows 16x16 regions, one segment per region, and unsignaled
// segment ids.
std::vector<uint8_t> EnhancedSingleRegionAtlas(uint32_t cols, uint32_t rows) {
  BitWriter w;
  w.F(3, 1).Uvlc(kEnhanced);                // atlas_segment_id, mode
  w.Uvlc(cols - 1).Uvlc(rows - 1).F(1, 1);  // grid, ats_uniform_spacing_flag
  w.Uvlc(15).Uvlc(15);                      // region width and height
  w.F(1, 1);  // ats_single_region_per_atlas_segment_flag
  w.F(1, 0);  // ats_signaled_atlas_segment_ids_flag
  return w.Bytes();
}

// An atlas_segment_info_obu() with num_segments segments of the given mode
// (ENHANCED_ATLAS with explicit region-to-segment mapping, BASIC_ATLAS,
// MULTISTREAM_ATLAS, or MULTISTREAM_ALPHA_ATLAS), and signaled segment ids.
std::vector<uint8_t> AtlasWithSegments(uint32_t mode, uint32_t num_segments) {
  BitWriter w;
  w.F(3, 2).Uvlc(mode);  // atlas_segment_id, ats_atlas_segment_mode_idc
  if (mode == kEnhanced) {
    // a 2x1 grid of 64x64 regions
    w.Uvlc(1).Uvlc(0).F(1, 1).Uvlc(63).Uvlc(63);
    w.F(1, 0);                 // ats_single_region_per_atlas_segment_flag
    w.Uvlc(num_segments - 1);  // ats_num_atlas_segments_minus_1
    for (uint32_t i = 0; i < num_segments; i++) {
      // every segment is the region at (0, 0)
      w.Uvlc(0).Uvlc(0).Uvlc(0).Uvlc(0);
    }
  } else if (mode == kBasic) {
    w.F(1, 0);                // ats_stream_id_present
    w.Uvlc(1920).Uvlc(1080);  // ats_width, ats_height
    w.Uvlc(num_segments - 1);
    for (uint32_t i = 0; i < num_segments; i++) {
      w.Uvlc(0).Uvlc(0).Uvlc(64).Uvlc(64);
    }
  } else {
    w.Uvlc(1920).Uvlc(1080);  // ats_msi_width, ats_msi_height
    w.Uvlc(num_segments - 1);
    if (mode == kMultistreamAlpha) {
      w.F(1, 1);  // ats_msi_alpha_segments_present_flag
    }
    w.F(1, 0);  // ats_msi_background_info_present_flag
    for (uint32_t i = 0; i < num_segments; i++) {
      w.F(5, i % 31).Uvlc(0).Uvlc(0).Uvlc(64).Uvlc(64);
      if (mode == kMultistreamAlpha && i != num_segments - 1) {
        w.F(1, 0);  // ats_msi_alpha_segment_flag
      }
    }
  }
  w.F(1, 1);  // ats_signaled_atlas_segment_ids_flag
  for (uint32_t i = 0; i < num_segments; i++) {
    w.F(8, i % 256);  // ats_atlas_segment_id
  }
  return w.Bytes();
}

}  // namespace

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleMultistream) {
  // atlas_segment_info_obu, mode 3 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x04, 0x00, 0xb0, 0x80, 0x91, 0x51, 0x08, 0x08,
      0x00, 0x60, 0x2c, 0x40, 0x48, 0x84, 0x05, 0x8c,
      0x05, 0x88, 0x09, 0x18, 0x50, 0x5a
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), kGlobalXlayerId);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(3, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(352, ats->width);
  EXPECT_EQ(144, ats->height);
  EXPECT_EQ(1, ats->num_atlas_segments_minus_1);
  EXPECT_EQ(1, ats->ats_msi_background_info_present_flag);
  EXPECT_EQ(16, ats->ats_msi_background_red_value);
  EXPECT_EQ(128, ats->ats_msi_background_green_value);
  EXPECT_EQ(128, ats->ats_msi_background_blue_value);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleEnhanced) {
  // atlas_segment_info_obu, mode 0 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x15, 0x81, 0x60, 0x04, 0x86, 0x14, 0x16, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(0, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(1, ats->ats_num_region_columns_minus_1);
  EXPECT_EQ(0, ats->ats_num_region_rows_minus_1);
  EXPECT_EQ(1, ats->ats_uniform_spacing_flag);
  EXPECT_EQ(87, ats->ats_region_width_minus_1);
  EXPECT_EQ(143, ats->ats_region_height_minus_1);
  EXPECT_EQ(1, ats->ats_single_region_per_atlas_segment_flag);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleMultistreamAlpha) {
  // atlas_segment_info_obu, mode 4 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x05, 0x00, 0xb0, 0x80, 0x91, 0x58, 0x84, 0x04,
      0x00, 0x30, 0x16, 0x20, 0x24, 0x41, 0x01, 0x63,
      0x01, 0x62, 0x02, 0x46, 0x14, 0x16, 0x80
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), kGlobalXlayerId);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(4, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(352, ats->width);
  EXPECT_EQ(144, ats->height);
  EXPECT_EQ(1, ats->num_atlas_segments_minus_1);
  EXPECT_EQ(1, ats->ats_msi_alpha_segments_present_flag);
  EXPECT_EQ(1, ats->ats_msi_background_info_present_flag);
  EXPECT_EQ(16, ats->ats_msi_background_red_value);
  EXPECT_EQ(128, ats->ats_msi_background_green_value);
  EXPECT_EQ(128, ats->ats_msi_background_blue_value);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleBasic) {
  // atlas_segment_info_obu, mode 1 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x0a, 0x02, 0xc4, 0x04, 0x8c, 0x18, 0x0b, 0x10,
      0x12, 0x30, 0xa4
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(1, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(1, ats->ats_stream_id_present);
  EXPECT_EQ(176, ats->width);
  EXPECT_EQ(144, ats->height);
  EXPECT_EQ(0, ats->num_atlas_segments_minus_1);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSampleSingle) {
  // atlas_segment_info_obu, mode 2 (av2.config.ivf: hand-made)
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x0c, 0x05, 0x80, 0x09, 0x08, 0x52
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  ASSERT_TRUE(ats != nullptr);

  EXPECT_EQ(0, ats->atlas_segment_id);
  EXPECT_EQ(2, ats->ats_atlas_segment_mode_idc);
  EXPECT_EQ(175, ats->ats_nominal_width_minus_1);
  EXPECT_EQ(143, ats->ats_nominal_height_minus_1);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_EQ(ats->NumSegments, ats->ats_atlas_segment_id.size());
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestRegionColumnsBound) {
  // Section 6.9.3.1: ats_num_region_columns_minus_1 must be less than
  // MAX_ATLAS_COLS (64)
  auto buffer = EnhancedSingleRegionAtlas(kMaxAtlasCols, 1);
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                              buffer.size(), 0);
  ASSERT_TRUE(ats != nullptr);
  EXPECT_EQ(63, ats->ats_num_region_columns_minus_1);
  EXPECT_EQ(0, ats->ats_num_region_rows_minus_1);
  EXPECT_EQ(64 * 16, ats->AtlasWidth);
  EXPECT_EQ(16, ats->AtlasHeight);
  EXPECT_EQ(64, ats->NumSegments);
  EXPECT_EQ(63, ats->num_atlas_segments_minus_1);
  ASSERT_EQ(64, ats->ats_atlas_segment_id.size());
  EXPECT_EQ(63, ats->ats_atlas_segment_id[63]);

  buffer = EnhancedSingleRegionAtlas(kMaxAtlasCols + 1, 1);
  ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                         buffer.size(), 0);
  EXPECT_TRUE(ats == nullptr);
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestRegionRowsBound) {
  // Section 6.9.3.1: ats_num_region_rows_minus_1 must be less than
  // MAX_ATLAS_ROWS (64)
  auto buffer = EnhancedSingleRegionAtlas(1, kMaxAtlasRows);
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                              buffer.size(), 0);
  ASSERT_TRUE(ats != nullptr);
  EXPECT_EQ(0, ats->ats_num_region_columns_minus_1);
  EXPECT_EQ(63, ats->ats_num_region_rows_minus_1);
  EXPECT_EQ(16, ats->AtlasWidth);
  EXPECT_EQ(64 * 16, ats->AtlasHeight);
  EXPECT_EQ(64, ats->NumSegments);

  buffer = EnhancedSingleRegionAtlas(1, kMaxAtlasRows + 1);
  ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                         buffer.size(), 0);
  EXPECT_TRUE(ats == nullptr);
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSingleRegionPerSegmentBound) {
  // Section 6.9.3.2: with ats_single_region_per_atlas_segment_flag equal to
  // 1, NumRegionsInAtlas must be at most MAX_NUM_ATLAS_SEGMENTS (256). A
  // 16x16 grid is at the bound, and 258 (6x43) is the smallest region count
  // past it that a grid can have (257 is a prime larger than 64).
  auto buffer = EnhancedSingleRegionAtlas(16, 16);
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                              buffer.size(), 0);
  ASSERT_TRUE(ats != nullptr);
  EXPECT_EQ(256, ats->NumSegments);
  EXPECT_EQ(255, ats->num_atlas_segments_minus_1);
  ASSERT_EQ(256, ats->ats_atlas_segment_id.size());
  EXPECT_EQ(255, ats->ats_atlas_segment_id[255]);

  buffer = EnhancedSingleRegionAtlas(6, 43);
  ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                         buffer.size(), 0);
  EXPECT_TRUE(ats == nullptr);

  // the largest grid (64x64) is valid with explicit segments
  BitWriter w;
  w.F(3, 1).Uvlc(kEnhanced);
  w.Uvlc(63).Uvlc(63).F(1, 1).Uvlc(15).Uvlc(15);
  w.F(1, 0).Uvlc(0);                    // one segment
  w.Uvlc(0).Uvlc(0).Uvlc(63).Uvlc(63);  // covering the whole grid
  w.F(1, 0);                            // unsignaled segment ids
  buffer = w.Bytes();
  ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                         buffer.size(), 0);
  ASSERT_TRUE(ats != nullptr);
  EXPECT_EQ(1, ats->NumSegments);
  EXPECT_EQ(64 * 16, ats->AtlasWidth);
  EXPECT_EQ(64 * 16, ats->AtlasHeight);
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestNumAtlasSegmentsBound) {
  // Section 6.9.6 (and Sections 6.9.3.2 and 6.9.4, which refer to it):
  // ats_num_atlas_segments_minus_1 must be less than MAX_NUM_ATLAS_SEGMENTS
  // (256), in every mode that codes it
  for (const uint32_t mode :
       {kEnhanced, kBasic, kMultistream, kMultistreamAlpha}) {
    SCOPED_TRACE(mode);
    auto buffer = AtlasWithSegments(mode, kMaxNumAtlasSegments);
    auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
        buffer.data(), buffer.size(), kGlobalXlayerId);
    ASSERT_TRUE(ats != nullptr);
    EXPECT_EQ(mode, ats->ats_atlas_segment_mode_idc);
    EXPECT_EQ(255, ats->num_atlas_segments_minus_1);
    EXPECT_EQ(256, ats->NumSegments);
    ASSERT_EQ(256, ats->ats_atlas_segment_id.size());
    EXPECT_EQ(255, ats->ats_atlas_segment_id[255]);
    if (mode == kEnhanced) {
      EXPECT_EQ(256, ats->region_segments.size());
    } else {
      EXPECT_EQ(256, ats->segments.size());
    }

    buffer = AtlasWithSegments(mode, kMaxNumAtlasSegments + 1);
    ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
        buffer.data(), buffer.size(), kGlobalXlayerId);
    EXPECT_TRUE(ats == nullptr);
  }
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestSegmentIds) {
  // ats_label_segment_info() (Section 5.9.1): unsignaled segment ids are
  // inferred to be the segment index, and signaled ones are read in order
  auto buffer = EnhancedSingleRegionAtlas(16, 16);
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                              buffer.size(), 0);
  ASSERT_TRUE(ats != nullptr);
  EXPECT_EQ(0, ats->ats_signaled_atlas_segment_ids_flag);
  std::vector<uint32_t> expected(256);
  for (uint32_t i = 0; i < 256; i++) {
    expected[i] = i;
  }
  EXPECT_EQ(expected, ats->ats_atlas_segment_id);

  buffer = AtlasWithSegments(kBasic, 3);
  ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(buffer.data(),
                                                         buffer.size(), 0);
  ASSERT_TRUE(ats != nullptr);
  EXPECT_EQ(1, ats->ats_signaled_atlas_segment_ids_flag);
  EXPECT_THAT(ats->ats_atlas_segment_id, ::testing::ElementsAre(0, 1, 2));
  ASSERT_EQ(3, ats->segments.size());
  EXPECT_EQ(64, ats->segments[2].width);
}

TEST_F(Av2AtlasSegmentInfoParserTest, TestTooManyRegionRows) {
  // fuzzer-grown input: an ENHANCED_ATLAS with 1 x 57343 regions, one
  // segment per region, and unsignaled segment ids. The parser used to
  // accept it (it capped NumSegments at 65536), and built a 57343-entry
  // ats_atlas_segment_id out of 6 bytes. ats_num_region_rows_minus_1
  // (57342) must be less than MAX_ATLAS_ROWS (Section 6.9.3.1).
  // fuzzer::conv: data
  const uint8_t buffer[] = {
      // clang-format off
      0x78, 0x00, 0x0d, 0xff, 0xff, 0x0d
      // clang-format on
  };

  // fuzzer::conv: begin
  auto ats = Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
      buffer, arraysize(buffer), 0);
  // fuzzer::conv: end

  EXPECT_TRUE(ats == nullptr);
}

}  // namespace av2obu
