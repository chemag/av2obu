/*
 *  SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "av2_common.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "rtc_common.h"

namespace av2obu {

class Av2CommonTest : public ::testing::Test {
 public:
  Av2CommonTest() {}
  ~Av2CommonTest() override {}
};

TEST_F(Av2CommonTest, TestReadLeb128) {
  // single byte
  {
    const uint8_t buffer[] = {0x00};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint64_t value = 0;
    EXPECT_TRUE(ReadLeb128(&bit_buffer, value));
    EXPECT_EQ(0, value);
  }
  // 150 = 0x96 0x01 (example from the leb128 literature)
  {
    const uint8_t buffer[] = {0x96, 0x01};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint64_t value = 0;
    EXPECT_TRUE(ReadLeb128(&bit_buffer, value));
    EXPECT_EQ(150, value);
    EXPECT_EQ(0, bit_buffer.RemainingBitCount());
  }
  // 985 = 0xd9 0x07 (an obu_size from a real stream)
  {
    const uint8_t buffer[] = {0xd9, 0x07, 0xff};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint64_t value = 0;
    EXPECT_TRUE(ReadLeb128(&bit_buffer, value));
    EXPECT_EQ(985, value);
    EXPECT_EQ(8, bit_buffer.RemainingBitCount());
  }
  // 2^32 - 1: the largest valid value
  {
    const uint8_t buffer[] = {0xff, 0xff, 0xff, 0xff, 0x0f};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint64_t value = 0;
    EXPECT_TRUE(ReadLeb128(&bit_buffer, value));
    EXPECT_EQ(0xffffffff, value);
  }
  // 2^32: too large
  {
    const uint8_t buffer[] = {0x80, 0x80, 0x80, 0x80, 0x10};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint64_t value = 0;
    EXPECT_FALSE(ReadLeb128(&bit_buffer, value));
  }
  // 8 bytes, all with the continuation bit set
  {
    const uint8_t buffer[] = {0x80, 0x80, 0x80, 0x80, 0x80,
                              0x80, 0x80, 0x80, 0x00};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint64_t value = 0;
    EXPECT_FALSE(ReadLeb128(&bit_buffer, value));
  }
  // truncated
  {
    const uint8_t buffer[] = {0x80};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint64_t value = 0;
    EXPECT_FALSE(ReadLeb128(&bit_buffer, value));
  }
}

TEST_F(Av2CommonTest, TestReadUvlc) {
  // bits: 1 | 010 | 011 | 00100 | 0001000 -> 0, 1, 2, 3, 7
  const uint8_t buffer[] = {0xa6, 0x41, 0x00};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  uint32_t value = 0;
  EXPECT_TRUE(ReadUvlc(&bit_buffer, value));
  EXPECT_EQ(0, value);
  EXPECT_TRUE(ReadUvlc(&bit_buffer, value));
  EXPECT_EQ(1, value);
  EXPECT_TRUE(ReadUvlc(&bit_buffer, value));
  EXPECT_EQ(2, value);
  EXPECT_TRUE(ReadUvlc(&bit_buffer, value));
  EXPECT_EQ(3, value);
  EXPECT_TRUE(ReadUvlc(&bit_buffer, value));
  EXPECT_EQ(7, value);
  // only zeros left
  EXPECT_FALSE(ReadUvlc(&bit_buffer, value));
}

TEST_F(Av2CommonTest, TestReadF) {
  const uint8_t buffer[] = {0xa5};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  uint32_t value = 1;
  // f(0) reads nothing
  EXPECT_TRUE(ReadF(&bit_buffer, 0, value));
  EXPECT_EQ(0, value);
  EXPECT_EQ(8, bit_buffer.RemainingBitCount());
  EXPECT_TRUE(ReadF(&bit_buffer, 3, value));
  EXPECT_EQ(5, value);
  EXPECT_TRUE(ReadF(&bit_buffer, 5, value));
  EXPECT_EQ(5, value);
  EXPECT_FALSE(ReadF(&bit_buffer, 1, value));
}

TEST_F(Av2CommonTest, TestReadSu) {
  // su(7): 0000011 (3) | 1111101 (-3) | 1000000 (-64) | 0111111 (63)
  const uint8_t buffer[] = {0x07, 0xf6, 0x03, 0xf0};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  int32_t value = 0;
  EXPECT_TRUE(ReadSu(&bit_buffer, 7, value));
  EXPECT_EQ(3, value);
  EXPECT_TRUE(ReadSu(&bit_buffer, 7, value));
  EXPECT_EQ(-3, value);
  EXPECT_TRUE(ReadSu(&bit_buffer, 7, value));
  EXPECT_EQ(-64, value);
  EXPECT_TRUE(ReadSu(&bit_buffer, 7, value));
  EXPECT_EQ(63, value);
  EXPECT_FALSE(ReadSu(&bit_buffer, 7, value));
}

TEST_F(Av2CommonTest, TestReadNs) {
  // ns(1): no bits, always 0
  {
    const uint8_t buffer[] = {0xff};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint32_t value = 1;
    EXPECT_TRUE(ReadNs(&bit_buffer, 1, value));
    EXPECT_EQ(0, value);
    EXPECT_EQ(8, bit_buffer.RemainingBitCount());
  }
  // ns(5): w = 3, m = 3: 00 (0) | 10 (2) | 110 (3) | 111 (4)
  {
    const uint8_t buffer[] = {0x2d, 0xc0};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint32_t value = 0;
    EXPECT_TRUE(ReadNs(&bit_buffer, 5, value));
    EXPECT_EQ(0, value);
    EXPECT_TRUE(ReadNs(&bit_buffer, 5, value));
    EXPECT_EQ(2, value);
    EXPECT_TRUE(ReadNs(&bit_buffer, 5, value));
    EXPECT_EQ(3, value);
    EXPECT_TRUE(ReadNs(&bit_buffer, 5, value));
    EXPECT_EQ(4, value);
  }
  // ns(4): a power of 2 is a plain f(2)
  {
    const uint8_t buffer[] = {0xe4};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint32_t value = 0;
    EXPECT_TRUE(ReadNs(&bit_buffer, 4, value));
    EXPECT_EQ(3, value);
    EXPECT_TRUE(ReadNs(&bit_buffer, 4, value));
    EXPECT_EQ(2, value);
  }
  // ns(0) is invalid
  {
    const uint8_t buffer[] = {0x00};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint32_t value = 0;
    EXPECT_FALSE(ReadNs(&bit_buffer, 0, value));
  }
}

TEST_F(Av2CommonTest, TestReadLe) {
  const uint8_t buffer[] = {0x34, 0x12, 0x01, 0x02, 0x03};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  uint64_t value = 0;
  EXPECT_TRUE(ReadLe(&bit_buffer, 2, value));
  EXPECT_EQ(0x1234, value);
  EXPECT_TRUE(ReadLe(&bit_buffer, 3, value));
  EXPECT_EQ(0x030201, value);
  EXPECT_FALSE(ReadLe(&bit_buffer, 1, value));
}

TEST_F(Av2CommonTest, TestLog2) {
  EXPECT_EQ(0, FloorLog2(1));
  EXPECT_EQ(1, FloorLog2(3));
  EXPECT_EQ(2, FloorLog2(4));
  EXPECT_EQ(31, FloorLog2(0xffffffff));
  // tile_log2(blkSize, target): smallest k such that blkSize << k >= target
  EXPECT_EQ(0, TileLog2(1, 1));
  EXPECT_EQ(2, TileLog2(1, 3));
  EXPECT_EQ(2, TileLog2(1, 4));
  EXPECT_EQ(0, TileLog2(64, 3));
  EXPECT_EQ(1, TileLog2(16, 17));
  EXPECT_EQ(0, TileLog2(1, 0));
}

TEST_F(Av2CommonTest, TestByteAlignment) {
  // 3 bits read, then 5 zero bits
  {
    const uint8_t buffer[] = {0xa0, 0xff};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint32_t value;
    EXPECT_TRUE(bit_buffer.ReadBits(3, value));
    EXPECT_TRUE(byte_alignment(&bit_buffer));
    EXPECT_EQ(8, bit_buffer.RemainingBitCount());
    // already aligned: reads nothing
    EXPECT_TRUE(byte_alignment(&bit_buffer));
    EXPECT_EQ(8, bit_buffer.RemainingBitCount());
  }
  // a non-zero bit
  {
    const uint8_t buffer[] = {0xa1};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    uint32_t value;
    EXPECT_TRUE(bit_buffer.ReadBits(3, value));
    EXPECT_FALSE(byte_alignment(&bit_buffer));
  }
}

TEST_F(Av2CommonTest, TestToString) {
  EXPECT_EQ("OBU_SEQUENCE_HEADER", ObuTypeToString(OBU_SEQUENCE_HEADER));
  EXPECT_EQ("OBU_REGULAR_TILE_GROUP", ObuTypeToString(OBU_REGULAR_TILE_GROUP));
  EXPECT_EQ("OBU_PADDING", ObuTypeToString(OBU_PADDING));
  EXPECT_EQ("OBU_RESERVED", ObuTypeToString(0));
  EXPECT_EQ("OBU_RESERVED", ObuTypeToString(26));
  EXPECT_EQ("KEY_FRAME", FrameTypeToString(KEY_FRAME));
  EXPECT_EQ("SWITCH_FRAME", FrameTypeToString(SWITCH_FRAME));
  EXPECT_EQ("METADATA_TYPE_ITUT_T35",
            MetadataTypeToString(METADATA_TYPE_ITUT_T35));
  EXPECT_EQ("METADATA_TYPE_RESERVED", MetadataTypeToString(11));
  EXPECT_EQ("4:2:0", ChromaFormatToString(CHROMA_FORMAT_420));
  EXPECT_EQ("4:0:0", ChromaFormatToString(CHROMA_FORMAT_400));
  EXPECT_EQ(10, BitDepthIdcToBitDepth(0));
  EXPECT_EQ(8, BitDepthIdcToBitDepth(1));
  EXPECT_EQ(0, BitDepthIdcToBitDepth(2));
}

TEST_F(Av2CommonTest, TestObuTypeGroups) {
  EXPECT_TRUE(IsTipFrame(OBU_LEADING_TIP));
  EXPECT_TRUE(IsTipFrame(OBU_REGULAR_TIP));
  EXPECT_FALSE(IsTipFrame(OBU_REGULAR_SEF));
  EXPECT_TRUE(IsSef(OBU_LEADING_SEF));
  EXPECT_TRUE(IsSef(OBU_REGULAR_SEF));
  EXPECT_TRUE(IsTileGroup(OBU_CLOSED_LOOP_KEY));
  EXPECT_TRUE(IsTileGroup(OBU_OPEN_LOOP_KEY));
  EXPECT_TRUE(IsTileGroup(OBU_LEADING_TILE_GROUP));
  EXPECT_TRUE(IsTileGroup(OBU_REGULAR_TILE_GROUP));
  EXPECT_TRUE(IsTileGroup(OBU_SWITCH));
  EXPECT_TRUE(IsTileGroup(OBU_RAS_FRAME));
  EXPECT_FALSE(IsTileGroup(OBU_BRIDGE_FRAME));
  EXPECT_TRUE(IsFrameObu(OBU_BRIDGE_FRAME));
  EXPECT_FALSE(IsFrameObu(OBU_MULTI_FRAME_HEADER));
  EXPECT_TRUE(IsExtensibleObu(OBU_SEQUENCE_HEADER));
  EXPECT_TRUE(IsExtensibleObu(OBU_ATLAS_SEGMENT));
  EXPECT_FALSE(IsExtensibleObu(OBU_METADATA_SHORT));
}

TEST_F(Av2CommonTest, TestReadSvlc) {
  // uvlc() values 0, 1, 2, 3, 7 map to 0, 1, -1, 2, 4
  const uint8_t buffer[] = {0xa6, 0x41, 0x00};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  int32_t value = 0;
  EXPECT_TRUE(ReadSvlc(&bit_buffer, value));
  EXPECT_EQ(0, value);
  EXPECT_TRUE(ReadSvlc(&bit_buffer, value));
  EXPECT_EQ(1, value);
  EXPECT_TRUE(ReadSvlc(&bit_buffer, value));
  EXPECT_EQ(-1, value);
  EXPECT_TRUE(ReadSvlc(&bit_buffer, value));
  EXPECT_EQ(2, value);
  EXPECT_TRUE(ReadSvlc(&bit_buffer, value));
  EXPECT_EQ(4, value);
}

TEST_F(Av2CommonTest, TestReadTu) {
  // tu(3): 0 (0) | 10 (1) | 110 (2) | 111 (3)
  const uint8_t buffer[] = {0x5b, 0x80};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  uint32_t value = 0;
  EXPECT_TRUE(ReadTu(&bit_buffer, 3, value));
  EXPECT_EQ(0, value);
  EXPECT_TRUE(ReadTu(&bit_buffer, 3, value));
  EXPECT_EQ(1, value);
  EXPECT_TRUE(ReadTu(&bit_buffer, 3, value));
  EXPECT_EQ(2, value);
  EXPECT_TRUE(ReadTu(&bit_buffer, 3, value));
  EXPECT_EQ(3, value);
  EXPECT_EQ(7, bit_buffer.RemainingBitCount());
}

TEST_F(Av2CommonTest, TestReadRg) {
  // rg(2): 0 11 (3) | 10 01 (5) | 110 00 (8)
  const uint8_t buffer[] = {0x73, 0x80};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  uint32_t value = 0;
  EXPECT_TRUE(ReadRg(&bit_buffer, 2, value));
  EXPECT_EQ(3, value);
  EXPECT_TRUE(ReadRg(&bit_buffer, 2, value));
  EXPECT_EQ(5, value);
  EXPECT_TRUE(ReadRg(&bit_buffer, 2, value));
  EXPECT_EQ(8, value);
  // 32 one bits: invalid
  const uint8_t buffer2[] = {0xff, 0xff, 0xff, 0xff, 0x00};
  BitBuffer bit_buffer2(buffer2, arraysize(buffer2));
  EXPECT_FALSE(ReadRg(&bit_buffer2, 2, value));
}

TEST_F(Av2CommonTest, TestDecodeSubexp) {
  // decode_subexp( 100, 3 ): 0 101 (5) | 1 1 0 0011 (19) |
  // 1 1 1 111100 1 (93)
  const uint8_t buffer[] = {0x5c, 0x7f, 0xc8};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  int32_t value = 0;
  EXPECT_TRUE(DecodeSubexp(&bit_buffer, 100, 3, value));
  EXPECT_EQ(5, value);
  EXPECT_TRUE(DecodeSubexp(&bit_buffer, 100, 3, value));
  EXPECT_EQ(19, value);
  EXPECT_TRUE(DecodeSubexp(&bit_buffer, 100, 3, value));
  EXPECT_EQ(93, value);
  // decode_subexp( 16, 3 ): a single ns(16), i.e. f(4)
  const uint8_t buffer2[] = {0xa0};
  BitBuffer bit_buffer2(buffer2, arraysize(buffer2));
  EXPECT_TRUE(DecodeSubexp(&bit_buffer2, 16, 3, value));
  EXPECT_EQ(10, value);
  EXPECT_EQ(4, bit_buffer2.RemainingBitCount());
  // inverse_recenter()
  EXPECT_EQ(12, InverseRecenter(5, 12));
  EXPECT_EQ(3, InverseRecenter(5, 3));
  EXPECT_EQ(7, InverseRecenter(5, 4));
  // decode_signed_subexp_with_ref( -8, 8, 0, 1 ): decode_subexp( 16, 1 )
  // reads 1 (more, mk = 2), 1 (more, mk = 4), then ns( 12 ) "001" (1), so
  // v = 5, and inverse_recenter( 8, 5 ) = 5: x = 5 - 8 = -3
  const uint8_t buffer3[] = {0xc8};
  BitBuffer bit_buffer3(buffer3, arraysize(buffer3));
  EXPECT_TRUE(DecodeSignedSubexpWithRef(&bit_buffer3, -8, 8, 0, 1, value));
  EXPECT_EQ(-3, value);
}

TEST_F(Av2CommonTest, TestTrailingBits) {
  {
    const uint8_t buffer[] = {0x80};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    EXPECT_TRUE(trailing_bits(&bit_buffer, 8));
    EXPECT_EQ(0, bit_buffer.RemainingBitCount());
  }
  {
    // trailing_zero_bit set
    const uint8_t buffer[] = {0x81};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    EXPECT_FALSE(trailing_bits(&bit_buffer, 8));
  }
  {
    // trailing_one_bit not set
    const uint8_t buffer[] = {0x40};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    EXPECT_FALSE(trailing_bits(&bit_buffer, 8));
  }
  {
    // no room for the trailing bits
    const uint8_t buffer[] = {0x80};
    BitBuffer bit_buffer(buffer, arraysize(buffer));
    EXPECT_FALSE(trailing_bits(&bit_buffer, 0));
  }
}

TEST_F(Av2CommonTest, TestMath) {
  EXPECT_EQ(0, CeilLog2(0));
  EXPECT_EQ(0, CeilLog2(1));
  EXPECT_EQ(1, CeilLog2(2));
  EXPECT_EQ(2, CeilLog2(3));
  EXPECT_EQ(2, CeilLog2(4));
  EXPECT_EQ(3, CeilLog2(5));
  EXPECT_EQ(4, CeilLog2(16));
  EXPECT_EQ(-5, Clip3(-5, 5, -7));
  EXPECT_EQ(5, Clip3(-5, 5, 7));
  EXPECT_EQ(3, Clip3(-5, 5, 3));
  EXPECT_EQ(2, Round2Signed(3, 1));
  EXPECT_EQ(-2, Round2Signed(-3, 1));
  EXPECT_EQ(-3, Round2Signed(-3, 0));
  EXPECT_EQ(16, SbSizeNum4x4(BLOCK_64X64));
  EXPECT_EQ(5, SbSizeMiLog2(BLOCK_128X128));
  EXPECT_EQ(256, SbSizeWidth(BLOCK_256X256));
}

namespace {
struct TraceEvent {
  size_t start_bit;
  size_t num_bits;
  int64_t value;
  std::string kind;
};
void RecordTrace(void* ctx, const uint8_t* /* buffer */, size_t start_bit,
                 size_t num_bits, int64_t value, const char* kind) {
  static_cast<std::vector<TraceEvent>*>(ctx)->push_back(
      {start_bit, num_bits, value, kind});
}
}  // namespace

