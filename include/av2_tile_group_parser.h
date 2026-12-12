/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>
#include <vector>

#include "av2_common.h"
#include "av2_frame_header_parser.h"
#include "rtc_common.h"

namespace av2obu {

struct Av2XlayerContext;

// A class for parsing out a tile group OBU (`tile_group_obu( sz )`, as
// defined in Section 5.19 of the AV2 spec): the tile group header, with the
// frame header it may carry, and the tile sizes of the tile group payload
// (`tile_group_payload( sz )`, Section 5.20.1). The tile data
// (decode_tile()) is entropy coded, and it is not parsed.
class Av2TileGroupParser {
 public:
  // The parsed state of the tile group OBU.
  struct TileGroupState {
    TileGroupState() = default;
    ~TileGroupState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    TileGroupState(const TileGroupState&) = delete;
    TileGroupState(TileGroupState&&) = delete;
    TileGroupState& operator=(const TileGroupState&) = delete;
    TileGroupState& operator=(TileGroupState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level) const;
#endif  // FDUMP_DEFINE

    // contents
    uint32_t is_first_tile_group = 0;
    uint32_t frame_header_present_flag = 0;
    // frame_header( 1 ) (if is_first_tile_group), or nullptr
    std::shared_ptr<struct Av2FrameHeaderParser::FrameHeaderState> frame_header;
    // frame_header_copy(): the number of header_bit read
    size_t num_header_bits_copied = 0;
    uint32_t NumTiles = 0;
    uint32_t tile_start_and_end_present_flag = 0;
    uint32_t tg_start = 0;
    uint32_t tg_end = 0;
    std::vector<uint32_t> bru_tile_active;
    // per tile: tile_size_minus_1 (coded for all but the last one), and the
    // offset and size of the tile data in the OBU payload
    std::vector<uint32_t> tile_size_minus_1;
    std::vector<size_t> tile_offset;
    std::vector<size_t> tile_size;

    // derived: the frame header that applies to this tile group, and
    // whether this tile group completes the frame
    std::shared_ptr<struct Av2FrameHeaderParser::FrameHeaderState>
        active_frame_header;
    bool frame_complete = false;
  };

  // Parse the tile group OBU payload (sz bytes) from the supplied buffer.
  static std::unique_ptr<TileGroupState> ParseTileGroup(
      BitBuffer* bit_buffer, size_t sz, uint32_t obu_type,
      uint32_t obu_tlayer_id, uint32_t obu_mlayer_id,
      uint32_t first_picture_in_tu, Av2XlayerContext* context) noexcept;
};

}  // namespace av2obu
