#include <chrono>
#include <cstdlib>
#include <getopt.h>
#include <iostream>
#include <memory>
#include <string.h>
#include <string>
#include <sys/un.h>
#include <thread>
#include <utility>
#include <vector>

#include "output/ntripserver.h"
#include "output/unixsocketsink.h"
#include "rtcm/rtcmconsumer.h"
#include "service/dabpacketdataservice.h"
#include "tuner/raontunerinput.h"
#include "usb/usb.hpp"

static void usage(std::ostream &os, const char *name) {
  os << "Usage: " << name << " [options]\n"
     << "  -s, --server <address>  NTRIP server address (default 127.0.0.1)\n"
     << "  -p, --port <port>       NTRIP server port (default 2101)\n"
     << "  -m, --mount <mount>     NTRIP mountpoint (default ZZ-DAB-SSRZ)\n"
     << "  -u, --unix <path>       Send to unix socket instead of NTRIP\n"
     << "  -h, --help              Show this help\n";
}

int main(int argc, char *argv[]) {
  std::string server{"127.0.0.1"};
  std::string port{"2101"};
  std::string mount{"ZZ-DAB-SSRZ"};

  std::string unixPath;
  bool ntripOption = false;

  const struct option options[] = {{"server", required_argument, nullptr, 's'},
                                   {"port", required_argument, nullptr, 'p'},
                                   {"mount", required_argument, nullptr, 'm'},
                                   {"unix", required_argument, nullptr, 'u'},
                                   {"help", no_argument, nullptr, 'h'},
                                   {nullptr, 0, nullptr, 0}};
  int opt;
  while ((opt = getopt_long(argc, argv, "s:p:m:u:h", options, nullptr)) != -1) {
    switch (opt) {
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
    case 'u':
      unixPath = optarg;
      if (unixPath.empty() ||
          unixPath.size() >= sizeof(sockaddr_un::sun_path)) {
        std::cerr << "Invalid unix socket path" << std::endl;
        return EXIT_FAILURE;
      }
      break;
    case 'h':
      usage(std::cout, argv[0]);
      return 0;
    default:
      usage(std::cerr, argv[0]);
      return EXIT_FAILURE;
    }
  }

  if (!unixPath.empty() && ntripOption) {
    std::cerr << "--unix can't be combined with NTRIP options" << std::endl;
    return EXIT_FAILURE;
  }

  if (optind < argc) {
    usage(std::cerr, argv[0]);
    return EXIT_FAILURE;
  }

  USB usb;
  std::shared_ptr<USB::Device> usbdev;

  bool retry = false;
  while (usbdev == nullptr) {
    try {
      usbdev = usb.device_by_vendprod(0x16c0, 0x05dc);

      // Keep waiting if it vanishes while retrying, e.g. replug
      if (usbdev == nullptr && !retry) {
        std::cerr << "Unable to find usb device" << std::endl;
        exit(-1);
      }
    } catch (const std::runtime_error &e) {
      std::cerr << e.what() << " - retrying" << std::endl;
      retry = true;
    }

    if (usbdev == nullptr)
      std::this_thread::sleep_for(std::chrono::seconds(5));
  }

  RaonTunerInput tuner(usbdev);
  while (!tuner.isInitialized()) {
    tuner.initialize();
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
  }

  std::unique_ptr<RtcmSink> sink;
  if (unixPath.empty())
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

  tuner.startService(jdab);

  // tuner.startServiceScan();

  while (42)
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
}
