#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

#include "dabdataframeaggregator.h"

namespace {

using Bytes = std::vector<uint8_t>;
using Packets = std::vector<std::shared_ptr<DabDataPkt>>;

int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << __FILE__ << ":" << __LINE__ << ": failed: " #cond "\n";     \
      failures++;                                                              \
    }                                                                          \
  } while (0)

constexpr uint8_t DG_CRC = 0x40;
constexpr uint8_t DG_EXT = 0x80;
constexpr size_t PKT_SIZE = 24;
constexpr size_t PKT_PAYLOAD = 19;

// Bitwise CRC CCITT, independent of the table based code under test
uint16_t crc16(const Bytes &d) {
  uint16_t c = 0xffff;
  for (uint8_t b : d) {
    c ^= b << 8;
    for (int k = 0; k < 8; k++)
      c = c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1;
  }
  return ~c;
}

Bytes payload(size_t len) {
  Bytes p(len);
  for (size_t i = 0; i < len; i++)
    p[i] = i * 7 + 1;
  return p;
}

// Data group: header, optional extension, data, optional CRC
Bytes dataGroup(const Bytes &data, uint8_t flags = DG_CRC) {
  Bytes g{flags, 0x00};
  if (flags & DG_EXT)
    g.insert(g.end(), {0x12, 0x34});
  g.insert(g.end(), data.begin(), data.end());
  if (flags & DG_CRC) {
    uint16_t c = crc16(g);
    g.push_back(c >> 8);
    g.push_back(c & 0xff);
  }
  return g;
}

std::shared_ptr<DabDataPkt> packet(int continuity, bool first, bool last,
                                   const Bytes &data) {
  Bytes p(PKT_SIZE, 0);
  p[0] = (continuity & 3) << 4 | first << 3 | last << 2;
  p[1] = 1; // address
  p[2] = data.size();
  std::copy(data.begin(), data.end(), p.begin() + 3);
  // The aggregator expects packet CRCs to be checked already
  return std::make_shared<DabDataPkt>(0, p, PKT_SIZE);
}

Packets packetize(const Bytes &group, int continuity = 0) {
  Packets pkts;
  size_t off = 0;
  do {
    size_t n = std::min(PKT_PAYLOAD, group.size() - off);
    pkts.push_back(packet(continuity++, off == 0, off + n == group.size(),
                          Bytes(group.begin() + off, group.begin() + off + n)));
    off += n;
  } while (off < group.size());
  return pkts;
}

// Returns all data groups the aggregator completed
std::vector<Bytes> feed(DabDataFrameAggregator &a, const Packets &pkts) {
  std::vector<Bytes> out;
  for (const auto &p : pkts) {
    if (a.input(p)) {
      auto f = a.frame();
      out.emplace_back(f->data(), f->data() + f->size());
    }
  }
  return out;
}

std::vector<Bytes> feed(const Packets &pkts) {
  DabDataFrameAggregator a;
  return feed(a, pkts);
}

Packets without(Packets p, size_t pos, size_t count = 1) {
  p.erase(p.begin() + pos, p.begin() + pos + count);
  return p;
}

void testSinglePacket() {
  Bytes g = dataGroup(payload(10));
  Packets p = packetize(g);
  CHECK(p.size() == 1);
  CHECK(p[0]->frame_oneandonly());
  CHECK(feed(p) == std::vector<Bytes>{g});
}

void testMultiPacket() {
  Bytes data = payload(100);
  Bytes g = dataGroup(data);
  DabDataFrameAggregator a;
  Packets p = packetize(g);
  CHECK(p.size() == 6);
  for (size_t i = 0; i + 1 < p.size(); i++)
    CHECK(!a.input(p[i]));
  CHECK(a.input(p.back()));
  auto f = a.frame();
  CHECK(f->size() == g.size());
  CHECK(f->usersize() == data.size());
  CHECK(Bytes(f->userdata(), f->userdata() + f->usersize()) == data);
}

void testContinuityWrap() {
  Bytes g = dataGroup(payload(150));
  for (int start = 0; start < 4; start++)
    CHECK(feed(packetize(g, start)) == std::vector<Bytes>{g});
}

