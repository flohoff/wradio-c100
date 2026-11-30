#ifndef TESTUTIL_H
#define TESTUTIL_H

#include <cstdint>
#include <iostream>
#include <vector>

using Bytes = std::vector<uint8_t>;

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << __FILE__ << ":" << __LINE__ << ": failed: " #cond "\n";     \
      failures++;                                                              \
    }                                                                          \
  } while (0)

// Bitwise CRC CCITT, independent of the table based code under test
static inline uint16_t crc16(const Bytes &d) {
  uint16_t c = 0xffff;
  for (uint8_t b : d) {
    c ^= b << 8;
    for (int k = 0; k < 8; k++)
      c = c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1;
  }
  return ~c;
}

static inline void appendCrc(Bytes &d) {
  uint16_t c = crc16(d);
  d.push_back(c >> 8);
  d.push_back(c & 0xff);
}

static inline int testResult() {
  if (failures) {
    std::cerr << failures << " checks failed" << std::endl;
    return 1;
  }
  std::cout << "All tests passed" << std::endl;
  return 0;
}

#endif
