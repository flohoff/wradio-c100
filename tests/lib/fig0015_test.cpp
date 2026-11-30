#include "fic/fig_00_ext_15.h"
#include "testutil.h"

#include <string>

// Header bytes: C/N, OE, P/D, extension 15
static const uint8_t TUNED = 0x0F, OTHER = 0x4F, HEARTBEAT = 0x8F;

int main() {
  using Phase = Fig_00_Ext_15::Phase;
  using Locations = std::vector<std::string>;

  Fig_00_Ext_15 heartbeat(Bytes{HEARTBEAT});
  CHECK(heartbeat.isValid());
  CHECK(heartbeat.isHeartbeat());

  // Alert area example of ETSI TS 104 089 annex C
  Fig_00_Ext_15 cardiff(Bytes{
      TUNED, 0x45, 0x83,                   // trigger, last, incident 3
      0x0A,  0xBB, 0x62, 0x40, 0xCC, 0x00, // LC1
      0x0A,  0xBB, 0x62, 0x50, 0xF7, 0x30, // LC2
      0x0A,  0x4B, 0x62, 0x83,             // LC3
      0x0A,  0xBB, 0x62, 0x90, 0x00, 0x07, // LC4
  });
  CHECK(cardiff.isValid());
  CHECK(!cardiff.isHeartbeat());
  CHECK(cardiff.getPhase() == Phase::TRIGGER);
  CHECK(cardiff.getSubchannelId() == 5);
  CHECK(cardiff.isLast());
  CHECK(cardiff.getStage() == 0);
  CHECK(cardiff.getIncidentId() == 3);
  CHECK(cardiff.getLocations().size() == 17);
  CHECK(cardiff.getLocations().front() == "Z10:B624A");
  CHECK((Locations(cardiff.getLocations().end() - 4,
                   cardiff.getLocations().end()) ==
         Locations{"Z10:B6283", "Z10:B6290", "Z10:B6291", "Z10:B6292"}));

  Fig_00_Ext_15 pre(Bytes{TUNED, 0x05, 0x3F, 0xC1});
  CHECK(pre.isValid());
  CHECK(pre.getPhase() == Phase::PRE_TRIGGER);
  CHECK(pre.getStartSecond() == 63);
  CHECK(pre.getStage() == 4);
  CHECK(pre.getLocations().empty());

  Fig_00_Ext_15 end(Bytes{TUNED, 0xC5});
  CHECK(end.isValid());
  CHECK(end.getPhase() == Phase::END);
  CHECK(!end.hasStatus());

  // Other ensemble, odd digit count, two following FIGs
  Fig_00_Ext_15 other(Bytes{OTHER, 0x10, 0xBC, 0x30, 0x81, 0x31, 0x23, 0x40});
  CHECK(other.isValid());
  CHECK(other.getEnsembleId() == 0x10BC);
  CHECK(other.getNff() == 2);
  CHECK(other.getLocations() == Locations{"Z1:1234"});
  CHECK(other.toString() == "other ensemble 0x10bc, Level 1 Critical, "
                            "incident 0, area Z1:1234");

  // Truncated or out of range
  CHECK(!Fig_00_Ext_15(Bytes{TUNED, 0x45}).isValid());
  CHECK(!Fig_00_Ext_15(Bytes{TUNED, 0x05}).isValid());
  CHECK(!Fig_00_Ext_15(Bytes{TUNED, 0xC5, 0x00}).isValid());
  CHECK(!Fig_00_Ext_15(Bytes{OTHER, 0x10}).isValid());
  CHECK(!Fig_00_Ext_15(Bytes{TUNED, 0x45, 0x80, 0x0A}).isValid());
  CHECK(!Fig_00_Ext_15(Bytes{TUNED, 0x45, 0x80, 0x0A, 0x4B, 0x62}).isValid());
  CHECK(!Fig_00_Ext_15(Bytes{TUNED, 0x45, 0x80, 0x0A, 0xDB, 0, 0, 0, 0, 0})
             .isValid());

  return testResult();
}