TEST_F(Av2CommonTest, TestReadTrace) {
  // f(3) = 5 | uvlc() = 2 (011) | ns(5) = 3 (110) | byte_alignment() |
  // su(8) = -1
  const uint8_t buffer[] = {0xaf, 0x00, 0xff};
  BitBuffer bit_buffer(buffer, arraysize(buffer));
  std::vector<TraceEvent> events;
  SetReadTraceCallback(RecordTrace, &events);
  uint32_t value;
  int32_t svalue;
  EXPECT_TRUE(ReadF(&bit_buffer, 3, value));
  EXPECT_TRUE(ReadUvlc(&bit_buffer, value));
  EXPECT_TRUE(ReadNs(&bit_buffer, 5, value));
  EXPECT_TRUE(byte_alignment(&bit_buffer));
  EXPECT_TRUE(ReadSu(&bit_buffer, 8, svalue));
  // a failed read is not reported
  EXPECT_FALSE(ReadF(&bit_buffer, 1, value));
  SetReadTraceCallback(nullptr, nullptr);
  ASSERT_EQ(5, events.size());
  EXPECT_EQ(0, events[0].start_bit);
  EXPECT_EQ(3, events[0].num_bits);
  EXPECT_EQ(5, events[0].value);
  EXPECT_EQ("f", events[0].kind);
  EXPECT_EQ(3, events[1].start_bit);
  EXPECT_EQ(3, events[1].num_bits);
  EXPECT_EQ(2, events[1].value);
  EXPECT_EQ("uvlc", events[1].kind);
  EXPECT_EQ(6, events[2].start_bit);
  EXPECT_EQ(3, events[2].num_bits);
  EXPECT_EQ(3, events[2].value);
  EXPECT_EQ("ns", events[2].kind);
  EXPECT_EQ(9, events[3].start_bit);
  EXPECT_EQ(7, events[3].num_bits);
  EXPECT_EQ("align", events[3].kind);
  EXPECT_EQ(16, events[4].start_bit);
  EXPECT_EQ(8, events[4].num_bits);
  EXPECT_EQ(-1, events[4].value);
  EXPECT_EQ("su", events[4].kind);
}

