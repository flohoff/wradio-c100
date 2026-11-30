#ifndef FECFRAME_H
#define FECFRAME_H

#include <vector>

#include "msc/packet/dabdatafec.h"
#include "testutil.h"

constexpr size_t PKT_SIZE = 24;
// One FEC frame holds 2256 bytes of data packets
constexpr int FRAME_PKTS = FEC_DATA_SIZE / PKT_SIZE;

// Appends the 9 FEC packets protecting the data packets
static inline std::vector<Bytes> withFec(std::vector<Bytes> packets) {
  uint8_t table[FEC_ROWS][FEC_DATA_COLUMNS + FEC_COLUMNS] = {};
  int pos = 0;
  for (const auto &p : packets) {
    for (uint8_t b : p) {
      table[pos % FEC_ROWS][FEC_PAD + pos / FEC_ROWS] = b;
      pos++;
    }
  }

  void *rs = init_rs_char(8, 0x11d, 0, 1, FEC_COLUMNS, 0);
  for (auto &row : table)
    encode_rs_char(rs, row, row + FEC_DATA_COLUMNS);
  free_rs_char(rs);

  for (int n = 0; n <= FEC_MAX_FEC_PKT; n++) {
    Bytes p(PKT_SIZE, 0);
    p[0] = n << 2 | 0x03;
    p[1] = 0xfe;
    for (int i = 0; i < FEC_PKT_BYTES; i++) {
      int o = n * FEC_PKT_BYTES + i;
      if (o < FEC_ROWS * FEC_COLUMNS)
        p[FEC_PKT_HDR_LENGTH + i] =
            table[o % FEC_ROWS][FEC_DATA_COLUMNS + o / FEC_ROWS];
    }
    packets.push_back(p);
  }
  return packets;
}

#endif
