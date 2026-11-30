#ifndef RTCMCONSUMER_H
#define RTCMCONSUMER_H

#include <memory>

#include "msc/packet/dabdataframe.h"
#include "rtcm/rtcmframe.h"
#include "rtcm/rtcmsink.h"

// Extracts RTCM frames from data groups and passes them to an optional sink
class RtcmConsumer {
public:
  explicit RtcmConsumer(std::unique_ptr<RtcmSink> sink);
  void dataFrameInput(std::shared_ptr<DabDataFrame> frame);

private:
  std::unique_ptr<RtcmSink> m_sink;
  RtcmFrame m_rtcm;
};

#endif
