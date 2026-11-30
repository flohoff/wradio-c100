#include "rtcm/rtcmconsumer.h"
#include "common/logging.h"

#include <iostream>
#include <utility>

RtcmConsumer::RtcmConsumer(std::unique_ptr<RtcmSink> sink)
    : m_sink(std::move(sink)) {}

void RtcmConsumer::dataFrameInput(std::shared_ptr<DabDataFrame> frame) {
  WLOG_TRACE("rtcm", "Frame callback called - adding bytes" << std::endl
                                                            << *frame);
  m_rtcm.append(frame->userdata(), frame->usersize());

  WLOG_TRACE("rtcm", "Total RTCM Frame buffer" << std::endl << m_rtcm);

  while (std::shared_ptr<RtcmFrame> sub = m_rtcm.nextFrame()) {
    if (m_sink)
      m_sink->pushRtcm(sub);
  }
}
