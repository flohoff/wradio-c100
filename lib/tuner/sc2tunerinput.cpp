#include "tuner/sc2tunerinput.h"

#include <algorithm>

#include "common/logging.h"

namespace {
constexpr int ENDPOINT_OUT = 0x02;
constexpr int ENDPOINT_IN = 0x82;
// Multiplied by 10ms in USB::Device, tuning takes more than a second
constexpr unsigned TIMEOUT = 300;

constexpr uint8_t SUBCHANNEL_FIC = 0x64;
constexpr uint16_t FIC_BLOCK = 384;
constexpr uint16_t MSC_MAX = 3840;
// The device resets 1.4s after the last request while streaming
constexpr std::chrono::milliseconds POLL_INTERVAL{2};
constexpr std::chrono::seconds TUNE_RETRY{1};
} // namespace

Sc2TunerInput::Sc2TunerInput(std::shared_ptr<USB::Device> usbDevice)
    : m_usbDevice{usbDevice} {
  m_ensembleFinishedCb = registerEnsembleCollectDoneCallback(
      [this]() { ensembleCollectFinished(); });
  m_dataThread = std::thread(&Sc2TunerInput::dataThread, this);
  m_usbThread = std::thread(&Sc2TunerInput::usbThread, this);
}

Sc2TunerInput::~Sc2TunerInput() {
  m_running = false;
  // First, as it stops the stream
  m_usbThread.join();
  m_dataThread.join();
  // Ends the FIC parser thread before our members are gone
  reset();
}

void Sc2TunerInput::tuneFrequency(int frequencyKHz) {
  std::lock_guard<std::mutex> lock(m_requestMutex);
  m_service.reset();
  m_requestedFrequency = frequencyKHz;
  m_tuneRequested = true;
}

void Sc2TunerInput::startService(std::shared_ptr<JDabService> serviceLink) {
  std::lock_guard<std::mutex> lock(m_requestMutex);
  if (m_service == serviceLink)
    return;
  m_service = serviceLink;
  m_requestedFrequency = serviceLink->getEnsembleFrequency();
  m_tuneRequested = true;
}

void Sc2TunerInput::stopService(const DabService &) {
  stopAllRunningServices();
}

void Sc2TunerInput::stopAllRunningServices() {
  std::lock_guard<std::mutex> lock(m_requestMutex);
  m_service.reset();
  m_stopRequested = true;
}

void Sc2TunerInput::startServiceScan() {
  WLOG_WARNING("tuner", "Service scan is not supported on this receiver");
}

bool Sc2TunerInput::command(const Bytes &request, Bytes &reply) {
  Bytes out{request};
  int r = m_usbDevice->bulk_write(ENDPOINT_OUT, out, TIMEOUT);
  if (r == static_cast<int>(out.size())) {
    reply.assign(4096, 0);
    r = m_usbDevice->bulk_read(ENDPOINT_IN, reply, TIMEOUT);
    // Replies start with the request opcode plus 0x80
    if (r > 0 && reply[0] == (request[0] | 0x80))
      return true;
  }
  WLOG_ERROR("tuner", "Command " << std::hex << +request[0] << std::dec
                                 << " failed: " << r);
  return false;
}

bool Sc2TunerInput::command(const Bytes &request) {
  Bytes reply;
  return command(request, reply);
}

bool Sc2TunerInput::setup() {
  // Drop replies left over by an earlier run
  Bytes stale(4096);
  while (m_usbDevice->bulk_read(ENDPOINT_IN, stale, 10) > 0)
    stale.assign(4096, 0);

  Bytes id;
  if (!command({0x43, 0, 0, 0}) || !command({0x10, 0, 0, 1}) ||
      !command({0x59, 0, 0, 0}) || !command({0x00, 0, 0, 0}, id))
    return false;

  if (id.size() < 4 || id[1] != 'D' || id[2] != 'A' || id[3] != 'B') {
    WLOG_ERROR("tuner", "Unexpected receiver ID");
    return false;
  }
  return true;
}

// False on USB errors, a missing lock leaves m_frequency zero
bool Sc2TunerInput::tune(uint32_t frequency) {
  WLOG_INFO("tuner", "Tuning Frequency: " << frequency);
  m_frequency = 0;
  {
    std::lock_guard<std::mutex> lock(m_ensembleMutex);
    ++m_generation;
    m_dataQueue.clear();
    reset();
    m_ensembleFrequency = frequency;
  }
  {
    std::lock_guard<std::mutex> lock(m_requestMutex);
    m_selection = Selection{};
  }

  Bytes reply;
  const uint32_t khz = frequency / 1000;
  if (!command({0x48, 0, uint8_t(khz), uint8_t(khz >> 8), uint8_t(khz >> 16),
                uint8_t(khz >> 24)},
               reply))
    return false;

  if (reply.size() >= 2 && reply[1] == 1)
    m_frequency = frequency;
  return true;
}

bool Sc2TunerInput::readStatus(Status &status) {
  Bytes reply;
  if (!command({0x46, 0, 0, m_sequence++}, reply))
    return false;
  if (reply.size() < 14) {
    WLOG_ERROR("tuner", "Short status reply");
    return false;
  }
  status.mscBytes = reply[2] | reply[3] << 8;
  status.ficBytes = reply[4] | reply[5] << 8;
  status.errorRate = reply[8] | reply[9] << 8;
  return true;
}

