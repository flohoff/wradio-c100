#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "common/logging.h"
#include "fic/ficparser.h"
#include "testutil.h"

namespace {

class Capture : public wradio::Logger {
public:
  bool enabled(wradio::LogLevel level, const char *) const override {
    return level >= wradio::LogLevel::Warning;
  }
  void log(wradio::LogLevel, const char *,
           const std::string &message) override {
    messages.push_back(message);
  }
  bool contains(const std::string &text) const {
    for (const auto &message : messages)
      if (message.find(text) != std::string::npos)
        return true;
    return false;
  }
  std::vector<std::string> messages;
};

const std::chrono::milliseconds timeout{50};

void wait() { std::this_thread::sleep_for(timeout * 2); }

// End marker padded FIBs
Bytes ficData() {
  Bytes fib(30, 0);
  fib[0] = 0xff;
  appendCrc(fib);
  Bytes data;
  for (int i = 0; i < 12; i++)
    data.insert(data.end(), fib.begin(), fib.end());
  return data;
}

} // namespace

int main() {
  auto capture = std::make_shared<Capture>();
  wradio::setLogger(capture);

  const Bytes good = ficData();
  Bytes shifted(7, 0x55);
  shifted.insert(shifted.end(), good.begin(), good.end() - 7);
  const Bytes garbage(384, 0x55);

  FicParser parser(timeout);

  parser.call(good);
  wait();
  parser.call(good);
  CHECK(!parser.takeStuck());
  CHECK(capture->messages.empty());

  parser.call(shifted);
  CHECK(!parser.takeStuck());
  wait();
  parser.call(shifted);
  CHECK(parser.takeStuck());
  CHECK(!parser.takeStuck());
  CHECK(capture->contains("11 valid at offset 7"));

  // only again after another timeout
  parser.call(shifted);
  CHECK(!parser.takeStuck());
  wait();
  parser.call(garbage);
  CHECK(parser.takeStuck());
  CHECK(capture->contains("no valid one at any offset"));

  parser.call(good);
  CHECK(capture->contains("Valid FIBs again after 2"));

  // a valid read in between restarts the timeout
  parser.call(garbage);
  wait();
  parser.call(good);
  parser.call(garbage);
  CHECK(!parser.takeStuck());

  // short reads are ignored
  parser.call(Bytes(5, 0));

  return testResult();
}
