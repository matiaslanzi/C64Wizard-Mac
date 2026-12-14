// Tests for VICE's binary monitor protocol.

#include "c64core/ViceMonitor.hpp"

#include <gtest/gtest.h>

using namespace c64;
using namespace c64::vice;

TEST(ViceMonitor, EncodesManualCheckpointExample) {
  // VICE manual 13.3: temporary exec checkpoint $fce2-$fce3, request id 0x1234dead
  const Bytes expected{0x02, 0x02, 0x08, 0x00, 0x00, 0x00, 0xad, 0xde, 0x34, 0x12,
                       0x12, 0xe2, 0xfc, 0xe3, 0xfc, 0x01, 0x01, 0x04, 0x01};
  Bytes body = checkpointSetBody(0xfce2, 0xfce3, true, true, kOpExec, true);
  ASSERT_EQ(body.size(), 9u);   // we always send the optional memspace byte
  EXPECT_EQ(body.back(), 0x00);
  body.pop_back();
  EXPECT_EQ(encodeRequest(0x1234dead, Command::CheckpointSet, body), expected);
}

TEST(ViceMonitor, EncodesHeaderOnlyCommands) {
  EXPECT_EQ(encodeRequest(7, Command::Exit), (Bytes{0x02, 0x02, 0, 0, 0, 0, 7, 0, 0, 0, 0xaa}));
  EXPECT_EQ(encodeRequest(1, Command::Ping), (Bytes{0x02, 0x02, 0, 0, 0, 0, 1, 0, 0, 0, 0x81}));
  EXPECT_EQ(encodeRequest(2, Command::Quit).back(), 0xbb);
  EXPECT_EQ(encodeRequest(3, Command::ExecuteUntilReturn).back(), 0x73);
}

TEST(ViceMonitor, EncodesBodies) {
  EXPECT_EQ(memoryGetBody(0xd020, 0xd021, 1), (Bytes{0, 0x20, 0xd0, 0x21, 0xd0, 0, 1, 0}));
  EXPECT_EQ(memorySetBody(0x0400, {1, 2, 3}), (Bytes{0, 0x00, 0x04, 0x02, 0x04, 0, 0, 0, 1, 2, 3}));
  EXPECT_EQ(advanceInstructionsBody(true, 1), (Bytes{1, 1, 0}));
  EXPECT_EQ(advanceInstructionsBody(false, 2), (Bytes{0, 2, 0}));
  EXPECT_EQ(checkpointNumberBody(0x01020304), (Bytes{4, 3, 2, 1}));
  EXPECT_EQ(checkpointToggleBody(2, false), (Bytes{2, 0, 0, 0, 0}));
  EXPECT_EQ(registersGetBody(), (Bytes{0}));
  EXPECT_EQ(registersSetBody({{0, 0x12}, {3, 0x0810}}), (Bytes{0, 2, 0, 3, 0, 0x12, 0, 3, 3, 0x10, 0x08}));
  EXPECT_EQ(resetBody(1), (Bytes{1}));
  EXPECT_EQ(autostartBody("a.prg"), (Bytes{1, 0, 0, 5, 'a', '.', 'p', 'r', 'g'}));
  EXPECT_EQ(conditionSetBody(1, "A == $00"), (Bytes{1, 0, 0, 0, 8, 'A', ' ', '=', '=', ' ', '$', '0', '0'}));
  // header length counts only the body
  const Bytes req = encodeRequest(9, Command::MemoryGet, memoryGetBody(0, 0xff));
  EXPECT_EQ(req.size(), kRequestHeaderSize + 8);
  EXPECT_EQ(req[2], 8);
}

TEST(ViceMonitor, CompletingResponseTypes) {
  EXPECT_EQ(completingResponse(Command::CheckpointSet), ResponseType::CheckpointInfo);
  EXPECT_EQ(completingResponse(Command::CheckpointGet), ResponseType::CheckpointInfo);
  EXPECT_EQ(completingResponse(Command::RegistersGet), ResponseType::RegisterInfo);
  EXPECT_EQ(completingResponse(Command::RegistersSet), ResponseType::RegisterInfo);
  EXPECT_EQ(completingResponse(Command::CheckpointList), ResponseType::CheckpointList);
  EXPECT_EQ(completingResponse(Command::AdvanceInstructions), ResponseType::AdvanceInstructions);
  EXPECT_EQ(completingResponse(Command::Exit), ResponseType::Exit);
}

namespace {
// VICE manual 13.3 step 3 and 4: register info event (PC=$e5cf, A=0) then stopped event
const Bytes kRegisterEvent{0x02, 0x02, 0x0a, 0x00, 0x00, 0x00, 0x31, 0x00, 0xff, 0xff, 0xff,
                           0xff, 0x02, 0x00, 0x03, 0x03, 0xcf, 0xe5, 0x03, 0x00, 0x00, 0x00};
const Bytes kStoppedEvent{0x02, 0x02, 0x02, 0x00, 0x00, 0x00, 0x62, 0x00, 0xff, 0xff, 0xff, 0xff, 0xcf, 0xe5};
}  // namespace

