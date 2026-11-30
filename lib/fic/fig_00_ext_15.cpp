#include "fic/fig_00_ext_15.h"

#include <sstream>

static const char HEX[] = "0123456789ABCDEF";

Fig_00_Ext_15::Fig_00_Ext_15(const std::vector<uint8_t> &figData)
    : Fig_00(figData) {
  m_valid = parseFigData(figData);
}

bool Fig_00_Ext_15::parseFigData(const std::vector<uint8_t> &figData) {
  // figData[0] is the type 0 header
  size_t pos = 1;
  const size_t size = figData.size();

  if (size == 1) {
    m_heartbeat = true;
    return true;
  }

  if (isOtherEnsemble()) {
    if (size < pos + 2)
      return false;
    m_ensembleId = figData[pos] << 8 | figData[pos + 1];
    pos += 2;
  } else {
    m_phase = static_cast<Phase>(figData[pos] >> 6);
    m_subchannelId = figData[pos++] & 0x3F;

    if (m_phase == Phase::SUSTAIN || m_phase == Phase::END)
      return pos == size;

    if (m_phase == Phase::PRE_TRIGGER) {
      if (pos >= size)
        return false;
      m_startSecond = figData[pos++] & 0x3F;
    }
  }

  if (pos >= size)
    return false;
  m_hasStatus = true;
  m_last = figData[pos] & 0x80;
  m_stage = (figData[pos] >> 4) & 0x07;
  m_incidentId = figData[pos++] & 0x0F;

  while (pos < size) {
    if (!parseLocation(figData, pos))
      return false;
  }
  return true;
}

bool Fig_00_Ext_15::parseLocation(const std::vector<uint8_t> &figData,
                                  size_t &pos) {
  if (figData.size() < pos + 2)
    return false;

  m_nff = figData[pos] >> 6;
  const unsigned zone = figData[pos++] & 0x3F;
  const bool hasSubCodes = figData[pos] & 0x80;
  const unsigned numDigits = (figData[pos] >> 4) & 0x07;
  std::string code = "Z" + std::to_string(zone) + ":";
  code += HEX[figData[pos++] & 0x0F];

  if (numDigits > (hasSubCodes ? 4u : 5u))
    return false;

  // Digits are padded to a full byte
  const size_t digitBytes = (numDigits + 1) / 2;
  if (figData.size() < pos + digitBytes + (hasSubCodes ? 2 : 0))
    return false;

  for (unsigned i = 0; i < numDigits; i++) {
    const uint8_t b = figData[pos + i / 2];
    code += HEX[i % 2 ? b & 0x0F : b >> 4];
  }
  pos += digitBytes;

  if (!hasSubCodes) {
    m_locations.push_back(code);
    return true;
  }

  const uint16_t subCodes = figData[pos] << 8 | figData[pos + 1];
  pos += 2;
  for (unsigned i = 0; i < 16; i++) {
    if (subCodes & (1u << i))
      m_locations.push_back(code + HEX[i]);
  }
  return true;
}

std::string Fig_00_Ext_15::toString() const {
  static const char *PHASES[] = {"Pre-trigger", "Trigger", "Sustain", "End"};
  static const char *STAGES[] = {
      "Level 1 Start", "Level 1 Update", "Level 1 Repeat", "Level 1 Critical",
      "Level 2 Start", "Level 2 Update", "Level 2 Repeat", "Test"};

  if (!m_valid)
    return "invalid";
  if (m_heartbeat)
    return "heartbeat";

  std::ostringstream s;
  if (isOtherEnsemble()) {
    s << "other ensemble 0x" << std::hex << m_ensembleId << std::dec;
  } else {
    s << PHASES[static_cast<uint8_t>(m_phase)] << " SubChId "
      << +m_subchannelId;
    if (m_phase == Phase::PRE_TRIGGER)
      s << " Sec " << +m_startSecond;
  }

  if (m_hasStatus) {
    s << ", " << STAGES[m_stage] << ", incident " << +m_incidentId << ", area";
    if (m_locations.empty())
      s << " whole ensemble";
    for (const auto &location : m_locations)
      s << " " << location;
  }
  return s.str();
}
