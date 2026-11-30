#ifndef WRADIO_LOGGING_H
#define WRADIO_LOGGING_H

#include <memory>
#include <sstream>
#include <string>

namespace wradio {

enum class LogLevel { Trace, Debug, Info, Warning, Error };

// Implemented by the application - called from several threads
class Logger {
public:
  virtual ~Logger() = default;
  virtual bool enabled(LogLevel level, const char *component) const = 0;
  virtual void log(LogLevel level, const char *component,
                   const std::string &message) = 0;
};

// Without a logger the library is silent
void setLogger(std::shared_ptr<Logger> logger);
std::shared_ptr<Logger> logger();

} // namespace wradio

// The stream expression is only evaluated if the message is enabled
#define WLOG(level, component, expr)                                           \
  do {                                                                         \
    std::shared_ptr<wradio::Logger> wlogger_ = wradio::logger();               \
    if (wlogger_ && wlogger_->enabled(level, component)) {                     \
      std::ostringstream wlogstream_;                                          \
      wlogstream_ << expr;                                                     \
      wlogger_->log(level, component, wlogstream_.str());                      \
    }                                                                          \
  } while (0)

#define WLOG_TRACE(component, expr)                                            \
  WLOG(wradio::LogLevel::Trace, component, expr)
#define WLOG_DEBUG(component, expr)                                            \
  WLOG(wradio::LogLevel::Debug, component, expr)
#define WLOG_INFO(component, expr) WLOG(wradio::LogLevel::Info, component, expr)
#define WLOG_WARNING(component, expr)                                          \
  WLOG(wradio::LogLevel::Warning, component, expr)
#define WLOG_ERROR(component, expr)                                            \
  WLOG(wradio::LogLevel::Error, component, expr)

#endif
