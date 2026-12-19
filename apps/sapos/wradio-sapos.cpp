#include <chrono>
#include <csignal>
#include <cstdlib>
#include <getopt.h>
#include <iostream>
#include <memory>
#include <set>
#include <string.h>
#include <string>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

#include "common/logging.h"
#include "logging/stderrlogger.h"
#include "output/ntripserver.h"
#include "output/unixsocketsink.h"
#include "rtcm/rtcmconsumer.h"
#include "service/dabpacketdataservice.h"
#include "tuner/receivers.h"

static const std::set<std::string> logComponents{
    "app",     "ensemble",   "fic",   "msc",    "msc.audio",
    "msc.fec", "msc.packet", "ntrip", "rtcm",   "service",
    "socket",  "tuner",      "usb",   "userapp"};

// In the service's RuntimeDirectory=, else in the user's run dir.
static std::string defaultSocketPath() {
  const char *dirs = std::getenv("RUNTIME_DIRECTORY");
  if (dirs && *dirs) {
    std::string list = dirs; // colon separated
    return list.substr(0, list.find(':')) + "/sapos-dab";
  }
  return "/run/user/" + std::to_string(getuid()) + "/sapos-dab";
}

static volatile std::sig_atomic_t terminate = 0;

static void onSignal(int) { terminate = 1; }

// A second signal terminates immediately
static void catchSignals() {
  struct sigaction action{};
  action.sa_handler = onSignal;
  action.sa_flags = SA_RESETHAND;
  sigaction(SIGINT, &action, nullptr);
  sigaction(SIGTERM, &action, nullptr);
}

