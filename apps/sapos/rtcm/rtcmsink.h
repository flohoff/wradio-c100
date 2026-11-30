#ifndef RTCMSINK_H
#define RTCMSINK_H

#include <memory>

#include "rtcm/rtcmframe.h"

class RtcmSink {
public:
  virtual ~RtcmSink() = default;
  virtual void pushRtcm(std::shared_ptr<RtcmFrame> frame) = 0;
};

#endif
