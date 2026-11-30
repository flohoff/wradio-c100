#include <algorithm>
#include <cstdlib>
#include <vector>

#include "rtcm/rtcmframe.h"
#include "testutil.h"

namespace {

constexpr size_t MAX_PAYLOAD = 1023;

// Bitwise CRC-24Q, independent of the table based code under test
uint32_t crc24(const Bytes &d) {
  uint32_t c = 0;
  for (uint8_t b : d) {
    c ^= uint32_t(b) << 16;
    for (int k = 0; k < 8; k++) {
      c <<= 1;
      if (c & 0x1000000)
        c ^= 0x1864cfb;
    }
  }
  return c;
}

Bytes rtcm(size_t len, uint8_t seed = 1) {
  Bytes f{RTCM_PREAMBLE, uint8_t(len >> 8), uint8_t(len)};
  for (size_t i = 0; i < len; i++)
    f.push_back(seed + i * 13);
  uint32_t c = crc24(f);
  f.insert(f.end(), {uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)});
  return f;
}

Bytes join(const std::vector<Bytes> &parts) {
  Bytes out;
  for (const auto &p : parts)
    out.insert(out.end(), p.begin(), p.end());
  return out;
}

std::vector<Bytes> feed(RtcmFrame &buf, Bytes data) {
  buf.append(data.data(), data.size());
  std::vector<Bytes> out;
  while (auto f = buf.nextFrame())
    out.emplace_back(f->data(), f->data() + f->size());
  return out;
}

std::vector<Bytes> feed(const Bytes &data) {
  RtcmFrame buf;
  return feed(buf, data);
}

void testAllLengths() {
  for (size_t len = 0; len <= MAX_PAYLOAD; len++) {
    Bytes f = rtcm(len);
    RtcmFrame buf;
    buf.append(f.data(), f.size());
    CHECK(buf.length() == len + 6);
    CHECK(buf.crc_valid());
    CHECK(feed(buf, {}) == std::vector<Bytes>{f});
    CHECK(buf.size() == 0);
  }
}

void testShortBuffer() {
  Bytes f = rtcm(10);
  for (size_t n = 0; n < f.size(); n++) {
    RtcmFrame buf;
    buf.append(f.data(), n);
    CHECK(buf.length() == (n < 3 ? 0 : f.size()));
    CHECK(!buf.crc_valid());
    CHECK(!buf.nextFrame());
    CHECK(buf.size() == n);
  }
}

void testChunked() {
  std::vector<Bytes> frames{rtcm(20), rtcm(0), rtcm(506, 3), rtcm(7, 9)};
  Bytes data = join(frames);
  for (size_t chunk = 1; chunk < 70; chunk++) {
    RtcmFrame buf;
    std::vector<Bytes> got;
    for (size_t o = 0; o < data.size(); o += chunk) {
      auto end = std::min(o + chunk, data.size());
      for (auto &f : feed(buf, Bytes(data.begin() + o, data.begin() + end)))
        got.push_back(f);
    }
    CHECK(got == frames);
    CHECK(buf.size() == 0);
  }
}

void testCrcError() {
  Bytes good = rtcm(30);
  Bytes next = rtcm(15, 5);
  for (size_t pos = 0; pos < good.size(); pos++) {
    Bytes bad = good;
    bad[pos] ^= 0x01;
    CHECK(feed(join({bad, next})) == std::vector<Bytes>{next});
  }
}

void testGarbage() {
  Bytes a = rtcm(12);
  Bytes b = rtcm(40, 7);
  Bytes junk{0x00, 0x11, RTCM_PREAMBLE, 0xff, 0x22};
  CHECK((feed(join({junk, a, junk, b, junk})) == std::vector<Bytes>{a, b}));

  RtcmFrame buf;
  CHECK(feed(buf, Bytes(5000, 0x55)).empty());
  CHECK(buf.size() == 0);
}

void testReservedBits() {
  Bytes f{RTCM_PREAMBLE, 0x04, 0x00};
  uint32_t c = crc24(f);
  f.insert(f.end(), {uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)});
  CHECK(feed(f).empty());
}

// The rest of a frame got lost, following frames must not be held back
void testTruncated() {
  Bytes lost = rtcm(900);
  lost.resize(100);
  Bytes a = rtcm(12);
  Bytes b = rtcm(40, 7);
  RtcmFrame buf;
  CHECK(feed(buf, lost).empty());
  CHECK(feed(buf, a) == std::vector<Bytes>{a});
  CHECK(feed(buf, b) == std::vector<Bytes>{b});
  CHECK(buf.size() == 0);
}

// The start of a frame got lost
void testMissingStart() {
  Bytes lost = rtcm(200);
  lost.erase(lost.begin(), lost.begin() + 50);
  Bytes a = rtcm(12);
  CHECK(feed(join({lost, a})) == std::vector<Bytes>{a});
}

void testRandomNoise() {
  srand(1);
  RtcmFrame buf;
  std::vector<Bytes> sent, got;
  for (int i = 0; i < 2000; i++) {
    Bytes noise(rand() % 40);
    for (auto &n : noise)
      n = rand() % 4 ? rand() : RTCM_PREAMBLE;
    sent.push_back(rtcm(rand() % 100, i));
    for (auto &f : feed(buf, join({noise, sent.back()})))
      got.push_back(f);
    CHECK(buf.size() <= MAX_PAYLOAD + 6);
  }
  CHECK(got == sent);
}

} // namespace

int main() {
  testAllLengths();
  testShortBuffer();
  testChunked();
  testCrcError();
  testGarbage();
  testReservedBits();
  testTruncated();
  testMissingStart();
  testRandomNoise();
  return testResult();
}
