/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <memory>

#include "av2_atlas_segment_info_parser.h"
#include "av2_bitstream_parser_state.h"
#include "av2_buffer_removal_timing_parser.h"
#include "av2_common.h"
#include "av2_content_interpretation_parser.h"
#include "av2_film_grain_parser.h"
#include "av2_frame_header_parser.h"
#include "av2_layer_config_record_parser.h"
#include "av2_metadata_parser.h"
#include "av2_multi_frame_header_parser.h"
#include "av2_multistream_decoder_operation_parser.h"
#include "av2_obu_header_parser.h"
#include "av2_operating_point_set_parser.h"
#include "av2_quantizer_matrix_parser.h"
#include "av2_sequence_header_parser.h"
#include "av2_tile_group_parser.h"
#include "rtc_common.h"

namespace av2obu {

// A class for parsing out an OBU (`open_bitstream_unit( sz )`, as defined in
// Section 5.2.1 of the AV2 spec).
class Av2ObuParser {
 public:
  // The parsed state of the OBU.
  struct ObuState {
    ObuState() = default;
    ~ObuState() = default;
    // disable copy ctor, move ctor, and copy&move assignments
    ObuState(const ObuState&) = delete;
    ObuState(ObuState&&) = delete;
    ObuState& operator=(const ObuState&) = delete;
    ObuState& operator=(ObuState&&) = delete;

#ifdef FDUMP_DEFINE
    void fdump(FILE* outfp, int indent_level,
               ParsingOptions parsing_options) const;
#endif  // FDUMP_DEFINE

    // metadata (not part of the OBU syntax)
    // offset of the OBU (its num_bytes_in_obu) in the parsed buffer
    size_t offset = 0;
    // full OBU length: num_bytes_in_obu field + obu_header() + payload
    size_t length = 0;
    // bytes of the payload actually consumed by the payload parser
    size_t parsed_length = 0;
    // num_bytes_in_obu (Annex B.2, set by the bitstream parser)
    uint64_t num_bytes_in_obu = 0;

    // contents
    std::unique_ptr<struct Av2ObuHeaderParser::ObuHeaderState> obu_header;
    // obuPayloadSize
    size_t obu_payload_size = 0;
    // payloads (at most one is set, depending on obu_type)
    std::shared_ptr<struct Av2SequenceHeaderParser::SequenceHeaderState>
        sequence_header;
    std::shared_ptr<struct Av2MultiFrameHeaderParser::MultiFrameHeaderState>
        multi_frame_header;
    // frame_header( 1 ) of a show existing, TIP, or bridge frame OBU
    std::shared_ptr<struct Av2FrameHeaderParser::FrameHeaderState> frame_header;
    std::unique_ptr<struct Av2TileGroupParser::TileGroupState> tile_group;
    std::unique_ptr<struct Av2MultistreamDecoderOperationParser::
                        MultistreamDecoderOperationState>
        multistream_decoder_operation;
    std::unique_ptr<struct Av2LayerConfigRecordParser::LayerConfigRecordState>
        layer_config_record;
    std::unique_ptr<struct Av2AtlasSegmentInfoParser::AtlasSegmentInfoState>
        atlas_segment_info;
    std::unique_ptr<struct Av2OperatingPointSetParser::OperatingPointSetState>
        operating_point_set;
    std::unique_ptr<
        struct Av2BufferRemovalTimingParser::BufferRemovalTimingState>
        buffer_removal_timing;
    std::unique_ptr<struct Av2QuantizerMatrixParser::QuantizerMatrixState>
        quantizer_matrix;
    std::unique_ptr<struct Av2FilmGrainParser::FilmGrainState> film_grain;
    std::unique_ptr<
        struct Av2ContentInterpretationParser::ContentInterpretationState>
        content_interpretation;
    std::unique_ptr<struct Av2MetadataParser::MetadataShortState>
        metadata_short;
    std::unique_ptr<struct Av2MetadataParser::MetadataGroupState>
        metadata_group;
    // padding_obu(): obu_padding_length
    size_t obu_padding_length = 0;
    // is_extensible_obu(): obu_extension_flag
    uint32_t obu_extension_flag = 0;
    // true if the payload syntax we parse for this obu_type was parsed
    // (including its trailing bits): empty payloads (temporal delimiter)
    // and payloads we do not parse (padding, reserved) count as parsed
    bool payload_parsed = false;
  };

  // Parse an OBU of sz bytes (open_bitstream_unit( sz )) from the supplied
  // buffer. Returns nullptr only if the OBU header cannot be parsed.
  static std::unique_ptr<ObuState> ParseObu(
      const uint8_t* data, size_t sz,
      Av2BitstreamParserState* bitstream_parser_state,
      ParsingOptions parsing_options) noexcept;

 private:
  static bool ParsePayload(BitBuffer* bit_buffer, ObuState* obu,
                           Av2BitstreamParserState* state) noexcept;
};

}  // namespace av2obu
