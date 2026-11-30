#include <algorithm>
#include <memory>
#include <vector>

#include "fecframe.h"
#include "testutil.h"

namespace {

// Parity bytes in the last FEC packet, the rest is padding
constexpr int LAST_PARITY =
    FEC_ROWS * FEC_COLUMNS - FEC_MAX_FEC_PKT * FEC_PKT_BYTES;
constexpr int LAST_PKT = FRAME_PKTS + FEC_MAX_FEC_PKT;
// Reed Solomon corrects half as many bytes as there are parity bytes
constexpr int MAX_ERRORS = FEC_COLUMNS / 2;

std::vector<Bytes> frame() {
  std::vector<Bytes> packets;
  for (int p = 0; p < FRAME_PKTS; p++) {
    Bytes b{0x0c, 0x01, 19};
    for (int i = 0; i < 19; i++)
      b.push_back(p * 31 + i);
    appendCrc(b);
    packets.push_back(b);
  }
  return withFec(packets);
}

// Packets are 2 columns wide, so byte "row" of a packet lands in that row
void corruptRow(std::vector<Bytes> &packets, int row, int errors) {
  for (int i = 0; i < errors; i++)
    packets[i * 2][row] ^= 0x55;
}

void corruptPadding(std::vector<Bytes> &packets) {
  for (size_t i = FEC_PKT_HDR_LENGTH + LAST_PARITY; i < PKT_SIZE; i++)
    packets[LAST_PKT][i] = 0xaa;
}

// Runs FEC and returns the data packets afterwards
std::vector<Bytes> decode(const std::vector<Bytes> &packets) {
  DabDataFec fec;
  std::vector<std::shared_ptr<DabDataPkt>> pkts;
  for (size_t i = 0; i < packets.size(); i++) {
    pkts.push_back(std::make_shared<DabDataPkt>(i, packets[i], PKT_SIZE));
    bool done = fec.packetInput(pkts.back());
    CHECK(done == (i == packets.size() - 1));
  }

  std::vector<Bytes> out;
  for (int p = 0; p < FRAME_PKTS; p++) {
    CHECK(pkts[p]->fec_handled());
    out.push_back(pkts[p]->data_vector());
  }
  return out;
}

bool restored(const std::vector<Bytes> &got, const std::vector<Bytes> &want) {
  return std::equal(got.begin(), got.end(), want.begin());
}

void testLayout() {
  CHECK(LAST_PARITY == 16);
  CHECK(frame().size() == FRAME_PKTS + FEC_MAX_FEC_PKT + 1);
}

void testErrorFree() { CHECK(restored(decode(frame()), frame())); }

void testCorrectionLimit() {
  for (int row = 0; row < FEC_ROWS; row++) {
    std::vector<Bytes> p = frame();
    corruptRow(p, row, MAX_ERRORS);
    CHECK(restored(decode(p), frame()));
  }
}

void testUncorrectableRow() {
  std::vector<Bytes> p = frame();
  corruptRow(p, 3, MAX_ERRORS + 1);
  corruptRow(p, 4, 1);
  std::vector<Bytes> want = frame();
  // Row 3 stays broken, row 4 is repaired
  corruptRow(want, 3, MAX_ERRORS + 1);
  CHECK(restored(decode(p), want));
}

// Broken padding must not use up correction capacity of any row
void testPaddingIgnored() {
  std::vector<Bytes> p = frame();
  corruptPadding(p);
  for (int row = 0; row < FEC_ROWS; row++)
    corruptRow(p, row, MAX_ERRORS);
  CHECK(restored(decode(p), frame()));
}

// The parity bytes in front of the padding are still used
void testLastParityUsed() {
  for (int i = 0; i < LAST_PARITY; i++) {
    int row = (FEC_MAX_FEC_PKT * FEC_PKT_BYTES + i) % FEC_ROWS;
    std::vector<Bytes> p = frame();
    p[LAST_PKT][FEC_PKT_HDR_LENGTH + i] ^= 0x55;
    corruptRow(p, row, MAX_ERRORS);
    // One error too many
    std::vector<Bytes> want = frame();
    corruptRow(want, row, MAX_ERRORS);
    CHECK(restored(decode(p), want));
  }
}

// Parity error patterns which make the decoder claim more than MAX_ERRORS
struct Miscorrection {
  int count;
  uint8_t parity[FEC_COLUMNS];
};

const Miscorrection MISCORRECTIONS[] = {
    {9,
     {0x90, 0x76, 0xcc, 0x44, 0xdf, 0x46, 0xae, 0x93, 0x9a, 0x7c, 0x23, 0x5e,
      0x9c, 0x4c, 0xd2, 0x53}},
    // more than the 10 positions which fit the former buffer
    {11,
     {0x54, 0xad, 0x45, 0x7a, 0x1b, 0xa5, 0xdc, 0xf3, 0xe9, 0x77, 0x07, 0x09,
      0x99, 0xb8, 0x66, 0x80}},
};

// Make sure the patterns still trigger the decoder as intended
void testMiscorrectionPatterns() {
  void *rs = init_rs_char(8, 0x11d, 0, 1, FEC_COLUMNS, 0);
  for (const auto &m : MISCORRECTIONS) {
    uint8_t row[FEC_DATA_COLUMNS + FEC_COLUMNS] = {};
    std::copy(m.parity, m.parity + FEC_COLUMNS, row + FEC_DATA_COLUMNS);
    int pos[FEC_COLUMNS];
    CHECK(decode_rs_char(rs, row, pos, 0) == m.count);
  }
  free_rs_char(rs);
}

// Such a row must be treated as uncorrectable, others are still repaired
void testMiscorrectionRejected() {
  for (const auto &m : MISCORRECTIONS) {
    for (int row = 0; row < FEC_ROWS; row++) {
      std::vector<Bytes> p = frame();
      for (int col = 0; col < FEC_COLUMNS; col++) {
        int o = col * FEC_ROWS + row;
        p[FRAME_PKTS + o / FEC_PKT_BYTES]
         [FEC_PKT_HDR_LENGTH + o % FEC_PKT_BYTES] ^= m.parity[col];
      }
      corruptRow(p, (row + 1) % FEC_ROWS, 1);
      CHECK(restored(decode(p), frame()));
    }
  }
}

} // namespace

int main() {
  testLayout();
  testErrorFree();
  testCorrectionLimit();
  testUncorrectableRow();
  testPaddingIgnored();
  testLastParityUsed();
  testMiscorrectionPatterns();
  testMiscorrectionRejected();
  return testResult();
}
