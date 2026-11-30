#include <regex>
#include <sstream>
#include <string>

#include "logging/stderrlogger.h"
#include "testutil.h"

using wradio::LogLevel;

int main() {
  std::ostringstream out;
  StderrLogger logger(LogLevel::Info, {"usb"}, out);

  CHECK(!logger.enabled(LogLevel::Debug, "tuner"));
  CHECK(logger.enabled(LogLevel::Info, "tuner"));
  CHECK(logger.enabled(LogLevel::Error, "tuner"));
  CHECK(logger.enabled(LogLevel::Trace, "usb"));

  logger.log(LogLevel::Warning, "msc.fec", "two\nlines\n");
  const std::string prefix = "\\d{4}-\\d\\d-\\d\\d \\d\\d:\\d\\d:\\d\\d\\."
                             "\\d{3} WARN  msc\\.fec: ";
  CHECK(std::regex_match(out.str(),
                         std::regex(prefix + "two\n" + prefix + "lines\n")));

  return testResult();
}