class Av2CommonBitBufferTest : public ::testing::Test {
 public:
  Av2CommonBitBufferTest() {}
  ~Av2CommonBitBufferTest() override {}
};

TEST_F(Av2CommonBitBufferTest, TestReadExponentialGolombRewindsOnFailure) {
  // 40 leading zero bits, so zero_bit_count reaches 40 and the value would
  // be 41 bits wide, past the 32 bit cap, and the read fails. Counting
  // those zeros consumed them, so the failure path has to rewind: a caller
  // that tries a different syntax element after a failed read must see
  // the bit buffer where it left it.
  //
  // Note this only discriminates in a build with NDEBUG defined. The
  // rewind used to sit inside RTC_CHECK(), which is assert(), so it did
  // run in a debug build and did not in a release one.
  const uint8_t buffer[] = {0x00, 0x00, 0x00, 0x00, 0x00};
  BitBuffer bit_buffer(buffer, sizeof(buffer));

  size_t byte_offset = 0;
  size_t bit_offset = 0;
  bit_buffer.GetCurrentOffset(&byte_offset, &bit_offset);
  EXPECT_EQ(0, byte_offset);
  EXPECT_EQ(0, bit_offset);

  uint32_t val = 0;
  EXPECT_FALSE(bit_buffer.ReadExponentialGolomb(val));

  bit_buffer.GetCurrentOffset(&byte_offset, &bit_offset);
  EXPECT_EQ(0, byte_offset);
  EXPECT_EQ(0, bit_offset);
}

}  // namespace av2obu
