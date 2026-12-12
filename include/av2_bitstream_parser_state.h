/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "av2_common.h"
#include "av2_frame_header_parser.h"
#include "av2_multi_frame_header_parser.h"
#include "av2_sequence_header_parser.h"

namespace av2obu {

// The decoder state of an extended layer (Section 7.6, "Extended layer
// context management": load_xlayer_context() and save_xlayer_context()),
// restricted to what header parsing needs.
struct Av2XlayerContext {
  // save_sequence_header(): the sequence headers, by seq_header_id
  std::array<
      std::shared_ptr<struct Av2SequenceHeaderParser::SequenceHeaderState>,
      kMaxSeqNum>
      sequence_headers;
  // the multi frame headers, by mfhId
  std::array<
      std::shared_ptr<struct Av2MultiFrameHeaderParser::MultiFrameHeaderState>,
      kMaxMfhNum>
      multi_frame_headers;
  // the reference frame slots
  std::array<Av2RefFrameState, kNumRefFrames> refs;
  // FrameCounter (Section 7.23): -1 before the first frame
  int64_t FrameCounter = -1;
  // open loop key frame state (Section 5.18.2)
  uint32_t OlkEncountered = 0;
  std::array<uint32_t, kMaxNumMlayers> OlkRefresh = {};
  int32_t OlkTUOrderHint = 0;
  // the frame header of the frame being decoded (SeenFrameHeader is 1 iff
  // it is set), and the number of tiles already received (TileNum)
  std::shared_ptr<struct Av2FrameHeaderParser::FrameHeaderState> frame_header;
  uint32_t TileNum = 0;
};

// The state that persists across OBUs in a bitstream: one context per
// extended layer, and the global state.
class Av2BitstreamParserState {
 public:
  Av2BitstreamParserState() = default;
  ~Av2BitstreamParserState() = default;
  // disable copy ctor, move ctor, and copy&move assignments
  Av2BitstreamParserState(const Av2BitstreamParserState&) = delete;
  Av2BitstreamParserState(Av2BitstreamParserState&&) = delete;
  Av2BitstreamParserState& operator=(const Av2BitstreamParserState&) = delete;
  Av2BitstreamParserState& operator=(Av2BitstreamParserState&&) = delete;

  // The context of an extended layer (obu_xlayer_id 0..30), created on
  // first use. Section 7.6 indexes the contexts by streamID, which is the
  // obu_xlayer_id, or (in multistream decoder mode) the index of the
  // obu_xlayer_id in the MSDO sub_xlayer_id list: both give one context per
  // extended layer.
  Av2XlayerContext* GetXlayerContext(uint32_t xlayer_id) noexcept {
    if (xlayer_id >= kGlobalXlayerId) {
      return nullptr;
    }
    if (xlayer_contexts[xlayer_id] == nullptr) {
      xlayer_contexts[xlayer_id] = std::make_unique<Av2XlayerContext>();
    }
    return xlayer_contexts[xlayer_id].get();
  }

  // temporal_delimiter_obu() (Section 5.5): SeenFrameHeader = 0, in every
  // extended layer context
  void ResetSeenFrameHeader() noexcept {
    for (auto& context : xlayer_contexts) {
      if (context != nullptr) {
        context->frame_header = nullptr;
      }
    }
  }

  // the last sequence header seen (nullptr if none)
  std::shared_ptr<struct Av2SequenceHeaderParser::SequenceHeaderState>
      sequence_header;

  // FirstPictureInTU (Section 5.2.1): 1 after a temporal delimiter, 0 after
  // the first frame header
  uint32_t FirstPictureInTU = 1;

 private:
  std::array<std::unique_ptr<Av2XlayerContext>, kGlobalXlayerId>
      xlayer_contexts;
};

}  // namespace av2obu
