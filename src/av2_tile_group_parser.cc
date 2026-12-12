/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_tile_group_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "av2_frame_header_parser.h"

namespace av2obu {

std::unique_ptr<Av2TileGroupParser::TileGroupState>
Av2TileGroupParser::ParseTileGroup(BitBuffer* bit_buffer, size_t sz,
                                   uint32_t obu_type, uint32_t obu_tlayer_id,
                                   uint32_t obu_mlayer_id,
                                   uint32_t first_picture_in_tu,
                                   Av2XlayerContext* context) noexcept {
  // AV2 tile_group_obu( sz ) parser.
  // Section 5.19 ("Tile group OBU syntax") of the AV2 spec.
  if (context == nullptr) {
    return nullptr;
  }
  auto tg = std::make_unique<TileGroupState>();
  size_t start_bit_pos = get_position(bit_buffer);

  // is_first_tile_group  f(1)
  if (!ReadF(bit_buffer, 1, tg->is_first_tile_group)) {
    return nullptr;
  }
  if (tg->is_first_tile_group) {
    tg->frame_header_present_flag = 1;
  } else {
    // frame_header_present_flag  f(1)
    if (!ReadF(bit_buffer, 1, tg->frame_header_present_flag)) {
      return nullptr;
    }
  }
  if (tg->is_first_tile_group) {
    // frame_header( 1 )
    tg->frame_header = Av2FrameHeaderParser::ParseFrameHeader(
        bit_buffer, obu_type, obu_tlayer_id, obu_mlayer_id, first_picture_in_tu,
        context);
    if (tg->frame_header == nullptr) {
      return nullptr;
    }
    context->frame_header = tg->frame_header;
    context->TileNum = 0;
  } else if (context->frame_header == nullptr) {
    // a tile group with no frame header before it (SeenFrameHeader is 0)
#ifdef FPRINT_ERRORS
    fprintf(stderr, "error: tile group without a frame header\n");
#endif  // FPRINT_ERRORS
    return nullptr;
  } else if (tg->frame_header_present_flag) {
    // frame_header( 0 ): frame_header_copy()
    size_t bits = context->frame_header->NumFrameHeaderBits;
    for (size_t i = 0; i < bits; i++) {
      // header_bit[ i ]  f(1)
      uint32_t header_bit;
      if (!ReadF(bit_buffer, 1, header_bit)) {
        return nullptr;
      }
    }
    tg->num_header_bits_copied = bits;
  }
  tg->active_frame_header = context->frame_header;
  const auto& fh = *tg->active_frame_header;
  if (fh.bru_inactive) {
    // trailing_bits( remainingBits )
    size_t header_bits = get_position(bit_buffer) - start_bit_pos;
    if (header_bits > sz * 8 ||
        !trailing_bits(bit_buffer, sz * 8 - header_bits)) {
      return nullptr;
    }
    tg->frame_complete = true;
    return tg;
  }
  if (fh.tile_info == nullptr) {
    return nullptr;
  }
  const auto& ti = *fh.tile_info;
  tg->NumTiles = ti.TileCols * ti.TileRows;
  if (tg->NumTiles == 0) {
    return nullptr;
  }
  if (tg->NumTiles > 1) {
    // tile_start_and_end_present_flag  f(1)
    if (!ReadF(bit_buffer, 1, tg->tile_start_and_end_present_flag)) {
      return nullptr;
    }
  }
  if (tg->NumTiles == 1 || !tg->tile_start_and_end_present_flag) {
    tg->tg_start = 0;
    tg->tg_end = tg->NumTiles - 1;
  } else {
    uint32_t tile_bits = ti.TileColsLog2 + ti.TileRowsLog2;
    // tg_start  f(tileBits)
    // tg_end  f(tileBits)
    if (!ReadF(bit_buffer, tile_bits, tg->tg_start) ||
        !ReadF(bit_buffer, tile_bits, tg->tg_end)) {
      return nullptr;
    }
  }
  // Section 6.19: "It is a requirement of bitstream conformance that the
  // value of tg_end is greater than or equal to tg_start", "less than
  // NumTiles", and tg_start is "equal to the value of TileNum at the point
  // that tile_group_obu is invoked".
  if (tg->tg_end < tg->tg_start || tg->tg_end >= tg->NumTiles ||
      tg->tg_start != context->TileNum) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid tg_start/tg_end: %" PRIu32 "/%" PRIu32 "\n",
            tg->tg_start, tg->tg_end);
#endif  // FPRINT_ERRORS
    return nullptr;
  }
  if (fh.use_bru && tg->NumTiles > 1) {
    for (uint32_t tile_num = tg->tg_start; tile_num <= tg->tg_end; tile_num++) {
      // bru_tile_active  f(1)
      uint32_t bru_tile_active;
      if (!ReadF(bit_buffer, 1, bru_tile_active)) {
        return nullptr;
      }
      tg->bru_tile_active.push_back(bru_tile_active);
    }
  }
  // byte_alignment()
  if (!byte_alignment(bit_buffer)) {
    return nullptr;
  }
  size_t header_bytes = (get_position(bit_buffer) - start_bit_pos) / 8;
  if (header_bytes > sz) {
    return nullptr;
  }
  sz -= header_bytes;

  // tile_group_payload( sz ) (Section 5.20.1): the tile sizes
  for (uint32_t tile_num = tg->tg_start; tile_num <= tg->tg_end; tile_num++) {
    size_t tile_size;
    if (tile_num == tg->tg_end) {
      tile_size = sz;
    } else {
      // tile_size_minus_1  le(TileSizeBytes)
      uint64_t tile_size_minus_1;
      if (!ReadLe(bit_buffer, ti.TileSizeBytes, tile_size_minus_1)) {
        return nullptr;
      }
      tile_size = static_cast<size_t>(tile_size_minus_1) + 1;
      tg->tile_size_minus_1.push_back(static_cast<uint32_t>(tile_size_minus_1));
      if (tile_size + ti.TileSizeBytes > sz) {
#ifdef FPRINT_ERRORS
        fprintf(stderr, "invalid tile_size_minus_1: %" PRIu64 "\n",
                tile_size_minus_1);
#endif  // FPRINT_ERRORS
        return nullptr;
      }
      sz -= tile_size + ti.TileSizeBytes;
    }
    tg->tile_offset.push_back(get_current_offset(bit_buffer));
    tg->tile_size.push_back(tile_size);
    // the tile data (init_symbol( tileSize ), decode_tile(), and
    // exit_symbol()) is not parsed: skip it
    if (!bit_buffer->ConsumeBytes(tile_size)) {
      return nullptr;
    }
  }
  context->TileNum = tg->tg_end + 1;
  tg->frame_complete = (tg->tg_end == tg->NumTiles - 1);
  return tg;
}

