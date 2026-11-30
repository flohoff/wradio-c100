#ifndef SC2TUNERINPUT_H
#define SC2TUNERINPUT_H

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "common/concurrent_queue.h"
#include "ensemble/dabensemble.h"
#include "tuner/dabusbtunerinput.h"
#include "usb/usb.hpp"

// YHX SC2 V1.0, protocol see README. Only one of its radios is usable.
class Sc2TunerInput final : public DabUsbTunerInput, DabEnsemble {

public:
  explicit Sc2TunerInput(std::shared_ptr<USB::Device> usbDevice);
  ~Sc2TunerInput() override;

  Sc2TunerInput(const Sc2TunerInput &) = delete;
  Sc2TunerInput &operator=(const Sc2TunerInput &) = delete;

  void initialize() override {}
  bool isInitialized() const override { return m_initialized; }
  bool hasFailed() const override { return m_failed; }
  int getCurrentTunedFrequency() const override { return m_frequency; }
  const DabEnsemble &getEnsemble() const override { return *this; }
  int getMaximumConcurrentSubChannels() const override { return 1; }
  std::string getDeviceName() const override { return "YHX SC2"; }

  void tuneFrequency(int frequencyKHz) override;
  void addMscCallback(CallbackFunction, uint8_t) override {}
  void addFicCallback(CallbackFunction) override {}

  void startService(std::shared_ptr<JDabService> serviceLink) override;
  void stopService(const DabService &service) override;
  void stopAllRunningServices() override;
  void startServiceScan() override;
  void stopServiceScan() override {}

private:
  using Bytes = std::vector<uint8_t>;

  struct Data {
    unsigned generation;
    uint8_t subchanId;
    Bytes bytes;
  };

  struct Status {
    uint16_t mscBytes;
    uint16_t ficBytes;
    uint16_t errorRate;
  };

  struct Selection {
    bool valid{false};
    uint8_t subchanId{0};
    uint16_t kbit{0};
  };

  // Everything below runs on the USB thread unless noted
  void usbThread();
  void dataThread();

  bool command(const Bytes &request, Bytes &reply);
  bool command(const Bytes &request);
  bool setup();
  // In Hz as the library passes it, the device takes kHz
  bool tune(uint32_t frequency);
  bool startStream(const Selection &selection);
  bool stopStream();
  bool readStatus(Status &status);
  bool readData();
  bool readMsc(uint16_t waiting, Bytes &data);
  void queueData(uint8_t subchanId, Bytes data);

  // Runs on the FIC parser thread
  void ensembleCollectFinished();

  std::shared_ptr<USB::Device> m_usbDevice;
  std::shared_ptr<std::function<void()>> m_ensembleFinishedCb;

  std::atomic<bool> m_running{true};
  std::atomic<bool> m_initialized{false};
  std::atomic<bool> m_failed{false};
  std::atomic<uint32_t> m_frequency{0};

  // Guards the requests of the application and the selection
  std::mutex m_requestMutex;
  std::shared_ptr<JDabService> m_service;
  uint32_t m_requestedFrequency{0};
  bool m_tuneRequested{false};
  bool m_stopRequested{false};
  Selection m_selection;

  // Keeps the ensemble reset apart from the data input
  std::mutex m_ensembleMutex;
  std::atomic<unsigned> m_generation{0};
  ConcurrentQueue<Data> m_dataQueue;

  bool m_streaming{false};
  uint8_t m_streamSubchanId{0};
  uint8_t m_sequence{0};

  std::thread m_usbThread;
  std::thread m_dataThread;
};

#endif // SC2TUNERINPUT_H
