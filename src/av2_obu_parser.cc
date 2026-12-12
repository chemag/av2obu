/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_obu_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <memory>
#include <vector>

#include "av2_bitstream_parser_state.h"
#include "av2_common.h"
#include "av2_frame_header_parser.h"
#include "av2_multi_frame_header_parser.h"
#include "av2_obu_header_parser.h"
#include "av2_sequence_header_parser.h"
#include "av2_tile_group_parser.h"

namespace av2obu {

bool Av2ObuParser::ParsePayload(BitBuffer* bit_buffer, ObuState* obu,
                                Av2BitstreamParserState* state) noexcept {
  const auto& header = *obu->obu_header;
  Av2XlayerContext* context = nullptr;
  if (state != nullptr) {
    // load_xlayer_context( obu_xlayer_id ) (Section 7.6)
    context = state->GetXlayerContext(header.obu_xlayer_id);
  }

  switch (header.obu_type) {
    case OBU_SEQUENCE_HEADER: {
      std::shared_ptr<Av2SequenceHeaderParser::SequenceHeaderState>
          sequence_header =
              Av2SequenceHeaderParser::ParseSequenceHeader(bit_buffer);
      if (sequence_header == nullptr) {
        return false;
      }
      obu->sequence_header = sequence_header;
      if (state != nullptr) {
        state->sequence_header = sequence_header;
      }
      if (context != nullptr) {
        // save_sequence_header()
        context->sequence_headers[sequence_header->seq_header_id] =
            sequence_header;
      }
      return true;
    }

    case OBU_TEMPORAL_DELIMITER:
      // temporal_delimiter_obu() (Section 5.5): FirstPictureInTU = 1, and
      // SeenFrameHeader = 0
      if (state != nullptr) {
        state->FirstPictureInTU = 1;
        state->ResetSeenFrameHeader();
      }
      return true;

    case OBU_MULTI_FRAME_HEADER: {
      std::shared_ptr<Av2MultiFrameHeaderParser::MultiFrameHeaderState> mfh =
          Av2MultiFrameHeaderParser::ParseMultiFrameHeader(bit_buffer);
      if (mfh == nullptr) {
        return false;
      }
      mfh->MfhTLayerId = header.obu_tlayer_id;
      mfh->MfhMLayerId = header.obu_mlayer_id;
      obu->multi_frame_header = mfh;
      if (context != nullptr) {
        context->multi_frame_headers[mfh->mfhId] = mfh;
      }
      return true;
    }

    case OBU_LEADING_SEF:
    case OBU_REGULAR_SEF:
    case OBU_LEADING_TIP:
    case OBU_REGULAR_TIP:
    case OBU_BRIDGE_FRAME: {
      if (context == nullptr) {
        return false;
      }
      // frame_header( 1 )
      obu->frame_header = Av2FrameHeaderParser::ParseFrameHeader(
          bit_buffer, header.obu_type, header.obu_tlayer_id,
          header.obu_mlayer_id, state->FirstPictureInTU, context);
      if (obu->frame_header == nullptr) {
        return false;
      }
      state->FirstPictureInTU = 0;
      // decode_frame_wrapup(): these frames end with their frame header
      // (a bridge frame has no coded tile data)
      Av2FrameHeaderParser::UpdateReferenceFrames(*obu->frame_header, context);
      context->frame_header = nullptr;
      return true;
    }

    case OBU_CLOSED_LOOP_KEY:
    case OBU_OPEN_LOOP_KEY:
    case OBU_LEADING_TILE_GROUP:
    case OBU_REGULAR_TILE_GROUP:
    case OBU_SWITCH:
    case OBU_RAS_FRAME: {
      if (context == nullptr) {
        return false;
      }
      // tile_group_obu( obuPayloadSize )
      obu->tile_group = Av2TileGroupParser::ParseTileGroup(
          bit_buffer, obu->obu_payload_size, header.obu_type,
          header.obu_tlayer_id, header.obu_mlayer_id, state->FirstPictureInTU,
          context);
      if (obu->tile_group == nullptr) {
        // the frame cannot be decoded
        context->frame_header = nullptr;
        return false;
      }
      if (obu->tile_group->frame_header != nullptr) {
        state->FirstPictureInTU = 0;
      }
      if (obu->tile_group->frame_complete) {
        // decode_frame_wrapup()
        Av2FrameHeaderParser::UpdateReferenceFrames(
            *obu->tile_group->active_frame_header, context);
        context->frame_header = nullptr;
      }
      return true;
    }

    case OBU_MSDO:
      obu->multistream_decoder_operation =
          Av2MultistreamDecoderOperationParser::
              ParseMultistreamDecoderOperation(bit_buffer);
      return obu->multistream_decoder_operation != nullptr;

    case OBU_LAYER_CONFIGURATION_RECORD:
      obu->layer_config_record =
          Av2LayerConfigRecordParser::ParseLayerConfigRecord(
              bit_buffer, header.obu_xlayer_id);
      return obu->layer_config_record != nullptr;

    case OBU_ATLAS_SEGMENT:
      obu->atlas_segment_info =
          Av2AtlasSegmentInfoParser::ParseAtlasSegmentInfo(
              bit_buffer, header.obu_xlayer_id);
      return obu->atlas_segment_info != nullptr;

    case OBU_OPERATING_POINT_SET:
      obu->operating_point_set =
          Av2OperatingPointSetParser::ParseOperatingPointSet(
              bit_buffer, header.obu_xlayer_id);
      return obu->operating_point_set != nullptr;

    case OBU_BUFFER_REMOVAL_TIMING:
      obu->buffer_removal_timing =
          Av2BufferRemovalTimingParser::ParseBufferRemovalTiming(bit_buffer);
      return obu->buffer_removal_timing != nullptr;

    case OBU_QUANTIZATION_MATRIX:
      obu->quantizer_matrix =
          Av2QuantizerMatrixParser::ParseQuantizerMatrix(bit_buffer);
      return obu->quantizer_matrix != nullptr;

    case OBU_FILM_GRAIN:
      obu->film_grain = Av2FilmGrainParser::ParseFilmGrain(bit_buffer);
      return obu->film_grain != nullptr;

    case OBU_CONTENT_INTERPRETATION:
      obu->content_interpretation =
          Av2ContentInterpretationParser::ParseContentInterpretation(
              bit_buffer);
      return obu->content_interpretation != nullptr;

    case OBU_METADATA_SHORT:
      obu->metadata_short = Av2MetadataParser::ParseMetadataShort(
          bit_buffer, obu->obu_payload_size);
      return obu->metadata_short != nullptr;

    case OBU_METADATA_GROUP:
      obu->metadata_group = Av2MetadataParser::ParseMetadataGroup(
          bit_buffer, header.obu_xlayer_id);
      return obu->metadata_group != nullptr;

    case OBU_PADDING: {
      // padding_obu() (Section 5.16): obu_padding_length obu_padding_byte
      // bytes, then the trailing bits. obu_padding_length is not coded:
      // the last nonzero byte of the payload holds the trailing one bit.
      if (obu->obu_payload_size == 0) {
        obu->obu_padding_length = 0;
        return true;
      }
      const uint8_t* payload = bit_buffer->GetBytes();
      size_t last = obu->obu_payload_size;
      while (last > 0 && payload[last - 1] == 0) {
        last--;
      }
      if (last == 0) {
        // no trailing one bit
        return false;
      }
      obu->obu_padding_length = last - 1;
      // obu_padding_byte  f(8) (skipped)
      return bit_buffer->ConsumeBytes(obu->obu_padding_length);
    }

    default:
      // reserved_obu() (Section 5.3): "Decoders should ignore the entire
      // OBU if they do not understand the obu_type."
      return true;
  }
}

std::unique_ptr<Av2ObuParser::ObuState> Av2ObuParser::ParseObu(
    const uint8_t* data, size_t sz,
    Av2BitstreamParserState* bitstream_parser_state,
    ParsingOptions parsing_options) noexcept {
  (void)parsing_options;
  BitBuffer bit_buffer(data, sz);

  // AV2 open_bitstream_unit( sz ) parser.
  // Section 5.2.1 ("General OBU syntax") of the AV2 spec.
  auto obu = std::make_unique<ObuState>();

  // obu_header()
  obu->obu_header = Av2ObuHeaderParser::ParseObuHeader(&bit_buffer);
  if (obu->obu_header == nullptr) {
    return nullptr;
  }
  // obuPayloadSize = sz - 1 - obu_header_extension_flag
  size_t header_length = 1 + obu->obu_header->obu_header_extension_flag;
  obu->obu_payload_size = sz - header_length;
  obu->length = sz;

  // parse the payload in its own bit buffer, so that a payload parser
  // cannot read past the OBU end
  BitBuffer payload_bit_buffer(data + header_length, obu->obu_payload_size);
  uint32_t obu_type = obu->obu_header->obu_type;
  bool parsed =
      ParsePayload(&payload_bit_buffer, obu.get(), bitstream_parser_state);

  bool ignored = (obu_type == OBU_RESERVED_0) || (obu_type > OBU_PADDING);
  if (parsed && !ignored) {
    // usedArith = is_tile_group(): the tile data ends the OBU, and its
    // trailing bits are read by exit_symbol()
    bool used_arith = IsTileGroup(obu_type);
    size_t parsed_payload_bits = get_position(&payload_bit_buffer);
    size_t payload_bits = obu->obu_payload_size * 8;
    if (obu->obu_payload_size > 0 && !used_arith) {
      if (parsed_payload_bits >= payload_bits) {
        // no room for the trailing bits
#ifdef FPRINT_ERRORS
        fprintf(stderr, "error: %s payload has no trailing bits\n",
                ObuTypeToString(obu_type).c_str());
#endif  // FPRINT_ERRORS
        parsed = false;
      } else {
        size_t remaining_payload_bits = payload_bits - parsed_payload_bits;
        if (IsExtensibleObu(obu_type)) {
          // obu_extension_flag  f(1)
          if (!ReadF(&payload_bit_buffer, 1, obu->obu_extension_flag)) {
            parsed = false;
          } else if (obu->obu_extension_flag) {
            // obu_extension_data( remainingPayloadBits - 1 ): "shall be
            // ignored by conforming decoders"
            parsed = payload_bit_buffer.ConsumeBits(remaining_payload_bits - 1);
          } else {
            // trailing_bits( remainingPayloadBits - 1 )
            parsed =
                trailing_bits(&payload_bit_buffer, remaining_payload_bits - 1);
          }
        } else {
          // trailing_bits( remainingPayloadBits )
          parsed = trailing_bits(&payload_bit_buffer, remaining_payload_bits);
        }
#ifdef FPRINT_ERRORS
        if (!parsed) {
          fprintf(stderr, "error: invalid %s trailing bits\n",
                  ObuTypeToString(obu_type).c_str());
        }
#endif  // FPRINT_ERRORS
      }
    }
  }
  obu->payload_parsed = parsed;
  obu->parsed_length = get_current_offset(&payload_bit_buffer);
  return obu;
}

#ifdef FDUMP_DEFINE
void Av2ObuParser::ObuState::fdump(FILE* outfp, int indent_level,
                                   ParsingOptions parsing_options) const {
  fprintf(outfp, "obu {");
  indent_level = indent_level_incr(indent_level);

  if (parsing_options.add_offset) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "offset: 0x%08zx", offset);
  }

  if (parsing_options.add_length) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "length: %zu", length);
  }

  if (parsing_options.add_parsed_length) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "parsed_length: %zu", parsed_length);
  }

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "num_bytes_in_obu: %" PRIu64, num_bytes_in_obu);

  fdump_indent_level(outfp, indent_level);
  obu_header->fdump(outfp, indent_level);

  if (sequence_header != nullptr) {
    fdump_indent_level(outfp, indent_level);
    sequence_header->fdump(outfp, indent_level);
  }
  if (multi_frame_header != nullptr) {
    fdump_indent_level(outfp, indent_level);
    multi_frame_header->fdump(outfp, indent_level);
  }
  if (frame_header != nullptr) {
    fdump_indent_level(outfp, indent_level);
    frame_header->fdump(outfp, indent_level);
  }
  if (tile_group != nullptr) {
    fdump_indent_level(outfp, indent_level);
    tile_group->fdump(outfp, indent_level);
  }
#define FDUMP_PAYLOAD(payload)               \
  if ((payload) != nullptr) {                \
    fdump_indent_level(outfp, indent_level); \
    (payload)->fdump(outfp, indent_level);   \
  }
  FDUMP_PAYLOAD(multistream_decoder_operation)
  FDUMP_PAYLOAD(layer_config_record)
  FDUMP_PAYLOAD(atlas_segment_info)
  FDUMP_PAYLOAD(operating_point_set)
  FDUMP_PAYLOAD(buffer_removal_timing)
  FDUMP_PAYLOAD(quantizer_matrix)
  FDUMP_PAYLOAD(film_grain)
  FDUMP_PAYLOAD(content_interpretation)
  FDUMP_PAYLOAD(metadata_short)
  FDUMP_PAYLOAD(metadata_group)
#undef FDUMP_PAYLOAD
  if (obu_header->obu_type == OBU_PADDING) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "padding_obu { obu_padding_length: %zu }",
            obu_padding_length);
  }

  if (IsExtensibleObu(obu_header->obu_type) && obu_payload_size > 0) {
    fdump_indent_level(outfp, indent_level);
    fprintf(outfp, "obu_extension_flag: %" PRIu32, obu_extension_flag);
  }

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
