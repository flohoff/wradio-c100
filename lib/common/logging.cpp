#include "common/logging.h"

#include <utility>

namespace wradio {

namespace {
// Never destroyed, threads may still log during exit
std::shared_ptr<Logger> &instance() {
  static auto *logger = new std::shared_ptr<Logger>();
  return *logger;
}
} // namespace

void setLogger(std::shared_ptr<Logger> logger) {
  std::atomic_store(&instance(), std::move(logger));
}

std::shared_ptr<Logger> logger() { return std::atomic_load(&instance()); }

} // namespace wradio
