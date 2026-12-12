/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_common.h"

#include <stdio.h>

#include <atomic>
#include <cinttypes>
#include <cstdint>
#include <string>
#include <vector>

namespace av2obu {

namespace {
ReadTraceCallback read_trace_callback = nullptr;
void* read_trace_ctx = nullptr;
// nesting depth of the descriptor reads (only the outermost is reported)
int read_trace_depth = 0;

// Reports a descriptor read (see SetReadTraceCallback()) when it goes out
// of scope, if Done() was called (i.e. the read succeeded), and it is not
// part of another descriptor read.
class ReadTraceScope {
 public:
  ReadTraceScope(BitBuffer* bit_buffer, const char* kind)
      : bit_buffer_(bit_buffer), kind_(kind), start_(get_position(bit_buffer)) {
    read_trace_depth++;
  }
  ~ReadTraceScope() {
    read_trace_depth--;
    if (done_ && read_trace_depth == 0 && read_trace_callback != nullptr) {
      read_trace_callback(read_trace_ctx, bit_buffer_->GetBytes(), start_,
                          get_position(bit_buffer_) - start_, value_, kind_);
    }
  }
  ReadTraceScope(const ReadTraceScope&) = delete;
  ReadTraceScope& operator=(const ReadTraceScope&) = delete;
  // returns true, so that it can be used as "return scope.Done(value);"
  bool Done(int64_t value) {
    done_ = true;
    value_ = value;
    return true;
  }