#ifdef FDUMP_DEFINE
void Av2TileGroupParser::TileGroupState::fdump(FILE* outfp,
                                               int indent_level) const {
  fprintf(outfp, "tile_group_obu {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "is_first_tile_group: %" PRIu32, is_first_tile_group);
  if (!is_first_tile_group) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "frame_header_present_flag: %" PRIu32,
            frame_header_present_flag);
  }
  if (frame_header != nullptr) {
    fdump_indent_level(outfp, indent_level);
    frame_header->fdump(outfp, indent_level);
  }
  if (num_header_bits_copied > 0) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "frame_header_copy_bits: %zu", num_header_bits_copied);
  }
  if (NumTiles > 1) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "tile_start_and_end_present_flag: %" PRIu32,
            tile_start_and_end_present_flag);
    if (tile_start_and_end_present_flag) {
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "tg_start: %" PRIu32, tg_start);
      fdump_indent_level(outfp, indent_level);
      fprintf(outfp, "tg_end: %" PRIu32, tg_end);
    }
  }
  if (!bru_tile_active.empty()) {
    fdump_uint32_vector(outfp, indent_level, "bru_tile_active",
                        bru_tile_active);
  }
  if (!tile_size_minus_1.empty()) {
    fdump_uint32_vector(outfp, indent_level, "tile_size_minus_1",
                        tile_size_minus_1);
  }
  if (!tile_size.empty()) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "tile_sizes {");
    for (size_t size : tile_size) {
      fprintf(outfp, " %zu", size);
    }
    fprintf(outfp, " }");
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
