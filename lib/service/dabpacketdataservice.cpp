#include "service/dabpacketdataservice.h"

#include <iostream>

DabPacketDataService::DabPacketDataService(uint32_t freq, uint8_t ecc,
                                           uint16_t eid, uint32_t serviceid,
                                           DataFrameCallback callback)
    : JDabService(freq, ecc, eid, serviceid), m_callback(callback) {}

void DabPacketDataService::setLinkDabService(
    std::shared_ptr<DabService> linkedDabSrv) {
  std::cout << m_logTag << "Linking packet data service..." << std::endl;
  m_linkedDabService = linkedDabSrv;

  for (const auto &srvComp : linkedDabSrv->getServiceComponents()) {
    std::cout << m_logTag << "Component type "
              << srvComp->getServiceComponentType() << std::endl;

    // We only want the packet data component
    if (srvComp->getServiceComponentType() !=
        DabServiceComponent::SERVICECOMPONENTTYPE::MSC_PACKET_MODE_DATA)
      continue;

    auto packetComponent =
        std::static_pointer_cast<DabServiceComponentMscPacketData>(srvComp);
    m_registration = packetComponent->registerPacketDataCallback(m_callback);
  }
}