// Opens the receiver given by number or location, nullptr if there is none
// or on termination
static std::unique_ptr<DabUsbTunerInput> openTuner(const std::string &device) {
  bool retry = false;
  while (!terminate) {
    try {
      const auto receivers = wradio::findReceivers();
      const wradio::Receiver *selected = nullptr;
      for (size_t i = 0; i < receivers.size(); i++) {
        const auto &receiver = receivers[i];
        WLOG_INFO("app", "Found " << i << ": " << receiver.name() << " at "
                                  << receiver.location()
                                  << ", radios: " << receiver.radioCount());
        if (device == std::to_string(i) || device == receiver.location())
          selected = &receiver;
      }
      if (selected)
        return selected->openRadio();

      // Keep waiting if it vanishes while retrying, e.g. replug
      if (!retry) {
        WLOG_ERROR("app", "Unable to find receiver " << device);
        return nullptr;
      }
    } catch (const std::runtime_error &e) {
      WLOG_WARNING("app", e.what() << " - retrying");
      retry = true;
    }

    for (int i = 0; i < 50 && !terminate; i++)
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return nullptr;
}

static void usage(std::ostream &os, const char *name) {
  os << "Usage: " << name << " [options]\n"
     << "  -n, --ntrip             Send to an NTRIP caster instead\n"
     << "  -s, --server <address>  NTRIP server address (default 127.0.0.1)\n"
     << "  -p, --port <port>       NTRIP server port (default 2101)\n"
     << "  -m, --mount <mount>     NTRIP mountpoint (default ZZ-DAB-SSRZ)\n"
     << "  -u, --unix <path>       Unix socket to send to, the default output\n"
     << "                          [" << defaultSocketPath() << "]\n"
     << "  -d, --device <id>       Receiver number or bus/address\n"
     << "  -q, --quiet             Log warnings and errors only\n"
     << "  -v, --verbose           Log debug messages\n"
     << "  -t, --trace <component> Log everything of a component, repeatable\n"
     << "  -h, --help              Show this help\n"
     << "Components:";
  for (const auto &component : logComponents)
    os << " " << component;
  os << "\n";
}

int main(int argc, char *argv[]) {
  std::string server{"127.0.0.1"};
  std::string port{"2101"};
  std::string mount{"ZZ-DAB-SSRZ"};

  std::string device{"0"};
  std::string unixPath;
  bool ntrip = false;
  bool ntripOption = false;
  wradio::LogLevel logLevel = wradio::LogLevel::Info;
  std::set<std::string> traceComponents;

  const struct option options[] = {{"ntrip", no_argument, nullptr, 'n'},
                                   {"server", required_argument, nullptr, 's'},
                                   {"port", required_argument, nullptr, 'p'},
                                   {"mount", required_argument, nullptr, 'm'},
                                   {"device", required_argument, nullptr, 'd'},
                                   {"unix", required_argument, nullptr, 'u'},
                                   {"quiet", no_argument, nullptr, 'q'},
                                   {"verbose", no_argument, nullptr, 'v'},
                                   {"trace", required_argument, nullptr, 't'},
                                   {"help", no_argument, nullptr, 'h'},
                                   {nullptr, 0, nullptr, 0}};
  int opt;
  while ((opt = getopt_long(argc, argv, "ns:p:m:d:u:qvt:h", options,
                            nullptr)) != -1) {
    switch (opt) {
    case 'n':
      ntrip = true;
      break;
    case 's':
      server = optarg;
      ntripOption = true;
      break;
    case 'p':
      port = optarg;
      ntripOption = true;
      break;
    case 'm':
      mount = optarg;
      ntripOption = true;
      break;
    case 'd':
      device = optarg;
      break;
    case 'u':
      unixPath = optarg;
      if (unixPath.empty() ||
          unixPath.size() >= sizeof(sockaddr_un::sun_path)) {
        std::cerr << "Invalid unix socket path" << std::endl;
        return EXIT_FAILURE;
      }
      break;
    case 'q':
      logLevel = wradio::LogLevel::Warning;
      break;
    case 'v':
      logLevel = wradio::LogLevel::Debug;
      break;
    case 't':
      if (!logComponents.count(optarg)) {
        std::cerr << "Unknown log component " << optarg << std::endl;
        return EXIT_FAILURE;
      }
      traceComponents.insert(optarg);
      break;
    case 'h':
      usage(std::cout, argv[0]);
      return 0;
    default:
      usage(std::cerr, argv[0]);
      return EXIT_FAILURE;
    }
  }

  if (!unixPath.empty() && (ntrip || ntripOption)) {
    std::cerr << "--unix can't be combined with NTRIP options" << std::endl;
    return EXIT_FAILURE;
  }

  if (ntripOption && !ntrip) {
    std::cerr << "NTRIP settings need --ntrip" << std::endl;
    return EXIT_FAILURE;
  }

  if (optind < argc) {
    usage(std::cerr, argv[0]);
    return EXIT_FAILURE;
  }

  if (!ntrip && unixPath.empty())
    unixPath = defaultSocketPath();

  wradio::setLogger(std::make_shared<StderrLogger>(logLevel, traceComponents));

  catchSignals();
  auto tuner = openTuner(device);
  if (!tuner)
    return terminate ? 0 : EXIT_FAILURE;

  while (!tuner->isInitialized() && !tuner->hasFailed() && !terminate) {
    tuner->initialize();
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
  }

  std::unique_ptr<RtcmSink> sink;
  if (ntrip)
    sink.reset(new ntripServer(server, port, "flo", "flo", mount));
  else
    sink.reset(new UnixSocketSink(unixPath));

  auto consumer = std::make_shared<RtcmConsumer>(std::move(sink));

  // Adv PPP RTK
  // Bundexmux Kanal 5C
  // Ensemble ID 0x10bc
  // Service ID 0xe0d210bc
  auto jdab = std::make_shared<DabPacketDataService>(
      178352000, 0xFF, 0x10bc, 0xe0d210bc,
      [consumer](std::shared_ptr<DabDataFrame> frame) {
        consumer->dataFrameInput(frame);
      });

  tuner->startService(jdab);

  // tuner->startServiceScan();

  while (!terminate && !tuner->hasFailed())
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

  const bool failed = tuner->hasFailed();
  if (failed)
    WLOG_ERROR("app", "Receiver failed");

  // Stops the receiver
  tuner.reset();
  return failed ? EXIT_FAILURE : 0;
}