void testExtension() {
  Bytes data = payload(40);
  DabDataFrameAggregator a;
  CHECK(feed(a, packetize(dataGroup(data, DG_CRC | DG_EXT))).size() == 1);
  auto f = a.frame();
  CHECK(f && f->usersize() == data.size());
  CHECK(f && Bytes(f->userdata(), f->userdata() + f->usersize()) == data);
}

void testNoCrcFlag() {
  Bytes g = dataGroup(payload(40), 0);
  CHECK(feed(packetize(g)) == std::vector<Bytes>{g});
}

void testCrcError() {
  Bytes g = dataGroup(payload(60));
  // header, data and both CRC bytes
  for (size_t pos : {size_t(1), size_t(30), g.size() - 2, g.size() - 1}) {
    Bytes bad = g;
    bad[pos] ^= 0x01;
    CHECK(feed(packetize(bad)).empty());
  }
}

void testTooShort() {
  for (size_t len = 0; len < 4; len++)
    CHECK(feed(packetize(Bytes(len, 0))).empty());
  for (size_t len = 4; len < 6; len++) {
    Bytes g(len, 0);
    g[0] = DG_EXT;
    CHECK(feed(packetize(g)).empty());
  }
}

// Without CRC only the continuity check can catch these
void testMissingPacket() {
  for (uint8_t flags : {DG_CRC, uint8_t(0)}) {
    Packets p = packetize(dataGroup(payload(100), flags));
    for (size_t i = 0; i < p.size(); i++)
      CHECK(feed(without(p, i)).empty());
  }
}

void testDuplicatePacket() {
  for (uint8_t flags : {DG_CRC, uint8_t(0)}) {
    Packets p = packetize(dataGroup(payload(100), flags));
    p.insert(p.begin() + 2, p[2]);
    CHECK(feed(p).empty());
  }
}

// A gap of 4 keeps the continuity intact, only the CRC catches it
void testFourPacketsMissing() {
  Packets p = packetize(dataGroup(payload(150)));
  CHECK(feed(without(p, 2, 4)).empty());
}

void testRecoveryAfterGap() {
  Bytes g = dataGroup(payload(100));
  DabDataFrameAggregator a;
  CHECK(feed(a, without(packetize(g), 2)).empty());
  CHECK(feed(a, packetize(g, 1)) == std::vector<Bytes>{g});
}

void testLostLastPacket() {
  Bytes g1 = dataGroup(payload(100));
  Bytes g2 = dataGroup(payload(50));
  Packets p1 = packetize(g1);
  DabDataFrameAggregator a;
  CHECK(feed(a, without(p1, p1.size() - 1)).empty());
  CHECK(feed(a, packetize(g2, 2)) == std::vector<Bytes>{g2});
}

void testOneAndOnlyInterrupts() {
  Bytes g = dataGroup(payload(10));
  Packets p = packetize(dataGroup(payload(60)));
  DabDataFrameAggregator a;
  CHECK(feed(a, {p[0], p[1]}).empty());
  CHECK(feed(a, packetize(g, 2)) == std::vector<Bytes>{g});
  // Rest of the interrupted group is ignored
  CHECK(feed(a, {p[2], p[3]}).empty());
}

void testBackToBack() {
  Bytes g1 = dataGroup(payload(30));
  Bytes g2 = dataGroup(payload(70));
  Packets p = packetize(g1);
  Packets p2 = packetize(g2, p.size());
  p.insert(p.end(), p2.begin(), p2.end());
  CHECK((feed(p) == std::vector<Bytes>{g1, g2}));
}

} // namespace

int main() {
  testSinglePacket();
  testMultiPacket();
  testContinuityWrap();
  testExtension();
  testNoCrcFlag();
  testCrcError();
  testTooShort();
  testMissingPacket();
  testDuplicatePacket();
  testFourPacketsMissing();
  testRecoveryAfterGap();
  testLostLastPacket();
  testOneAndOnlyInterrupts();
  testBackToBack();

  if (failures) {
    std::cerr << failures << " checks failed" << std::endl;
    return 1;
  }
  std::cout << "All tests passed" << std::endl;
  return 0;
}
