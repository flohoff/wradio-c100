#ifndef RECEIVERS_H
#define RECEIVERS_H

#include <memory>
#include <string>
#include <vector>

#include "tuner/dabusbtunerinput.h"
#include "usb/usb.hpp"

namespace wradio {

// A supported USB receiver
class Receiver {
public:
  enum class Type { C100_SINGLE, YHX_SC2 };

  Receiver(Type type, USB::Info usb) : m_type{type}, m_usb{std::move(usb)} {}

  Type type() const { return m_type; }
  std::string name() const;
  // USB bus and address
  std::string location() const;
  // Number of usable radios
  int radioCount() const { return 1; }
  // Throws std::runtime_error if the device can't be used
  std::unique_ptr<DabUsbTunerInput> openRadio(int index = 0) const;

private:
  Type m_type;
  USB::Info m_usb;
};

// All supported receivers currently connected, throws std::runtime_error
std::vector<Receiver> findReceivers();

} // namespace wradio

#endif // RECEIVERS_H