 private:
  BitBuffer* bit_buffer_;
  const char* kind_;
  size_t start_;
  bool done_ = false;
  int64_t value_ = 0;
};
}  // namespace

void SetReadTraceCallback(ReadTraceCallback callback, void* ctx) noexcept {
  read_trace_callback = callback;
  read_trace_ctx = ctx;
}

std::string ObuTypeToString(uint32_t obu_type) {
  switch (obu_type) {
    case OBU_SEQUENCE_HEADER:
      return "OBU_SEQUENCE_HEADER";
    case OBU_TEMPORAL_DELIMITER:
      return "OBU_TEMPORAL_DELIMITER";
    case OBU_MULTI_FRAME_HEADER:
      return "OBU_MULTI_FRAME_HEADER";
    case OBU_CLOSED_LOOP_KEY:
      return "OBU_CLOSED_LOOP_KEY";
    case OBU_OPEN_LOOP_KEY:
      return "OBU_OPEN_LOOP_KEY";
    case OBU_LEADING_TILE_GROUP:
      return "OBU_LEADING_TILE_GROUP";
    case OBU_REGULAR_TILE_GROUP:
      return "OBU_REGULAR_TILE_GROUP";
    case OBU_METADATA_SHORT:
      return "OBU_METADATA_SHORT";
    case OBU_METADATA_GROUP:
      return "OBU_METADATA_GROUP";
    case OBU_SWITCH:
      return "OBU_SWITCH";
    case OBU_LEADING_SEF:
      return "OBU_LEADING_SEF";
    case OBU_REGULAR_SEF:
      return "OBU_REGULAR_SEF";
    case OBU_LEADING_TIP:
      return "OBU_LEADING_TIP";
    case OBU_REGULAR_TIP:
      return "OBU_REGULAR_TIP";
    case OBU_BUFFER_REMOVAL_TIMING:
      return "OBU_BUFFER_REMOVAL_TIMING";
    case OBU_LAYER_CONFIGURATION_RECORD:
      return "OBU_LAYER_CONFIGURATION_RECORD";
    case OBU_ATLAS_SEGMENT:
      return "OBU_ATLAS_SEGMENT";
    case OBU_OPERATING_POINT_SET:
      return "OBU_OPERATING_POINT_SET";
    case OBU_BRIDGE_FRAME:
      return "OBU_BRIDGE_FRAME";
    case OBU_MSDO:
      return "OBU_MSDO";
    case OBU_RAS_FRAME:
      return "OBU_RAS_FRAME";
    case OBU_QUANTIZATION_MATRIX:
      return "OBU_QUANTIZATION_MATRIX";
    case OBU_FILM_GRAIN:
      return "OBU_FILM_GRAIN";
    case OBU_CONTENT_INTERPRETATION:
      return "OBU_CONTENT_INTERPRETATION";
    case OBU_PADDING:
      return "OBU_PADDING";
    default:
      return "OBU_RESERVED";
  }
}

bool IsTipFrame(uint32_t obu_type) noexcept {
  return obu_type == OBU_LEADING_TIP || obu_type == OBU_REGULAR_TIP;
}

bool IsSef(uint32_t obu_type) noexcept {
  return obu_type == OBU_LEADING_SEF || obu_type == OBU_REGULAR_SEF;
}

bool IsTileGroup(uint32_t obu_type) noexcept {
  return obu_type == OBU_LEADING_TILE_GROUP ||
         obu_type == OBU_REGULAR_TILE_GROUP ||
         obu_type == OBU_CLOSED_LOOP_KEY || obu_type == OBU_OPEN_LOOP_KEY ||
         obu_type == OBU_SWITCH || obu_type == OBU_RAS_FRAME;
}

bool IsExtensibleObu(uint32_t obu_type) noexcept {
  return obu_type == OBU_SEQUENCE_HEADER ||
         obu_type == OBU_MULTI_FRAME_HEADER ||
         obu_type == OBU_LAYER_CONFIGURATION_RECORD ||
         obu_type == OBU_CONTENT_INTERPRETATION ||
         obu_type == OBU_OPERATING_POINT_SET || obu_type == OBU_ATLAS_SEGMENT;
}

bool IsFrameObu(uint32_t obu_type) noexcept {
  return IsSef(obu_type) || IsTipFrame(obu_type) ||
         obu_type == OBU_BRIDGE_FRAME || IsTileGroup(obu_type);
}

std::string ChromaFormatToString(uint32_t chroma_format_idc) {
  switch (chroma_format_idc) {
    case CHROMA_FORMAT_420:
      return "4:2:0";
    case CHROMA_FORMAT_400:
      return "4:0:0";
    case CHROMA_FORMAT_444:
      return "4:4:4";
    case CHROMA_FORMAT_422:
      return "4:2:2";
    default:
      return "reserved";
  }
}

uint32_t BitDepthIdcToBitDepth(uint32_t bit_depth_idc) noexcept {
  switch (bit_depth_idc) {
    case 0:
      return 10;
    case 1:
      return 8;
    default:
      return 0;
  }
}

std::string FrameTypeToString(uint32_t frame_type) {
  switch (frame_type) {
    case KEY_FRAME:
      return "KEY_FRAME";
    case INTER_FRAME:
      return "INTER_FRAME";
    case INTRA_ONLY_FRAME:
      return "INTRA_ONLY_FRAME";
    case SWITCH_FRAME:
      return "SWITCH_FRAME";
    default:
      return "UNKNOWN";
  }
}

std::string MetadataTypeToString(uint32_t metadata_type) {
  switch (metadata_type) {
    case METADATA_TYPE_HDR_CLL:
      return "METADATA_TYPE_HDR_CLL";
    case METADATA_TYPE_HDR_MDCV:
      return "METADATA_TYPE_HDR_MDCV";
    case METADATA_TYPE_ITUT_T35:
      return "METADATA_TYPE_ITUT_T35";
    case METADATA_TYPE_TIMECODE:
      return "METADATA_TYPE_TIMECODE";
    case METADATA_TYPE_DECODED_FRAME_HASH:
      return "METADATA_TYPE_DECODED_FRAME_HASH";
    case METADATA_TYPE_BANDING_HINTS:
      return "METADATA_TYPE_BANDING_HINTS";
    case METADATA_TYPE_ICC_PROFILE:
      return "METADATA_TYPE_ICC_PROFILE";
    case METADATA_TYPE_SCAN_TYPE:
      return "METADATA_TYPE_SCAN_TYPE";
    case METADATA_TYPE_TEMPORAL_POINT_INFO:
      return "METADATA_TYPE_TEMPORAL_POINT_INFO";
    case METADATA_TYPE_USER_DATA_UNREGISTERED:
      return "METADATA_TYPE_USER_DATA_UNREGISTERED";
    default:
      return "METADATA_TYPE_RESERVED";
  }
}

uint32_t SbSizeNum4x4(uint32_t sb_size) noexcept {
  switch (sb_size) {
    case BLOCK_256X256:
      return 64;
    case BLOCK_128X128:
      return 32;
    default:
      return 16;
  }
}

uint32_t SbSizeMiLog2(uint32_t sb_size) noexcept {
  switch (sb_size) {
    case BLOCK_256X256:
      return 6;
    case BLOCK_128X128:
      return 5;
    default:
      return 4;
  }
}

uint32_t SbSizeWidth(uint32_t sb_size) noexcept {
  return SbSizeNum4x4(sb_size) * kMiSize;
}

// Section 4.11.2 ("f(n)").
bool ReadF(BitBuffer* bit_buffer, size_t n, uint32_t& value) noexcept {
  if (n == 0) {
    value = 0;
    return true;
  }
  if (n > 32) {
    return false;
  }
  ReadTraceScope scope(bit_buffer, "f");
  if (!bit_buffer->ReadBits(n, value)) {
    return false;
  }
  return scope.Done(value);
}

// Section 4.11.6 ("leb128()").
bool ReadLeb128(BitBuffer* bit_buffer, uint64_t& value,
                uint32_t* leb128_bytes) noexcept {
  ReadTraceScope scope(bit_buffer, "leb128");
  value = 0;
  for (uint32_t i = 0; i < 8; i++) {
    // leb128_byte  f(8)
    uint32_t leb128_byte;
    if (!bit_buffer->ReadBits(8, leb128_byte)) {
      return false;
    }
    value |= (static_cast<uint64_t>(leb128_byte & 0x7fU) << (i * 7));
    if (!(leb128_byte & 0x80U)) {
      if (leb128_bytes != nullptr) {
        *leb128_bytes = i + 1;
      }
      // Section 4.11.6: "It is a requirement of bitstream conformance that
      // the value returned from the leb128 parsing process is less than or
      // equal to (1 << 32) - 1."
      if (value > UINT32_MAX) {
#ifdef FPRINT_ERRORS
        fprintf(stderr, "invalid leb128: value larger than 2^32 - 1\n");
#endif  // FPRINT_ERRORS
        return false;
      }
      return scope.Done(static_cast<int64_t>(value));
    }
  }
  // Section 4.11.6: "It is a requirement of bitstream conformance that the
  // most significant bit of leb128_byte is equal to 0 if i is equal to 7."
#ifdef FPRINT_ERRORS
  fprintf(stderr, "invalid leb128: more than 8 bytes\n");
#endif  // FPRINT_ERRORS
  return false;
}

// Section 4.11.3 ("uvlc()").
bool ReadUvlc(BitBuffer* bit_buffer, uint32_t& value) noexcept {
  ReadTraceScope scope(bit_buffer, "uvlc");
  uint32_t leading_zeros = 0;
  while (true) {
    // done  f(1)
    uint32_t done;
    if (!bit_buffer->ReadBits(1, done)) {
      return false;
    }
    if (done) {
      break;
    }
    leading_zeros++;
  }
  // Section 4.11.3: "It is a requirement of bitstream conformance that
  // leadingZeros is less than 32 when this function returns."
  if (leading_zeros >= 32) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid uvlc(): %" PRIu32 " leading zeros\n",
            leading_zeros);
#endif  // FPRINT_ERRORS
    return false;
  }
  // value  f(leadingZeros)
  uint32_t uvlc_value;
  if (!ReadF(bit_buffer, leading_zeros, uvlc_value)) {
    return false;
  }
  value = static_cast<uint32_t>(
      uvlc_value + ((static_cast<uint64_t>(1) << leading_zeros) - 1));
  return scope.Done(value);
}

