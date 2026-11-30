#include "rtcm/rtcmconsumer.h"

#include <iostream>
#include <utility>

RtcmConsumer::RtcmConsumer(std::unique_ptr<RtcmSink> sink)
    : m_sink(std::move(sink)) {}

void RtcmConsumer::dataFrameInput(std::shared_ptr<DabDataFrame> frame) {
#ifdef DEBUG_RTCMCONSUMER
  std::cout << "Frame callback called - adding bytes" << std::endl
            << *frame << std::endl;
#endif
  m_rtcm.append(frame->userdata(), frame->usersize());

#ifdef DEBUG_RTCMCONSUMER
  std::cout << "Total RTCM Frame buffer" << std::endl << m_rtcm << std::endl;
#endif

  while (std::shared_ptr<RtcmFrame> sub = m_rtcm.nextFrame())
    m_sink->pushRtcm(sub);
}
