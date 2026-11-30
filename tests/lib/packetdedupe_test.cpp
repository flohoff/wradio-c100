#include <algorithm>
#include <memory>
#include <vector>

#include "fecframe.h"
#include "msc/packet/dabservicecomponentmscpacketdata.h"
#include "testutil.h"

namespace {

constexpr int OWN = 1;
constexpr int FOREIGN = 2;

// Builds a packet stream, every packet carries a numbered data group
class Stream {
public:
  std::vector<Bytes> packets;
  std::vector<int> own; // ids of the data groups sent to OWN

  void add(int address) {
    int id = packets.size();
    Bytes group{0x40, 0x00, uint8_t(id >> 8), uint8_t(id)};
    appendCrc(group);

    Bytes p{uint8_t(m_continuity[address]++ << 4 | 0x0c | address >> 8),
            uint8_t(address), uint8_t(group.size())};
    m_continuity[address] &= 3;
    p.insert(p.end(), group.begin(), group.end());
    p.resize(PKT_SIZE - 2);
    appendCrc(p);

    if (address == OWN)
      own.push_back(id);
    packets.push_back(p);
  }

private:
  int m_continuity[1024] = {};
};

class Receiver {
public:
  std::vector<int> ids;

  explicit Receiver(bool fec = true) {
    m_component.setPacketAddress(OWN);
    m_component.setIsFecSchemeApplied(fec);
    m_callback = m_component.registerPacketDataCallback(
        [this](std::shared_ptr<DabDataFrame> f) {
          ids.push_back(f->userdata()[0] << 8 | f->userdata()[1]);
        });
  }

  void feed(const std::vector<Bytes> &packets) {
    for (const auto &p : packets)
      m_component.componentMscDataInput(p);
  }

  // The last packet is only processed once more data follows
  void flush() { m_component.componentMscDataInput(Bytes(1, 0)); }

private:
  DabServiceComponentMscPacketData m_component;
  std::shared_ptr<DabServiceComponentMscPacketData::DATA_FRAME_CALLBACK>
      m_callback;
};

// The dedupe drops up to two packets while initializing
bool allDelivered(const std::vector<int> &got, const std::vector<int> &sent,
                  size_t skip) {
  return got == std::vector<int>(sent.begin() + skip, sent.end());
}

// Other addresses must not delay our packets until FEC
void testForeignLive(const std::vector<int> &pattern, size_t skip) {
  Stream s;
  for (int i = 0; i < 60; i++)
    s.add(pattern[i % pattern.size()]);

  Receiver r;
  r.feed(s.packets);
  r.flush();
  CHECK(allDelivered(r.ids, s.own, skip));
}

void testForeignWithFec() {
  Stream s;
  for (int i = 0; i < FRAME_PKTS; i++)
    s.add(i % 3 ? FOREIGN : OWN);

  Receiver r;
  r.feed(withFec(s.packets));
  r.flush();
  CHECK(allDelivered(r.ids, s.own, 2));
}

// Break one byte in some packets and expect FEC to restore all of ours
void testRepair(const std::vector<int> &broken, size_t byte) {
  Stream s;
  for (int i = 0; i < FRAME_PKTS; i++)
    s.add(i % 2 ? FOREIGN : OWN);

  std::vector<Bytes> packets = withFec(s.packets);
  for (int i : broken)
    packets[i][byte] ^= 0x04;

  Receiver r;
  r.feed(packets);
  r.flush();
  CHECK(allDelivered(r.ids, s.own, 2));
}

void testNoFec() {
  Stream s;
  for (int i = 0; i < 20; i++)
    s.add(i % 2 ? FOREIGN : OWN);

  Receiver r(false);
  r.feed(s.packets);
  r.flush();
  CHECK(allDelivered(r.ids, s.own, 0));
}

} // namespace

int main() {
  testForeignLive({OWN, FOREIGN}, 2);
  testForeignLive({FOREIGN, OWN}, 1);
  testForeignLive({OWN, FOREIGN, FOREIGN, 3, OWN, 3}, 2);
  testForeignWithFec();
  // payload of one of our packets
  testRepair({20}, 8);
  // payload of a foreign packet
  testRepair({21}, 8);
  // address of one of our packets
  testRepair({20}, 1);
  // address of four of ours in a row, continuity can't detect that
  testRepair({20, 22, 24, 26}, 1);
  testNoFec();
  return testResult();
}