// Section 4.11.4 ("svlc()").
bool ReadSvlc(BitBuffer* bit_buffer, int32_t& value) noexcept {
  ReadTraceScope scope(bit_buffer, "svlc");
  uint32_t uvalue;
  if (!ReadUvlc(bit_buffer, uvalue)) {
    return false;
  }
  // half = (value + 1) >> 1
  int64_t half = static_cast<int64_t>((uint64_t{uvalue} + 1U) >> 1U);
  value = static_cast<int32_t>((uvalue & 1U) ? half : -half);
  return scope.Done(value);
}

// Section 4.11.5 ("le(n)").
bool ReadLe(BitBuffer* bit_buffer, size_t n, uint64_t& value) noexcept {
  if (n > 8) {
    return false;
  }
  ReadTraceScope scope(bit_buffer, "le");
  value = 0;
  for (size_t i = 0; i < n; i++) {
    // byte  f(8)
    uint32_t byte;
    if (!bit_buffer->ReadBits(8, byte)) {
      return false;
    }
    value |= static_cast<uint64_t>(byte) << (i * 8);
  }
  return scope.Done(static_cast<int64_t>(value));
}

// Section 4.11.7 ("su(n)").
bool ReadSu(BitBuffer* bit_buffer, size_t n, int32_t& value) noexcept {
  if (n == 0 || n > 32) {
    return false;
  }
  ReadTraceScope scope(bit_buffer, "su");
  uint32_t bits;
  if (!bit_buffer->ReadBits(n, bits)) {
    return false;
  }
  // signMask = 1 << (n - 1); if (value & signMask) value -= 2 * signMask
  const uint64_t sign_mask = uint64_t{1} << (n - 1);
  int64_t svalue = static_cast<int64_t>(bits);
  if ((bits & sign_mask) != 0) {
    svalue -= 2 * static_cast<int64_t>(sign_mask);
  }
  value = static_cast<int32_t>(svalue);
  return scope.Done(value);
}

