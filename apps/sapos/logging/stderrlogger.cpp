#include "logging/stderrlogger.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <sstream>
#include <utility>

namespace {

const char *levelName(wradio::LogLevel level) {
  switch (level) {
  case wradio::LogLevel::Trace:
    return "TRACE";
  case wradio::LogLevel::Debug:
    return "DEBUG";
  case wradio::LogLevel::Info:
    return "INFO ";
  case wradio::LogLevel::Warning:
    return "WARN ";
  case wradio::LogLevel::Error:
    return "ERROR";
  }
  return "?    ";
}

std::string timestamp() {
  auto now = std::chrono::system_clock::now();
  std::time_t seconds = std::chrono::system_clock::to_time_t(now);
  int millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                   now.time_since_epoch())
                   .count() %
               1000;

  struct tm tm{};
  localtime_r(&seconds, &tm);
  char date[32];
  std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &tm);
  char result[40];
  std::snprintf(result, sizeof(result), "%s.%03d", date, millis);
  return result;
}

} // namespace

StderrLogger::StderrLogger(wradio::LogLevel level,
                           std::set<std::string> traceComponents,
                           std::ostream &out)
    : m_level(level), m_traceComponents(std::move(traceComponents)),
      m_out(out) {}

bool StderrLogger::enabled(wradio::LogLevel level,
                           const char *component) const {
  return level >= m_level || m_traceComponents.count(component);
}

void StderrLogger::log(wradio::LogLevel level, const char *component,
                       const std::string &message) {
  const std::string prefix =
      timestamp() + " " + levelName(level) + " " + component + ": ";

  // Every line of a multi line message gets the prefix
  std::istringstream lines(message);
  std::string line;
  std::string text;
  while (std::getline(lines, line))
    text += prefix + line + "\n";
  if (text.empty())
    text = prefix + "\n";

  std::lock_guard<std::mutex> lock(m_mutex);
  m_out << text << std::flush;
}