TEST(ViceMonitor, DecodesEvents) {
  ResponseDecoder d;
  d.feed(kRegisterEvent);
  d.feed(kStoppedEvent);
  auto r = d.next();
  ASSERT_TRUE(r);
  EXPECT_TRUE(r->isEvent());
  EXPECT_EQ(r->responseType(), ResponseType::RegisterInfo);
  auto regs = parseRegisterInfo(r->body);
  ASSERT_TRUE(regs);
  EXPECT_EQ(*regs, (std::vector<RegisterValue>{{3, 0xe5cf}, {0, 0}}));
  r = d.next();
  ASSERT_TRUE(r);
  EXPECT_EQ(r->responseType(), ResponseType::Stopped);
  EXPECT_EQ(parsePc(r->body), 0xe5cf);
  EXPECT_FALSE(d.next());
  EXPECT_EQ(d.buffered(), 0u);
}

TEST(ViceMonitor, DecoderHandlesPartialReadsByteByByte) {
  Bytes stream = kRegisterEvent;
  stream.insert(stream.end(), kStoppedEvent.begin(), kStoppedEvent.end());
  ResponseDecoder d;
  std::vector<Response> got;
  for (std::uint8_t b : stream) {
    d.feed(&b, 1);
    while (auto r = d.next()) got.push_back(*r);
  }
  ASSERT_EQ(got.size(), 2u);
  EXPECT_EQ(got[0].responseType(), ResponseType::RegisterInfo);
  EXPECT_EQ(got[1].responseType(), ResponseType::Stopped);
}

TEST(ViceMonitor, DecoderSplitsInsideHeaderAndBody) {
  Response big;
  big.type = static_cast<std::uint8_t>(ResponseType::MemoryGet);
  big.requestId = 42;
  big.body = {0x00, 0x01};   // 256 bytes follow
  for (int i = 0; i < 256; ++i) big.body.push_back(static_cast<std::uint8_t>(i));
  const Bytes wire = encodeResponse(big);
  ResponseDecoder d;
  d.feed(wire.data(), 5);
  EXPECT_FALSE(d.next());
  d.feed(wire.data() + 5, 100);
  EXPECT_FALSE(d.next());
  d.feed(wire.data() + 105, wire.size() - 105);
  auto r = d.next();
  ASSERT_TRUE(r);
  EXPECT_EQ(r->requestId, 42u);
  auto mem = parseMemoryGet(r->body);
  ASSERT_TRUE(mem);
  ASSERT_EQ(mem->size(), 256u);
  EXPECT_EQ((*mem)[255], 255);
}

TEST(ViceMonitor, DecoderSkipsGarbageBeforeStx) {
  ResponseDecoder d;
  const Bytes junk{0x41, 0x42, 0x0a};
  d.feed(junk);
  d.feed(kStoppedEvent);
  auto r = d.next();
  ASSERT_TRUE(r);
  EXPECT_EQ(r->responseType(), ResponseType::Stopped);
  EXPECT_EQ(d.skippedBytes(), 3u);
}

TEST(ViceMonitor, CheckpointInfoRoundTrip) {
  // VICE manual 13.3 step 5
  const Bytes body{0x02, 0x00, 0x00, 0x00, 0x00, 0xe2, 0xfc, 0xe3, 0xfc, 0x01, 0x01, 0x04,
                   0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  auto c = parseCheckpointInfo(body);
  ASSERT_TRUE(c);
  EXPECT_EQ(c->number, 2u);
  EXPECT_FALSE(c->hit);
  EXPECT_EQ(c->start, 0xfce2);
  EXPECT_EQ(c->end, 0xfce3);
  EXPECT_TRUE(c->stopWhenHit);
  EXPECT_TRUE(c->enabled);
  EXPECT_EQ(c->operation, kOpExec);
  EXPECT_TRUE(c->temporary);
  EXPECT_EQ(encodeCheckpointInfo(*c), body);
  EXPECT_FALSE(parseCheckpointInfo(Bytes(10, 0)));
}

TEST(ViceMonitor, ParsesRegistersAndBanksAvailable) {
  const Bytes regs{2, 0, 4, 0, 8, 1, 'A', 5, 3, 16, 2, 'P', 'C'};
  auto r = parseRegistersAvailable(regs);
  ASSERT_TRUE(r);
  EXPECT_EQ(*r, (std::vector<RegisterDescription>{{0, 8, "A"}, {3, 16, "PC"}}));
  const Bytes banks{1, 0, 6, 1, 0, 3, 'c', 'p', 'u'};
  auto b = parseBanksAvailable(banks);
  ASSERT_TRUE(b);
  EXPECT_EQ(*b, (std::vector<BankDescription>{{1, "cpu"}}));
  EXPECT_FALSE(parseRegistersAvailable(Bytes{3, 0, 4, 0}));   // truncated
}

TEST(ViceMonitor, RegisterInfoSkipsLargerItems) {
  // a future VICE might send bigger items; the item size tells us how far to skip
  const Bytes body{2, 0, 4, 0, 0x12, 0, 0xee, 3, 1, 0x34, 0};
  auto r = parseRegisterInfo(body);
  ASSERT_TRUE(r);
  EXPECT_EQ(*r, (std::vector<RegisterValue>{{0, 0x12}, {1, 0x34}}));
}

TEST(ViceMonitor, MiscParsers) {
  EXPECT_EQ(parseCheckpointList(Bytes{3, 0, 0, 0}), 3u);
  EXPECT_FALSE(parsePc(Bytes{1}));
  EXPECT_EQ(formatFlags(0x00), "........");
  EXPECT_EQ(formatFlags(0xff), "NV-BDIZC");
  EXPECT_EQ(formatFlags(0x23), "..-...ZC");
  EXPECT_EQ(errorText(0x83), "command type not understood");
}
