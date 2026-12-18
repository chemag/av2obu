/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdio.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "rtc_common.h"

namespace av2obu {

// General note: this is based on the AV2 Bitstream & Decoding Process
// Specification, Version 1.0.0.
// https://av2.aomedia.org/v1.0.0/index.html

// Section 6.2.2 ("OBU header semantics"), Table 6.1 ("OBU types and their
// layer-specific status").
enum ObuType : uint8_t {
  OBU_RESERVED_0 = 0,
  OBU_SEQUENCE_HEADER = 1,
  OBU_TEMPORAL_DELIMITER = 2,
  OBU_MULTI_FRAME_HEADER = 3,
  OBU_CLOSED_LOOP_KEY = 4,
  OBU_OPEN_LOOP_KEY = 5,
  OBU_LEADING_TILE_GROUP = 6,
  OBU_REGULAR_TILE_GROUP = 7,
  OBU_METADATA_SHORT = 8,
  OBU_METADATA_GROUP = 9,
  OBU_SWITCH = 10,
  OBU_LEADING_SEF = 11,
  OBU_REGULAR_SEF = 12,
  OBU_LEADING_TIP = 13,
  OBU_REGULAR_TIP = 14,
  OBU_BUFFER_REMOVAL_TIMING = 15,
  OBU_LAYER_CONFIGURATION_RECORD = 16,
  OBU_ATLAS_SEGMENT = 17,
  OBU_OPERATING_POINT_SET = 18,
  OBU_BRIDGE_FRAME = 19,
  OBU_MSDO = 20,
  OBU_RAS_FRAME = 21,
  OBU_QUANTIZATION_MATRIX = 22,
  OBU_FILM_GRAIN = 23,
  OBU_CONTENT_INTERPRETATION = 24,
  OBU_PADDING = 25,
  // 26-31: reserved
};

std::string ObuTypeToString(uint32_t obu_type);

// Section 5.2.1 ("General OBU syntax"): the helper functions that group OBU
// types.
// is_tip_frame(): OBU_LEADING_TIP and OBU_REGULAR_TIP.
bool IsTipFrame(uint32_t obu_type) noexcept;
// is_sef(): OBU_LEADING_SEF and OBU_REGULAR_SEF.
bool IsSef(uint32_t obu_type) noexcept;
// is_tile_group(): the OBU types that carry a tile_group_obu().
bool IsTileGroup(uint32_t obu_type) noexcept;
// is_extensible_obu(): the OBU types that end with obu_extension_flag.
bool IsExtensibleObu(uint32_t obu_type) noexcept;
// The OBU types that carry a frame header: frame_header( 1 ) for the
// SEF, TIP, and bridge frame OBUs, or a tile_group_obu() otherwise.
bool IsFrameObu(uint32_t obu_type) noexcept;

// Section 3 ("Symbols"): value of obu_xlayer_id for OBUs that apply to all
// the extended layers.
const uint32_t kGlobalXlayerId = 31;

// Section 6.4.1 ("General sequence header OBU semantics"), Table 6.2
// ("Chroma format indicator values").
enum ChromaFormat : uint8_t {
  CHROMA_FORMAT_420 = 0,
  CHROMA_FORMAT_400 = 1,
  CHROMA_FORMAT_444 = 2,
  CHROMA_FORMAT_422 = 3,
};

std::string ChromaFormatToString(uint32_t chroma_format_idc);

// Section 6.4.1, Table 6.3 ("Bit depth indicator values"): the BitDepth
// for a bit_depth_idc (0 if reserved).
uint32_t BitDepthIdcToBitDepth(uint32_t bit_depth_idc) noexcept;

// Section 6.17.2 ("Frame header info semantics"): FrameType values.
enum FrameType : uint8_t {
  KEY_FRAME = 0,
  INTER_FRAME = 1,
  INTRA_ONLY_FRAME = 2,
  SWITCH_FRAME = 3,
};

std::string FrameTypeToString(uint32_t frame_type);

// Section 6.16.3 ("Metadata group OBU semantics"), Table 6.17
// ("metadata_type values and layer-specific status").
enum MetadataType : uint8_t {
  METADATA_TYPE_RESERVED_0 = 0,
  METADATA_TYPE_HDR_CLL = 1,
  METADATA_TYPE_HDR_MDCV = 2,
  METADATA_TYPE_ITUT_T35 = 3,
  METADATA_TYPE_TIMECODE = 4,
  METADATA_TYPE_DECODED_FRAME_HASH = 5,
  METADATA_TYPE_BANDING_HINTS = 6,
  METADATA_TYPE_ICC_PROFILE = 7,
  METADATA_TYPE_SCAN_TYPE = 8,
  METADATA_TYPE_TEMPORAL_POINT_INFO = 9,
  METADATA_TYPE_USER_DATA_UNREGISTERED = 10,
  // 11 and greater: reserved
};

std::string MetadataTypeToString(uint32_t metadata_type);

// Section 3 ("Symbols"), the constants that the header syntax uses.
const uint32_t kMaxSeqNum = 16;
const uint32_t kMaxMfhNum = 16;
const uint32_t kMaxNumMlayers = 8;
const uint32_t kMaxNumTlayers = 4;
const uint32_t kNumRefFrames = 16;
const uint32_t kRefsPerFrame = 7;
const uint32_t kMaxSegments = 16;
const uint32_t kSegLvlMax = 3;
const uint32_t kSegLvlAltQ = 0;
const uint32_t kSegLvlSkip = 1;
const uint32_t kSegLvlGlobalMv = 2;
const uint32_t kMaxqBits8 = 255;  // MAXQ_8_BITS
const uint32_t kMaxqOffset = 24;  // MAXQ_OFFSET
// MAXQ_10_BITS, and MAXQ_BITS (the maximum quantizer for any bit depth)
const uint32_t kMaxqBits10 = kMaxqBits8 + 2 * kMaxqOffset;
const uint32_t kMaxqBits = kMaxqBits8 + 4 * kMaxqOffset;
const uint32_t kNumCustomQms = 15;
const uint32_t kMaxFilmGrain = 8;
const uint32_t kMotionModes = 5;
const uint32_t kInterIntra = 1;  // INTERINTRA
const uint32_t kDeltaWarp = 3;   // DELTAWARP
const uint32_t kMaxRefMvStackSize = 6;
const uint32_t kMaxRefBvStackSize = 4;
const uint32_t kSelectScreenContentTools = 2;
const uint32_t kSelectIntegerMv = 2;
const uint32_t kPrimaryRefNone = 7;
const uint32_t kPrimaryRefChoose = 8;
const int32_t kRestrictedOh = -1;  // RESTRICTED_OH
const uint32_t kDisplayOrderHintBits = 30;
const uint32_t kDistWeightBits = 6;
const uint32_t kDecayDistCap = 6;
const uint32_t kMaxTileWidth = 4096;
const uint32_t kMaxTileArea = 4096 * 2304;
const uint32_t kMaxTileRows = 64;
const uint32_t kMaxTileCols = 64;
const uint32_t kMaxAtlasCols = 64;          // MAX_ATLAS_COLS
const uint32_t kMaxAtlasRows = 64;          // MAX_ATLAS_ROWS
const uint32_t kMaxNumAtlasSegments = 256;  // MAX_NUM_ATLAS_SEGMENTS
const uint32_t kMiSize = 4;
const uint32_t kMiSizeLog2 = 2;
const uint32_t kGdfMinSize = 128;
const uint32_t kRestorationTileSizeMax = 512;
const uint32_t kCcsoInputInterval = 3;
const uint32_t kCcsoBandNum = 64;
const uint32_t kWarpedModelPrecBits = 16;
const uint32_t kGmAbsAlphaBits = 9;
const uint32_t kGmAlphaPrecBits = 10;
const uint32_t kGmAbsTransBits = 14;
const uint32_t kGmTransPrecBits = 3;
const int32_t kGmAlphaMax = static_cast<int32_t>((1U << kGmAbsAlphaBits) - 1U);
const int32_t kGmTransMax = static_cast<int32_t>((1U << kGmAbsTransBits) - 1U);
const uint32_t kNumGmParams = 6;
const uint32_t kMaxNumPlanes = 3;
const uint32_t kWienerNsClasses = 16;
const uint32_t kWienerNsLumaCoeffs = 16;
const uint32_t kWienerNsChromaCoeffs = 18;
const uint32_t kWienerNsShortCoeffs = 6;
const uint32_t kWienerNsPrecBits = 7;
const uint32_t kPcWienerPrecBits = 7;
const uint32_t kNumPcWienerFilters = 64;
const uint32_t kPcWienerCoeffs = 13;
const uint32_t kDeltaDcquantBits = 5;
const int32_t kDeltaDcquantMax =
    static_cast<int32_t>(1U << (kDeltaDcquantBits - 2U));
const int32_t kDeltaDcquantMin =
    (kDeltaDcquantMax - static_cast<int32_t>(1U << kDeltaDcquantBits) + 1);

// Section 6.17.5 ("Filtering structures"): loop restoration types
// (FrameRestorationType), as indexed by lr_tools_disable[][].
enum RestorationType : uint8_t {
  RESTORE_NONE = 0,
  RESTORE_PC_WIENER = 1,
  RESTORE_WIENER_NONSEP = 2,
  RESTORE_SWITCHABLE_TYPES = 3,
  RESTORE_SWITCHABLE = 3,
};

// Section 6.4.6 ("Sequence inter config semantics"): enable_opfl_refine
// values.
enum RefineType : uint8_t {
  REFINE_NONE = 0,
  REFINE_SWITCHABLE = 1,
  REFINE_ALL = 2,
  REFINE_AUTO = 3,
};

// Section 6.4.10 ("Sequence filter config semantics"): CdefOnSkipTxfm.
enum CdefOnSkipTxfm : uint8_t {
  CDEF_ON_SKIP_TXFM_DISABLED = 0,
  CDEF_ON_SKIP_TXFM_ALWAYS_ON = 1,
  CDEF_ON_SKIP_TXFM_ADAPTIVE = 2,
};

// Section 6.17.2 ("Frame header info semantics"): TipFrameMode.
enum TipFrameMode : uint8_t {
  TIP_FRAME_DISABLED = 0,
  TIP_FRAME_AS_REF = 1,
  TIP_FRAME_AS_OUTPUT = 2,
};

// Section 6.17.5 ("Filtering structures"): interpolation_filter.
enum InterpolationFilter : uint8_t {
  EIGHTTAP = 0,
  EIGHTTAP_SMOOTH = 1,
  EIGHTTAP_SHARP = 2,
  BILINEAR = 3,
  SWITCHABLE = 4,
};

// Section 6.17.8 ("Transform and coding mode structures"): TxMode.
enum TxMode : uint8_t {
  ONLY_4X4 = 0,
  TX_MODE_LARGEST = 1,
  TX_MODE_SELECT = 2,
};

// Section 3 ("Symbols"): warp model types (GmType).
enum WarpModelType : uint8_t {
  IDENTITY = 0,
  ROTZOOM = 1,
  AFFINE = 2,
};

// Superblock sizes (SbSize), as the BLOCK_* values the syntax uses.
enum SuperblockSize : uint8_t {
  BLOCK_64X64 = 12,
  BLOCK_128X128 = 15,
  BLOCK_256X256 = 18,
};
// Num_4x4_Blocks_Wide[ SbSize ], Mi_Width_Log2[ SbSize ], and
// Block_Width[ SbSize ] for the superblock sizes.
uint32_t SbSizeNum4x4(uint32_t sb_size) noexcept;
uint32_t SbSizeMiLog2(uint32_t sb_size) noexcept;
uint32_t SbSizeWidth(uint32_t sb_size) noexcept;

// Section 4.11 ("Descriptors").
// f(n): unsigned n-bit number, MSB first. Accepts n = 0 (reads nothing,
// returns 0), which the syntax uses (e.g. f(OrderHintBits) with
// OrderHintBits = 0). n is at most 32.
bool ReadF(BitBuffer* bit_buffer, size_t n, uint32_t& value) noexcept;
// leb128(): unsigned integer, little-endian base 128 (up to 8 bytes).
// leb128_bytes (optional) is set to Leb128Bytes.
bool ReadLeb128(BitBuffer* bit_buffer, uint64_t& value,
                uint32_t* leb128_bytes = nullptr) noexcept;
// uvlc(): variable length unsigned number.
bool ReadUvlc(BitBuffer* bit_buffer, uint32_t& value) noexcept;
// svlc(): variable length signed number.
bool ReadSvlc(BitBuffer* bit_buffer, int32_t& value) noexcept;
// le(n): unsigned little-endian n-byte number (n at most 8).
bool ReadLe(BitBuffer* bit_buffer, size_t n, uint64_t& value) noexcept;
// su(n): signed integer converted from n bits.
bool ReadSu(BitBuffer* bit_buffer, size_t n, int32_t& value) noexcept;
// ns(n): unsigned encoded integer with maximum value n - 1.
bool ReadNs(BitBuffer* bit_buffer, uint32_t n, uint32_t& value) noexcept;
// tu(mx): truncated unary integer in the range 0..mx.
bool ReadTu(BitBuffer* bit_buffer, uint32_t mx, uint32_t& value) noexcept;
// rg(n): Rice-Golomb integer with parameter n.
bool ReadRg(BitBuffer* bit_buffer, size_t n, uint32_t& value) noexcept;

// Section 5.18.9.3 ("Decode signed subexp with ref syntax") and the
// unsigned (5.18.9.4) and plain (5.18.9.5) versions.
bool DecodeSubexp(BitBuffer* bit_buffer, int32_t num_syms, uint32_t k,
                  int32_t& value) noexcept;
bool DecodeUnsignedSubexpWithRef(BitBuffer* bit_buffer, int32_t mx, int32_t r,
                                 uint32_t k, int32_t& value) noexcept;
bool DecodeSignedSubexpWithRef(BitBuffer* bit_buffer, int32_t low, int32_t high,
                               int32_t r, uint32_t k, int32_t& value) noexcept;
// Section 5.18.9.6 ("Inverse recenter function").
int32_t InverseRecenter(int32_t r, int32_t v) noexcept;

// Section 4.8 ("Mathematical functions").
// FloorLog2(x), for x >= 1 (returns 0 for x = 0, like GetMsb()).
uint32_t FloorLog2(uint64_t x) noexcept;
// CeilLog2(x): the number of bits needed to code a value in 0..x-1.
uint32_t CeilLog2(uint32_t x) noexcept;
int32_t Clip3(int32_t x, int32_t y, int32_t z) noexcept;
int32_t Round2Signed(int64_t x, uint32_t n) noexcept;
// Section 5.18.7.7 ("Tile size calculation function").
uint32_t TileLog2(uint32_t blk_size, uint32_t target) noexcept;

// Section 5.2.3 ("Trailing bits syntax") helpers.
bool byte_aligned(BitBuffer* bit_buffer) noexcept;
// the number of bits read from the bit buffer
size_t get_position(BitBuffer* bit_buffer) noexcept;
// the number of bytes touched in the bit buffer
size_t get_current_offset(BitBuffer* bit_buffer) noexcept;
// Section 5.2.4 ("Byte alignment syntax"): read zero_bit until the next
// byte boundary. Returns false if a bit is not zero (Section 6.2.4:
// "zero_bit shall be equal to 0").
bool byte_alignment(BitBuffer* bit_buffer) noexcept;
// Section 5.2.3 ("Trailing bits syntax"): trailing_bits( nbBits ), a one
// bit followed by nbBits - 1 zero bits. Returns false if nbBits is 0, or
// the bits do not match the pattern (Section 6.2.3).
bool trailing_bits(BitBuffer* bit_buffer, size_t nb_bits) noexcept;

// Read trace: when a callback is set, every descriptor read (one f(n),
// uvlc(), leb128(), ns(n), subexp, etc., even if it reads its bits in
// several steps) that succeeds is reported, with the buffer it was read
// from, its first bit and number of bits in that buffer, its value, and its
// descriptor ("f", "uvlc", "svlc", "le", "leb128", "su", "ns", "tu", "rg",
// "subexp", "align", or "trailing"). This is how the av2obu reads are
// cross-checked against a decoder trace. The callback is process-wide.
typedef void (*ReadTraceCallback)(void* ctx, const uint8_t* buffer,
                                  size_t start_bit, size_t num_bits,
                                  int64_t value, const char* kind);
void SetReadTraceCallback(ReadTraceCallback callback, void* ctx) noexcept;

#if defined(FDUMP_DEFINE)
// fdump() indentation help
int indent_level_incr(int indent_level);
int indent_level_decr(int indent_level);
void fdump_indent_level(FILE* outfp, int indent_level);
// fdump() marker for a syntax structure that we do not parse
void fdump_unimplemented(FILE* outfp, const char* structure);
// fdump() a list of values as "name { v0 v1 ... }"
void fdump_uint32_array(FILE* outfp, int indent_level, const char* name,
                        const uint32_t* values, size_t num_values);
void fdump_int32_array(FILE* outfp, int indent_level, const char* name,
                       const int32_t* values, size_t num_values);
void fdump_uint32_vector(FILE* outfp, int indent_level, const char* name,
                         const std::vector<uint32_t>& values);
void fdump_int32_vector(FILE* outfp, int indent_level, const char* name,
                        const std::vector<int32_t>& values);
#endif  // FDUMP_DEFINE

// Report a syntax structure that we do not parse yet, e.g.
//   report_unimplemented("tile_list_obu()", "obu()")
// The count is process-wide: reset it before a parse if you mean to check
// it after one.
void report_unimplemented(const char* structure, const char* context) noexcept;
uint32_t get_unimplemented_count() noexcept;
void reset_unimplemented_count() noexcept;

// Generic Parsing Options
struct ParsingOptions {
  bool add_offset;
  bool add_length;
  bool add_parsed_length;
  ParsingOptions()
      : add_offset(true), add_length(true), add_parsed_length(true) {}
};

}  // namespace av2obu
