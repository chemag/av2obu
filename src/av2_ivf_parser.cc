/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_ivf_parser.h"

#include <stdio.h>

#include <cinttypes>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>

#include "av2_common.h"

namespace {
uint32_t read_le16(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8U);
}

uint32_t read_le32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8U) |
         (static_cast<uint32_t>(p[2]) << 16U) |
         (static_cast<uint32_t>(p[3]) << 24U);
}

uint64_t read_le64(const uint8_t* p) {
  return static_cast<uint64_t>(read_le32(p)) |
         (static_cast<uint64_t>(read_le32(p + 4)) << 32U);
}
}  // namespace

namespace av2obu {

bool Av2IvfParser::IsIvf(const uint8_t* data, size_t length) noexcept {
  return (data != nullptr) && (length >= 4) && (memcmp(data, "DKIF", 4) == 0);
}

std::unique_ptr<Av2IvfParser::IvfState> Av2IvfParser::ParseIvf(
    const uint8_t* data, size_t length) noexcept {
  if (!IsIvf(data, length) || length < kIvfFileHeaderSize) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "error: not an IVF file\n");
#endif  // FPRINT_ERRORS
    return nullptr;
  }

  auto ivf = std::make_unique<IvfState>();

  // file header (all fields little-endian)
  ivf->signature = std::string(reinterpret_cast<const char*>(data), 4);
  ivf->version = read_le16(data + 4);
  ivf->header_size = read_le16(data + 6);
  ivf->fourcc = std::string(reinterpret_cast<const char*>(data + 8), 4);
  ivf->width = read_le16(data + 12);
  ivf->height = read_le16(data + 14);
  ivf->timebase_denominator = read_le32(data + 16);
  ivf->timebase_numerator = read_le32(data + 20);
  ivf->num_frames = read_le32(data + 24);
  // bytes 28-31 are unused

  if (ivf->header_size < kIvfFileHeaderSize || ivf->header_size > length) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "error: invalid IVF header size: %" PRIu32 "\n",
            ivf->header_size);
#endif  // FPRINT_ERRORS
    return nullptr;
  }

  // frames
  size_t offset = ivf->header_size;
  while (length - offset >= kIvfFrameHeaderSize) {
    IvfFrameState frame;
    frame.frame_size = read_le32(data + offset);
    frame.pts = read_le64(data + offset + 4);
    offset += kIvfFrameHeaderSize;
    if (frame.frame_size > length - offset) {
#ifdef FPRINT_ERRORS
      fprintf(stderr,
              "error: truncated IVF frame: %" PRIu32 " bytes, only %zu left\n",
              frame.frame_size, length - offset);
#endif  // FPRINT_ERRORS
      break;
    }
    frame.offset = offset;
    ivf->frames.push_back(frame);
    offset += frame.frame_size;
  }

  return ivf;
}

#ifdef FDUMP_DEFINE
void Av2IvfParser::IvfState::fdump(FILE* outfp, int indent_level) const {
  fprintf(outfp, "ivf_header {");
  indent_level = indent_level_incr(indent_level);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "signature: %s", signature.c_str());

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "version: %" PRIu32, version);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "header_size: %" PRIu32, header_size);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "fourcc: %s", fourcc.c_str());

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "width: %" PRIu32, width);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "height: %" PRIu32, height);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "timebase_denominator: %" PRIu32, timebase_denominator);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "timebase_numerator: %" PRIu32, timebase_numerator);

  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "num_frames: %" PRIu32, num_frames);

  indent_level = indent_level_decr(indent_level);
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "}");
}
#endif  // FDUMP_DEFINE

}  // namespace av2obu
