#ifndef FIG_00_EXT_15_H
#define FIG_00_EXT_15_H

#include <string>
#include <vector>

#include "fic/fig_00.h"

// ETSI TS 104 089 annex E: Emergency Warning System
class Fig_00_Ext_15 : public Fig_00 {

public:
  enum class Phase : uint8_t { PRE_TRIGGER, TRIGGER, SUSTAIN, END };

  explicit Fig_00_Ext_15(const std::vector<uint8_t> &figData);

  bool isValid() const { return m_valid; }
  bool isHeartbeat() const { return m_heartbeat; }
  // Always TRIGGER for other ensembles
  Phase getPhase() const { return m_phase; }
  // Tuned ensemble only
  uint8_t getSubchannelId() const { return m_subchannelId; }
  // Pre-trigger only
  uint8_t getStartSecond() const { return m_startSecond; }
  // Other ensemble only
  uint16_t getEnsembleId() const { return m_ensembleId; }

  // Pre-trigger and trigger only
  bool hasStatus() const { return m_hasStatus; }
  bool isLast() const { return m_last; }
  uint8_t getStage() const { return m_stage; }
  uint8_t getIncidentId() const { return m_incidentId; }

  // Following FIGs of this alert set
  uint8_t getNff() const { return m_nff; }
  // Like "Z10:B62", empty means whole coverage area
  const std::vector<std::string> &getLocations() const { return m_locations; }

  std::string toString() const;

private:
  bool parseFigData(const std::vector<uint8_t> &figData);
  bool parseLocation(const std::vector<uint8_t> &figData, size_t &pos);

  bool m_valid{false};
  bool m_heartbeat{false};
  Phase m_phase{Phase::TRIGGER};
  uint8_t m_subchannelId{0};
  uint8_t m_startSecond{0};
  uint16_t m_ensembleId{0};
  bool m_hasStatus{false};
  bool m_last{false};
  uint8_t m_stage{0};
  uint8_t m_incidentId{0};
  uint8_t m_nff{0};
  std::vector<std::string> m_locations;
};

#endif // FIG_00_EXT_15_H
