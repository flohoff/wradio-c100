#ifndef STDERRLOGGER_H
#define STDERRLOGGER_H

#include <iostream>
#include <mutex>
#include <set>
#include <string>

#include "common/logging.h"

// Writes timestamped lines, by default to stderr
class StderrLogger : public wradio::Logger {
public:
  // Components in traceComponents log everything
  StderrLogger(wradio::LogLevel level, std::set<std::string> traceComponents,
               std::ostream &out = std::cerr);

  bool enabled(wradio::LogLevel level, const char *component) const override;
  void log(wradio::LogLevel level, const char *component,
           const std::string &message) override;

private:
  const wradio::LogLevel m_level;
  const std::set<std::string> m_traceComponents;
  std::ostream &m_out;
  std::mutex m_mutex;
};

#endif
