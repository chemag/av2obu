/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_multi_frame_header_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_common.h"
#include "av2_seg_info_parser.h"

namespace av2obu {

// Parse the multi frame header OBU from the supplied buffer.
std::unique_ptr<Av2MultiFrameHeaderParser::MultiFrameHeaderState>
Av2MultiFrameHeaderParser::ParseMultiFrameHeader(const uint8_t* data,
                                                 size_t length) noexcept {
  BitBuffer bit_buffer(data, length);
  return ParseMultiFrameHeader(&bit_buffer);
}

std::unique_ptr<Av2MultiFrameHeaderParser::MultiFrameHeaderState>
Av2MultiFrameHeaderParser::ParseMultiFrameHeader(
    BitBuffer* bit_buffer) noexcept {
  // AV2 multi_frame_header_obu() parser.
  // Section 5.7 ("Multi frame header OBU syntax") of the AV2 spec.
  auto mfh = std::make_unique<MultiFrameHeaderState>();

  // mfh_seq_header_id  uvlc()
  if (!ReadUvlc(bit_buffer, mfh->mfh_seq_header_id)) {
    return nullptr;
  }
  // Section 6.7: "It is a requirement of bitstream conformance that
  // mfh_seq_header_id is less than MAX_SEQ_NUM."
  if (mfh->mfh_seq_header_id >= kMaxSeqNum) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid mfh_seq_header_id: %" PRIu32 "\n",
            mfh->mfh_seq_header_id);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  // mfh_id_minus_1  uvlc()
  if (!ReadUvlc(bit_buffer, mfh->mfh_id_minus_1)) {
    return nullptr;
  }
  // Section 6.7: "It is a requirement of bitstream conformance that
  // mfh_id_minus_1 + 1 is less than MAX_MFH_NUM."
  if (mfh->mfh_id_minus_1 + 1 >= kMaxMfhNum) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid mfh_id_minus_1: %" PRIu32 "\n",
            mfh->mfh_id_minus_1);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  mfh->mfhId = mfh->mfh_id_minus_1 + 1;

  // mfh_frame_size_present_flag[ mfhId ]  f(1)
  if (!ReadF(bit_buffer, 1, mfh->mfh_frame_size_present_flag)) {
    return nullptr;
  }
  if (mfh->mfh_frame_size_present_flag) {
    // mfh_frame_width_bits_minus_1  f(4)
    // mfh_frame_height_bits_minus_1  f(4)
    // mfh_frame_width_minus_1[ mfhId ]  f(mfh_frame_width_bits_minus_1 + 1)
    // mfh_frame_height_minus_1[ mfhId ]  f(mfh_frame_height_bits_minus_1 + 1)
    if (!ReadF(bit_buffer, 4, mfh->mfh_frame_width_bits_minus_1) ||
        !ReadF(bit_buffer, 4, mfh->mfh_frame_height_bits_minus_1) ||
        !ReadF(bit_buffer, mfh->mfh_frame_width_bits_minus_1 + 1,
               mfh->mfh_frame_width_minus_1) ||
        !ReadF(bit_buffer, mfh->mfh_frame_height_bits_minus_1 + 1,
               mfh->mfh_frame_height_minus_1)) {
      return nullptr;
    }
  }
  // mfh_deblocking_filter_update[ mfhId ]  f(1)
  if (!ReadF(bit_buffer, 1, mfh->mfh_deblocking_filter_update)) {
    return nullptr;
  }
  if (mfh->mfh_deblocking_filter_update) {
    for (uint32_t i = 0; i < 4; i++) {
      // mfh_apply_deblocking_filter[ mfhId ][ i ]  f(1)
      if (!ReadF(bit_buffer, 1, mfh->mfh_apply_deblocking_filter[i])) {
        return nullptr;
      }
    }
  }
  // mfh_seg_info_present_flag[ mfhId ]  f(1)
  if (!ReadF(bit_buffer, 1, mfh->mfh_seg_info_present_flag)) {
    return nullptr;
  }
  if (mfh->mfh_seg_info_present_flag) {
    // mfh_ext_seg_flag[ mfhId ]  f(1)
    // mfh_allow_seg_info_change[ mfhId ]  f(1)
    if (!ReadF(bit_buffer, 1, mfh->mfh_ext_seg_flag) ||
        !ReadF(bit_buffer, 1, mfh->mfh_allow_seg_info_change)) {
      return nullptr;
    }
    // seg_info( mfh_ext_seg_flag[ mfhId ] ? 16 : 8 )
    mfh->seg_info = Av2SegInfoParser::ParseSegInfo(
        bit_buffer, mfh->mfh_ext_seg_flag ? 16 : 8);
    if (mfh->seg_info == nullptr) {
      return nullptr;
    }
  }

  return mfh;
}

#ifdef FDUMP_DEFINE
void Av2MultiFrameHeaderParser::MultiFrameHeaderState::fdump(
    FILE* outfp, int indent_level) const {
  fprintf(outfp, "multi_frame_header_obu {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "mfh_seq_header_id: %" PRIu32, mfh_seq_header_id);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "mfh_id_minus_1: %" PRIu32, mfh_id_minus_1);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "mfh_frame_size_present_flag: %" PRIu32,
          mfh_frame_size_present_flag);
  if (mfh_frame_size_present_flag) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "mfh_frame_width_bits_minus_1: %" PRIu32,
            mfh_frame_width_bits_minus_1);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "mfh_frame_height_bits_minus_1: %" PRIu32,
            mfh_frame_height_bits_minus_1);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "mfh_frame_width_minus_1: %" PRIu32,
            mfh_frame_width_minus_1);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "mfh_frame_height_minus_1: %" PRIu32,
            mfh_frame_height_minus_1);
  }
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "mfh_deblocking_filter_update: %" PRIu32,
          mfh_deblocking_filter_update);
  if (mfh_deblocking_filter_update) {
    fdump_uint32_array(outfp, indent_level, "mfh_apply_deblocking_filter",
                       mfh_apply_deblocking_filter.data(), 4);
  }
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "mfh_seg_info_present_flag: %" PRIu32,
          mfh_seg_info_present_flag);
  if (mfh_seg_info_present_flag) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "mfh_ext_seg_flag: %" PRIu32, mfh_ext_seg_flag);
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "mfh_allow_seg_info_change: %" PRIu32,
            mfh_allow_seg_info_change);
    if (seg_info != nullptr) {
      fdump_indent_level(outfp, indent_level);
      seg_info->fdump(outfp, indent_level);
    }
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