// Section 4.11.8 ("ns(n)").
bool ReadNs(BitBuffer* bit_buffer, uint32_t n, uint32_t& value) noexcept {
  if (n == 0) {
    return false;
  }
  ReadTraceScope scope(bit_buffer, "ns");
  // w = FloorLog2(n) + 1; m = (1 << w) - n
  uint32_t w = FloorLog2(n) + 1;
  uint64_t m = (static_cast<uint64_t>(1) << w) - n;
  // v  f(w - 1)
  uint32_t v;
  if (!ReadF(bit_buffer, w - 1, v)) {
    return false;
  }
  if (v < m) {
    value = v;
    return scope.Done(value);
  }
  // extra_bit  f(1)
  uint32_t extra_bit;
  if (!bit_buffer->ReadBits(1, extra_bit)) {
    return false;
  }
  value =
      static_cast<uint32_t>((static_cast<uint64_t>(v) << 1U) - m + extra_bit);
  return scope.Done(value);
}

// Section 4.11.9 ("tu(mx)").
bool ReadTu(BitBuffer* bit_buffer, uint32_t mx, uint32_t& value) noexcept {
  ReadTraceScope scope(bit_buffer, "tu");
  for (uint32_t idx = 0; idx < mx; idx++) {
    // tu_bit  f(1)
    uint32_t tu_bit;
    if (!bit_buffer->ReadBits(1, tu_bit)) {
      return false;
    }
    if (tu_bit == 0) {
      value = idx;
      return scope.Done(value);
    }
  }
  value = mx;
  return scope.Done(value);
}

