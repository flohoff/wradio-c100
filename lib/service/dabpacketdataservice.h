#ifndef DABPACKETDATASERVICE_H
#define DABPACKETDATASERVICE_H

#include <cstdint>
#include <memory>

#include "msc/packet/dabservicecomponentmscpacketdata.h"
#include "service/jdabservice.h"

// Service passing the data groups of its packet data components to a callback
class DabPacketDataService : public JDabService {
public:
  using DataFrameCallback =
      DabServiceComponentMscPacketData::DATA_FRAME_CALLBACK;

  DabPacketDataService(uint32_t freq, uint8_t ecc, uint16_t eid,
                       uint32_t serviceid, DataFrameCallback callback);
  void setLinkDabService(std::shared_ptr<DabService> linkedDabSrv) override;

private:
  DataFrameCallback m_callback;
  // Keeps the registration alive
  std::shared_ptr<DataFrameCallback> m_registration;
};

#endif
