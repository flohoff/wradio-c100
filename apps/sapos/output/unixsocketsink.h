#ifndef UNIXSOCKETSINK_H
#define UNIXSOCKETSINK_H

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "common/concurrent_queue.h"
#include "common/logging.h"
#include "rtcm/rtcmsink.h"

// Writes raw RTCM frames to a listening unix stream socket
class UnixSocketSink : public RtcmSink {
private:
  std::string m_path;
  int m_socket{-1};
  bool m_logFailure{true};
  std::atomic<bool> m_shutdown{false};
  std::atomic<bool> m_connected{false};
  ConcurrentQueue<std::shared_ptr<RtcmFrame>> m_queue;
  std::thread m_thread;

  void dropConnection() {
    m_connected = false;
    close(m_socket);
    m_socket = -1;
    m_queue.clear();
  }

  void connectSocket() {
    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::strncpy(addr.sun_path, m_path.c_str(), sizeof(addr.sun_path) - 1);

    m_socket = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (m_socket < 0 ||
        connect(m_socket, reinterpret_cast<struct sockaddr *>(&addr),
                sizeof(addr)) < 0) {
      // Log only once until connected again
      if (m_logFailure) {
        WLOG_WARNING("socket", "connect to " << m_path
                                             << " failed: " << strerror(errno)
                                             << " - retrying");
        m_logFailure = false;
      }
      dropConnection();
      return;
    }

    // Don't block forever on a stalled reader
    struct timeval tv{};
    tv.tv_sec = 5;
    setsockopt(m_socket, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    WLOG_INFO("socket", "Connected to " << m_path);
    m_logFailure = true;
    m_connected = true;
  }

  void sendFrame(RtcmFrame &frame) {
    size_t done = 0;
    while (done < frame.size()) {
      ssize_t r = send(m_socket, frame.data() + done, frame.size() - done,
                       MSG_NOSIGNAL);
      if (r < 0 && errno == EINTR)
        continue;
      if (r < 0) {
        WLOG_WARNING("socket",
                     "send to " << m_path << " failed: " << strerror(errno));
        dropConnection();
        return;
      }
      done += r;
    }
  }

  void run() {
    while (!m_shutdown) {
      if (!m_connected) {
        connectSocket();
        if (!m_connected)
          std::this_thread::sleep_for(std::chrono::milliseconds(2000));
        continue;
      }
      std::shared_ptr<RtcmFrame> frame;
      if (m_queue.tryPop(frame, std::chrono::milliseconds(200)))
        sendFrame(*frame);
    }
  }

public:
  explicit UnixSocketSink(const std::string &path) : m_path(path) {
    m_thread = std::thread(&UnixSocketSink::run, this);
  }

  ~UnixSocketSink() override {
    m_shutdown = true;
    m_thread.join();
    if (m_socket >= 0)
      close(m_socket);
  }

  void pushRtcm(std::shared_ptr<RtcmFrame> frame) override {
    // Don't queue if not connected
    if (m_connected)
      m_queue.push(frame);
  }
};

#endif