// Section 4.11.10 ("rg(n)").
bool ReadRg(BitBuffer* bit_buffer, size_t n, uint32_t& value) noexcept {
  ReadTraceScope scope(bit_buffer, "rg");
  for (uint32_t q = 0; q < 32; q++) {
    // rg_bit  f(1)
    uint32_t rg_bit;
    if (!bit_buffer->ReadBits(1, rg_bit)) {
      return false;
    }
    if (rg_bit == 0) {
      // remainder  f(n)
      uint32_t remainder;
      if (!ReadF(bit_buffer, n, remainder)) {
        return false;
      }
      uint64_t v = (static_cast<uint64_t>(q) << n) + remainder;
      if (v > UINT32_MAX) {
        return false;
      }
      value = static_cast<uint32_t>(v);
      return scope.Done(value);
    }
  }
  // Section 4.11.10: "It is a requirement of bitstream conformance that
  // this descriptor never returns a value less than 0."
#ifdef FPRINT_ERRORS
  fprintf(stderr, "invalid rg(): 32 one bits\n");
#endif  // FPRINT_ERRORS
  return false;
}

// Section 5.18.9.5 ("Decode subexp syntax").
bool DecodeSubexp(BitBuffer* bit_buffer, int32_t num_syms, uint32_t k,
                  int32_t& value) noexcept {
  ReadTraceScope scope(bit_buffer, "subexp");
  uint32_t i = 0;
  int64_t mk = 0;
  while (true) {
    uint32_t b2 = i ? k + i - 1 : k;
    if (b2 > 30) {
      return false;
    }
    int64_t a = static_cast<int64_t>(uint64_t{1} << b2);
    if (num_syms <= mk + 3 * a) {
      // subexp_final_bits  ns(numSyms - mk)
      uint32_t subexp_final_bits;
      if (num_syms - mk <= 0 ||
          !ReadNs(bit_buffer, static_cast<uint32_t>(num_syms - mk),
                  subexp_final_bits)) {
        return false;
      }
      value = static_cast<int32_t>(subexp_final_bits + mk);
      return scope.Done(value);
    }
    // subexp_more_bits  f(1)
    uint32_t subexp_more_bits;
    if (!bit_buffer->ReadBits(1, subexp_more_bits)) {
      return false;
    }
    if (subexp_more_bits) {
      i++;
      mk += a;
    } else {
      // subexp_bits  f(b2)
      uint32_t subexp_bits;
      if (!ReadF(bit_buffer, b2, subexp_bits)) {
        return false;
      }
      value = static_cast<int32_t>(subexp_bits + mk);
      return scope.Done(value);
    }
  }
}

// Section 5.18.9.6 ("Inverse recenter function"). v is a decode_subexp()
// value, so it is never negative, and v & 1 and v >> 1 are v % 2 and v / 2.
int32_t InverseRecenter(int32_t r, int32_t v) noexcept {
  if (v > 2 * r) {
    return v;
  } else if (v % 2 != 0) {
    return r - ((v + 1) / 2);
  }
  return r + (v / 2);
}

// Section 5.18.9.4 ("Decode unsigned subexp with ref syntax").
bool DecodeUnsignedSubexpWithRef(BitBuffer* bit_buffer, int32_t mx, int32_t r,
                                 uint32_t k, int32_t& value) noexcept {
  ReadTraceScope scope(bit_buffer, "subexp");
  int32_t v;
  if (!DecodeSubexp(bit_buffer, mx, k, v)) {
    return false;
  }
  // (r << 1) <= mx, with r possibly negative: a multiplication
  if (2 * static_cast<int64_t>(r) <= mx) {
    value = InverseRecenter(r, v);
  } else {
    value = mx - 1 - InverseRecenter(mx - 1 - r, v);
  }
  return scope.Done(value);
}

