// Tests for the binary reader/writer and the chunk container.

#include "c64core/BinaryIO.hpp"

#include <gtest/gtest.h>

using namespace c64;

TEST(BinaryIO, RoundTripPrimitives) {
  ByteWriter w;
  w.u8(0xAB);
  w.u16(0x1234);
  w.u32(0xDEADBEEF);
  w.i32(-2);
  w.str("Hällo");
  Bytes data = w.take();

  EXPECT_EQ(data[1], 0x34);   // little endian
  EXPECT_EQ(data[2], 0x12);

  ByteReader r(data);
  EXPECT_EQ(r.u8(), 0xAB);
  EXPECT_EQ(r.u16(), 0x1234);
  EXPECT_EQ(r.u32(), 0xDEADBEEFu);
  EXPECT_EQ(r.i32(), -2);
  EXPECT_EQ(r.str(), "Hällo");
  EXPECT_TRUE(r.atEnd());
}

TEST(BinaryIO, ReadingPastEndYieldsDefaults) {
  Bytes data{1, 2};
  ByteReader r(data);
  EXPECT_EQ(r.u32(), 0u);
  EXPECT_EQ(r.str(), "");
  EXPECT_EQ(r.u16(), 0x0201);
  EXPECT_EQ(r.u8(), 0);
}

TEST(BinaryIO, Chunks) {
  ByteWriter w;
  appendChunk(w, 0x1000, Bytes{1, 2, 3});
  appendChunk(w, 0x1001, Bytes{4});
  Bytes data = w.take();
  ByteReader r(data);
  auto a = readChunk(r);
  ASSERT_TRUE(a);
  EXPECT_EQ(a->type, 0x1000);
  EXPECT_EQ(a->data, (Bytes{1, 2, 3}));
  auto b = readChunk(r);
  ASSERT_TRUE(b);
  EXPECT_EQ(b->data, (Bytes{4}));
  EXPECT_FALSE(readChunk(r));
}
