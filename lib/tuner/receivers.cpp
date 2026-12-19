#include "tuner/receivers.h"

#include <cstdio>
#include <stdexcept>

#include "common/logging.h"
#include "tuner/raontunerinput.h"
#include "tuner/sc2tunerinput.h"

namespace wradio {

std::string Receiver::name() const {
  return m_type == Type::C100_SINGLE ? "wRadio C100 single" : "YHX SC2";
}

std::string Receiver::location() const {
  char location[16];
  snprintf(location, sizeof(location), "%03u/%03u", m_usb.bus, m_usb.address);
  return location;
}

std::unique_ptr<DabUsbTunerInput> Receiver::openRadio(int index) const {
  if (index < 0 || index >= radioCount())
    throw std::runtime_error("No such radio");

  auto device = std::make_shared<USB::Device>(m_usb.device.get());
  if (m_type == Type::C100_SINGLE)
    return std::unique_ptr<DabUsbTunerInput>(new RaonTunerInput(device));
  return std::unique_ptr<DabUsbTunerInput>(new Sc2TunerInput(device));
}

std::vector<Receiver> findReceivers() {
  static USB usb;
  std::vector<Receiver> receivers;

  // Both share the ID, they differ in the number of endpoints
  for (const auto &info : usb.list(0x16c0, 0x05dc)) {
    if (info.endpoints == 2)
      receivers.emplace_back(Receiver::Type::C100_SINGLE, info);
    else if (info.endpoints == 3)
      receivers.emplace_back(Receiver::Type::YHX_SC2, info);
    else
      WLOG_WARNING("usb", "Unsupported device with " << info.endpoints
                                                     << " endpoints");
  }
  return receivers;
}

} // namespace wradio