// Section 5.18.9.3 ("Decode signed subexp with ref syntax").
bool DecodeSignedSubexpWithRef(BitBuffer* bit_buffer, int32_t low, int32_t high,
                               int32_t r, uint32_t k, int32_t& value) noexcept {
  ReadTraceScope scope(bit_buffer, "subexp");
  int32_t x;
  if (!DecodeUnsignedSubexpWithRef(bit_buffer, high - low, r - low, k, x)) {
    return false;
  }
  value = x + low;
  return scope.Done(value);
}

// Section 4.8: "FloorLog2(x) [...] the floor of the base 2 logarithm of
// the input x."
uint32_t FloorLog2(uint64_t x) noexcept {
  uint32_t s = 0;
  while (x > 1) {
    x >>= 1U;
    s++;
  }
  return s;
}

// Section 4.8: CeilLog2( x ) { if ( x < 2 ) return 0; i = 1; p = 2;
// while ( p < x ) { i++; p = p << 1 } return i }
uint32_t CeilLog2(uint32_t x) noexcept {
  if (x < 2) {
    return 0;
  }
  uint32_t i = 1;
  uint64_t p = 2;
  while (p < x) {
    i++;
    p <<= 1U;
  }
  return i;
}

int32_t Clip3(int32_t x, int32_t y, int32_t z) noexcept {
  if (z < x) {
    return x;
  }
  if (z > y) {
    return y;
  }
  return z;
}

// Section 4.8 ("Round2Signed").
int32_t Round2Signed(int64_t x, uint32_t n) noexcept {
  if (n == 0) {
    return static_cast<int32_t>(x);
  }
  // Round2( x, n ) on |x|, with the sign put back: the shift is on a value
  // that is not negative, so take it in uint64_t
  const uint64_t round = uint64_t{1} << (n - 1);
  if (x >= 0) {
    return static_cast<int32_t>((static_cast<uint64_t>(x) + round) >> n);
  }
  return static_cast<int32_t>(
      -static_cast<int64_t>((static_cast<uint64_t>(-x) + round) >> n));
}

// Section 5.18.7.7: tile_log2( blkSize, target ) {
//   for ( k = 0; ( blkSize << k ) < target; k++ ) { }
//   return k
// }
uint32_t TileLog2(uint32_t blk_size, uint32_t target) noexcept {
  uint32_t k = 0;
  // the shift is done in 64 bits, and k capped, so that a bitstream-chosen
  // target cannot overflow it
  while (k < 32 && (static_cast<uint64_t>(blk_size) << k) < target) {
    k++;
  }
  return k;
}

bool byte_aligned(BitBuffer* bit_buffer) noexcept {
  size_t out_byte_offset, out_bit_offset;
  bit_buffer->GetCurrentOffset(&out_byte_offset, &out_bit_offset);
  return (out_bit_offset == 0);
}

size_t get_position(BitBuffer* bit_buffer) noexcept {
  size_t out_byte_offset, out_bit_offset;
  bit_buffer->GetCurrentOffset(&out_byte_offset, &out_bit_offset);
  return 8 * out_byte_offset + out_bit_offset;
}

size_t get_current_offset(BitBuffer* bit_buffer) noexcept {
  size_t out_byte_offset, out_bit_offset;
  bit_buffer->GetCurrentOffset(&out_byte_offset, &out_bit_offset);
  return out_byte_offset + ((out_bit_offset == 0) ? 0 : 1);
}

bool byte_alignment(BitBuffer* bit_buffer) noexcept {
  if (byte_aligned(bit_buffer)) {
    return true;
  }
  ReadTraceScope scope(bit_buffer, "align");
  while (!byte_aligned(bit_buffer)) {
    // zero_bit  f(1)
    uint32_t zero_bit;
    if (!bit_buffer->ReadBits(1, zero_bit)) {
      return false;
    }
    if (zero_bit != 0) {
#ifdef FPRINT_ERRORS
      fprintf(stderr, "invalid byte_alignment(): non-zero bit\n");
#endif  // FPRINT_ERRORS
      return false;
    }
  }
  return scope.Done(0);
}

