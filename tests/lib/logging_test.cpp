#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "common/logging.h"
#include "msc/packet/dabdataframeaggregator.h"
#include "testutil.h"

namespace {

using wradio::LogLevel;

struct Entry {
  LogLevel level;
  std::string component;
  std::string message;
};

class Capture : public wradio::Logger {
public:
  explicit Capture(LogLevel level = LogLevel::Trace) : m_level(level) {}

  bool enabled(LogLevel level, const char *) const override {
    return level >= m_level;
  }

  void log(LogLevel level, const char *component,
           const std::string &message) override {
    std::lock_guard<std::mutex> lock(m_mutex);
    entries.push_back({level, component, message});
  }

  std::vector<Entry> entries;

private:
  LogLevel m_level;
  std::mutex m_mutex;
};

int evaluations = 0;
int counted() { return ++evaluations; }

void testSilentWithoutLogger() {
  std::ostringstream out;
  auto *old = std::cout.rdbuf(out.rdbuf());
  auto *olderr = std::cerr.rdbuf(out.rdbuf());
  WLOG_ERROR("test", "nobody " << counted());
  std::cout.rdbuf(old);
  std::cerr.rdbuf(olderr);
  CHECK(out.str().empty());
  CHECK(evaluations == 0);
}

void testMessages() {
  auto capture = std::make_shared<Capture>();
  wradio::setLogger(capture);
  WLOG_TRACE("a", "t");
  WLOG_DEBUG("b", "d");
  WLOG_INFO("c", "i");
  WLOG_WARNING("d", "w " << 42);
  WLOG_ERROR("e", "e");
  wradio::setLogger(nullptr);

  CHECK(capture->entries.size() == 5);
  if (capture->entries.size() != 5)
    return;
  CHECK(capture->entries[0].level == LogLevel::Trace);
  CHECK(capture->entries[3].level == LogLevel::Warning);
  CHECK(capture->entries[3].component == "d");
  CHECK(capture->entries[3].message == "w 42");
  CHECK(capture->entries[4].level == LogLevel::Error);
}

void testDisabledNotEvaluated() {
  auto capture = std::make_shared<Capture>(LogLevel::Warning);
  wradio::setLogger(capture);
  evaluations = 0;
  WLOG_INFO("test", counted());
  CHECK(evaluations == 0);
  WLOG_WARNING("test", counted());
  CHECK(evaluations == 1);
  CHECK(capture->entries.size() == 1);
  wradio::setLogger(nullptr);
}

// Stream formatting must not leak into the next message
void testNoFormatLeak() {
  auto capture = std::make_shared<Capture>();
  wradio::setLogger(capture);
  WLOG_INFO("test", std::hex << 255);
  WLOG_INFO("test", 255);
  CHECK(capture->entries.size() == 2);
  CHECK(capture->entries.back().message == "255");
  wradio::setLogger(nullptr);
}

void testReplace() {
  auto first = std::make_shared<Capture>();
  auto second = std::make_shared<Capture>();
  wradio::setLogger(first);
  WLOG_INFO("test", "1");
  wradio::setLogger(second);
  WLOG_INFO("test", "2");
  wradio::setLogger(nullptr);
  WLOG_INFO("test", "3");
  CHECK(first->entries.size() == 1);
  CHECK(second->entries.size() == 1);
}

void testThreads() {
  auto capture = std::make_shared<Capture>();
  wradio::setLogger(capture);
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; t++)
    threads.emplace_back([] {
      for (int i = 0; i < 1000; i++)
        WLOG_INFO("test", "message " << i);
    });
  for (int i = 0; i < 100; i++)
    wradio::setLogger(capture);
  for (auto &t : threads)
    t.join();
  CHECK(capture->entries.size() == 4000);
  wradio::setLogger(nullptr);
}

void testLibraryWarning() {
  auto capture = std::make_shared<Capture>(LogLevel::Warning);
  wradio::setLogger(capture);
  DabDataFrameAggregator aggregator;
  // first packet with continuity 0, last one with continuity 2
  for (uint8_t header : {0x08, 0x24}) {
    Bytes p(24, 0);
    p[0] = header;
    p[1] = 1;
    p[2] = 5;
    aggregator.input(std::make_shared<DabDataPkt>(0, p, p.size()));
  }
  CHECK(capture->entries.size() == 1);
  CHECK(!capture->entries.empty() &&
        capture->entries[0].component == "msc.packet" &&
        capture->entries[0].message.find("Continuity gap") !=
            std::string::npos);
  wradio::setLogger(nullptr);
}

} // namespace

int main() {
  testSilentWithoutLogger();
  testMessages();
  testDisabledNotEvaluated();
  testNoFormatLeak();
  testReplace();
  testThreads();
  testLibraryWarning();
  return testResult();
}