bool Sc2TunerInput::readMsc(uint16_t waiting, Bytes &data) {
  const uint16_t length = std::min(waiting, MSC_MAX);
  if (!command({0x40, 0, uint8_t(length), uint8_t(length >> 8)}, data))
    return false;
  data.erase(data.begin(), data.begin() + std::min<size_t>(4, data.size()));
  return true;
}

bool Sc2TunerInput::startStream(const Selection &selection) {
  // Discard data of a previous selection
  Status status;
  Bytes discard;
  if (!readStatus(status) ||
      (status.mscBytes && !readMsc(status.mscBytes, discard)))
    return false;

  const uint32_t f = m_frequency / 1000;
  WLOG_INFO("tuner", "Starting subchannel " << +selection.subchanId << " with "
                                            << selection.kbit << " kbit/s");
  if (!command({0x49, 0, uint8_t(f), uint8_t(f >> 8), uint8_t(f >> 16),
                uint8_t(f >> 24), uint8_t(selection.kbit),
                uint8_t(selection.kbit >> 8), selection.subchanId, 1}))
    return false;

  // Set first so a failed reply still leads to a stop
  m_streaming = true;
  m_streamSubchanId = selection.subchanId;
  return command({0x43, 0, 0, 1});
}

bool Sc2TunerInput::stopStream() {
  if (!m_streaming)
    return true;
  WLOG_DEBUG("tuner", "Stopping stream");
  m_streaming = false;
  return command({0x43, 0, 0, 0});
}

void Sc2TunerInput::queueData(uint8_t subchanId, Bytes data) {
  m_dataQueue.push(Data{m_generation, subchanId, std::move(data)});
}

bool Sc2TunerInput::readData() {
  Status status;
  if (!readStatus(status))
    return false;

  if (status.ficBytes >= FIC_BLOCK) {
    Bytes data;
    if (!command({0x44, 0, uint8_t(FIC_BLOCK), uint8_t(FIC_BLOCK >> 8)}, data))
      return false;
    if (data.size() == 4u + FIC_BLOCK) {
      data.erase(data.begin(), data.begin() + 4);
      queueData(SUBCHANNEL_FIC, std::move(data));
    }
  }

  if (status.mscBytes) {
    Bytes data;
    if (!readMsc(status.mscBytes, data))
      return false;
    if (m_streaming && !data.empty())
      queueData(m_streamSubchanId, std::move(data));
  }
  return true;
}

void Sc2TunerInput::usbThread() {
  bool ok = setup();
  if (ok) {
    m_initialized = true;
    WLOG_INFO("tuner", "Initialized");
  }

  uint32_t frequency = 0;
  auto retry = std::chrono::steady_clock::now();
  while (ok && m_running) {
    bool tuneRequested, stopRequested;
    Selection selection;
    {
      std::lock_guard<std::mutex> lock(m_requestMutex);
      tuneRequested = m_tuneRequested;
      stopRequested = m_stopRequested;
      m_tuneRequested = m_stopRequested = false;
      if (tuneRequested)
        frequency = m_requestedFrequency;
      selection = m_selection;
    }

    if (stopRequested)
      ok = stopStream();

    if (tuneRequested || (frequency && !m_frequency &&
                          std::chrono::steady_clock::now() >= retry)) {
      ok = ok && stopStream() && tune(frequency);
      if (ok && !m_frequency) {
        WLOG_WARNING("tuner", "No lock on " << frequency << " - retrying");
        retry = std::chrono::steady_clock::now() + TUNE_RETRY;
      }
      continue;
    }

    if (ok && m_frequency) {
      if (!m_streaming && !stopRequested && selection.valid)
        ok = startStream(selection);
      ok = ok && readData();
    }

    std::this_thread::sleep_for(POLL_INTERVAL);
  }

  // Also tried after errors, without a stop the device resets
  stopStream();
  if (!ok)
    m_failed = true;
}

void Sc2TunerInput::dataThread() {
  while (m_running) {
    Data data;
    if (!m_dataQueue.tryPop(data, std::chrono::milliseconds(100)))
      continue;
    std::lock_guard<std::mutex> lock(m_ensembleMutex);
    if (data.generation == m_generation)
      dataInput(data.bytes, data.subchanId);
  }
}

void Sc2TunerInput::ensembleCollectFinished() {
  WLOG_INFO("tuner", "Ensemble collect finished");

  std::lock_guard<std::mutex> lock(m_requestMutex);
  if (!m_service || m_tuneRequested || m_selection.valid)
    return;

  for (const auto &service : getDabServices()) {
    if (service->getServiceId() != m_service->getServiceId())
      continue;
    for (const auto &component : service->getServiceComponents()) {
      if (!component->isPrimary())
        continue;
      m_service->setLinkDabService(service);
      m_service->decodeAudio(true);
      m_selection.subchanId = component->getSubChannelId();
      m_selection.kbit = component->getSubchannelBitrate();
      m_selection.valid = true;
      return;
    }
  }
  WLOG_WARNING("tuner", "Service not found in ensemble");
}