bool trailing_bits(BitBuffer* bit_buffer, size_t nb_bits) noexcept {
  // Section 6.2.3: "When the syntax element trailing_one_bit is read, it
  // is a requirement that nbBits is greater than zero."
  if (nb_bits == 0) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid trailing_bits(): no room for trailing bits\n");
#endif  // FPRINT_ERRORS
    return false;
  }
  ReadTraceScope scope(bit_buffer, "trailing");
  // trailing_one_bit  f(1)
  uint32_t bit;
  if (!bit_buffer->ReadBits(1, bit)) {
    return false;
  }
  if (bit != 1) {
#ifdef FPRINT_ERRORS
    fprintf(stderr, "invalid trailing_one_bit: 0\n");
#endif  // FPRINT_ERRORS
    return false;
  }
  for (size_t i = 1; i < nb_bits; i++) {
    // trailing_zero_bit  f(1)
    if (!bit_buffer->ReadBits(1, bit)) {
      return false;
    }
    if (bit != 0) {
#ifdef FPRINT_ERRORS
      fprintf(stderr, "invalid trailing_zero_bit: 1\n");
#endif  // FPRINT_ERRORS
      return false;
    }
  }
  return scope.Done(1);
}

#if defined(FDUMP_DEFINE)
int indent_level_incr(int indent_level) {
  return (indent_level == -1) ? -1 : (indent_level + 1);
}

int indent_level_decr(int indent_level) {
  return (indent_level == -1) ? -1 : (indent_level - 1);
}

void fdump_indent_level(FILE* outfp, int indent_level) {
  if (indent_level == -1) {
    // no indent
    fprintf(outfp, " ");
    return;
  }
  fprintf(outfp, "\n");
  fprintf(outfp, "%*s", 2 * indent_level, "");
}

void fdump_unimplemented(FILE* outfp, const char* structure) {
  // note that this goes to outfp, not to stderr: a dump of a bitstream we
  // do not fully support is still a dump, not an error
  fprintf(outfp, "%s { unimplemented }", structure);
}

void fdump_uint32_array(FILE* outfp, int indent_level, const char* name,
                        const uint32_t* values, size_t num_values) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "%s {", name);
  for (size_t i = 0; i < num_values; i++) {
    fprintf(outfp, " %" PRIu32, values[i]);
  }
  fprintf(outfp, " }");
}

void fdump_int32_array(FILE* outfp, int indent_level, const char* name,
                       const int32_t* values, size_t num_values) {
  fdump_indent_level(outfp, indent_level);
  fprintf(outfp, "%s {", name);
  for (size_t i = 0; i < num_values; i++) {
    fprintf(outfp, " %" PRId32, values[i]);
  }
  fprintf(outfp, " }");
}

void fdump_uint32_vector(FILE* outfp, int indent_level, const char* name,
                         const std::vector<uint32_t>& values) {
  fdump_uint32_array(outfp, indent_level, name, values.data(), values.size());
}

void fdump_int32_vector(FILE* outfp, int indent_level, const char* name,
                        const std::vector<int32_t>& values) {
  fdump_int32_array(outfp, indent_level, name, values.data(), values.size());
}
#endif  // FDUMP_DEFINE

namespace {
std::atomic<uint32_t> unimplemented_count{0};
}  // namespace

void report_unimplemented(const char* structure, const char* context) noexcept {
  unimplemented_count.fetch_add(1, std::memory_order_relaxed);
#ifdef FPRINT_ERRORS
  fprintf(stderr, "error: unimplemented %s in %s\n", structure, context);
#else
  (void)structure;
  (void)context;
#endif  // FPRINT_ERRORS
}

uint32_t get_unimplemented_count() noexcept {
  return unimplemented_count.load(std::memory_order_relaxed);
}

void reset_unimplemented_count() noexcept {
  unimplemented_count.store(0, std::memory_order_relaxed);
}

}  // namespace av2obu
