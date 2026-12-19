
This repository contains code for the wRadio C100 DAB USB Radios 
being sold cheap on Amazon, Ebay etc as "Android Only".

It implements most of the DAB(+) Stack as a library for DAB(+) applications.

* `lib/` - the library `libwradio`
    * `usb/`, `tuner/` - USB access, receiver discovery and drivers
    * `fic/`, `ensemble/`, `service/` - FIC decoding and service information
    * `msc/` - service components, `packet/` data and `audio/`
    * `userapp/` - PAD, MOT, slideshow, dynamic label
    * `common/` - shared helpers
* `apps/sapos/` - the application `wradio-sapos`, receiving the "PPP-RTK-AdV"
  Packet Data Stream containing SSRZ correction data
    * `rtcm/` - RTCM framing
    * `output/` - NTRIP and unix socket output
* `tests/` - unit tests

For an own application add it below `apps/`, link against `wradio` and pass a
`DabPacketDataService` to the tuner, see `apps/sapos/wradio-sapos.cpp`.
Include library headers relative to `lib/`, e.g. `tuner/receivers.h`.

`wradio::findReceivers()` returns the connected receivers (single wRadio C100 or
YHX SC2) with their number of radios, `openRadio()` returns the tuner:

    auto receivers = wradio::findReceivers();
    auto tuner = receivers.at(0).openRadio();
    tuner->startService(service);

Destroy the tuner before exit to stop the receiver.
Frequencies are passed in Hz, despite parameter names.

If you run `wradio-sapos` it will initialize a supported receiver,
tune to the "Bundesmux" on Channel 5C and starts to decode the Data Packet
only Subchannel 32.

It will apply FEC (Forward Error Correction) on packets received, and pass
on the RTCM frames to a unix socket or an NTRIP Caster.

The output is set by command line, the rest is hardcoded.

    ./wradio-sapos --ntrip [-s address] [-p port] [-m mount]
    ./wradio-sapos -d 1 --ntrip [-s address] [-p port] [-m mount]
    ./wradio-sapos [-u /path/to/socket]
    ./wradio-sapos -d 1 -u /path/to/socket

`-d` selects the receiver by number (default 0) or USB `bus/address`, as
logged on start.

Without `--ntrip` raw RTCM frames go to a listening unix stream socket, default
`/run/user/$UID/sapos-dab`, in a systemd service with `RuntimeDirectory=`
`$RUNTIME_DIRECTORY/sapos-dab`.

Fixed settings and NTRIP defaults:

    * Channel 5c (178.352MHz)
    * Ensemble 0x10bc
    * Service ID 0xe0d210bc (PPP-RTK-AdV)
    * NTRIP Caster on Localhost Port 2101 (with `--ntrip`)
    * Mountpoint ZZ-DAB-SSRZ

The origin of this code is https://github.com/hradio/omri-usb.git which is 
the original Code of the IRT (Institut für Radiotechnik) and written
by Fabian Sattler. The original code is the bases for the OMRI-USB
default DAB(+) Layer in Android used a lot in Android based Car Stereos.

The cheap DAB(+) receivers sold which are supported here are based on
the wRadio C100 chipsets. I could not find the Vendor nor the Chipset
on the Internet, but from debugging in an Android Emulator i found
initialisation sequences which let me to find the OMRI-USB codebase.

I simply removed all JAVA JNI callback stuff and glued my own simple USB::Device
class into the Receiver Code.

YHX SC2 V1.0
------------

Dual WRadio C100 receiver (PCB marking). Supported with **one radio** only.

* USB ID `16c0:05dc`, same as the single receiver
* A controller handles the chips, the single receiver speaks this protocol too
* Requests to endpoint `0x02`, replies from `0x82`, starting with opcode + `0x80`
* Values are little endian, meanings are reverse engineered

| Request | Meaning |
|---|---|
| `00 00 00 00` | ID, replies `DAB` |
| `02 00 00 00` | variant, `C2D` (single: `C2W`) |
| `01 00 00 00` | version? |
| `10 00 00 01`, `59 00 00 00` | init/reset |
| `48 00 <kHz:4>` | tune |
| `49 00 <kHz:4> <kbit/s:2> <subch> 01` | select subchannel |
| `43 00 00 01` | start streaming |
| `43 00 00 00` | stop streaming |
| `46 00 00 <seq>` | status |
| `44 00 80 01` | read 384 bytes FIC |
| `40 00 <len:2>` | read subchannel data |
| `50 00 <kHz:4> <kbit/s:2> <subch> 00` | second subchannel, same frequency |
| `45 00 <len:2>` | read second subchannel |
| `21 00 00 02 <reg> <val>` | register write, acknowledged with `a1` |
| `22 00 01 00 <reg>` | register read, always 0 on the SC2 |
| `20 00 00 <0/1>` | SPI chip select, replies `a0`, tune, status and reads ignore it |

Status reply bytes: 2-3 subchannel bytes waiting, 4-5 FIC bytes waiting,
6-7 second subchannel bytes waiting, 8-9 error rate? (2000 without lock).

* Second receiver: unknown how to use, data only comes from one antenna,
  status bytes 12-13 react to the other (no diversity)

### Resets

* While streaming, a USB reset follows about 1.4s after the last request
* Looks like a watchdog on requests, not a data overrun
* Send stop `43 00 00 00` before exit, also on signals and errors
* `59` and retuning `48` do not stop streaming
* Sometimes no FIC arrives after a tune, seen after an earlier run, a USB
  reset cleared it
* No reset seen after init, tune only or stop
* A tune right after an unstopped run stalled the endpoint, wait for the reset
* After stop, status may still report subchannel data, discard it

### Read timing

| Observed | Result |
|---|---|
| Status polls only for 12s, no reads | no reset |
| 1s pause while streaming | no reset, FIC lost |

* Never leave 1.4s without a request
* FIC arrives as 384 bytes every 96ms, read it when status reports it
* Vendor app polls status every few ms
* Buffer sizes and the longest safe read delay are not measured

You will need

    apt-get install libusb-1.0.0-dev cmake build-essentials
    cmake .
    make

The application is built as `./wradio-sapos`.

Run the unit tests with

    make test


Debian package
--------------

    gbp buildpackage -us -uc

Results are in `../build-area`. Package `wradio-sapos` includes the udev rule.


Service
-------

The package has a system service, user `sapos-dab` (group `plugdev`), not
enabled:

    sudo editor /etc/default/wradio-sapos    # options
    sudo systemctl enable --now wradio-sapos
    journalctl -u wradio-sapos -f

* Socket: `/run/sapos-dab/sapos-dab`, the default of the `zz-ssr` service.
* Restarted 5s after any exit, without limit.
* Replug the dongle after installing, so the udev rule applies.


USB permissions (udev)
----------------------

Without a rule the device is root only ("Access denied"). Install

    echo 'SUBSYSTEM=="usb", ATTR{idVendor}=="16c0", ATTR{idProduct}=="05dc", MODE="0660", GROUP="plugdev", TAG+="uaccess"' \
      | sudo tee /etc/udev/rules.d/99-wradio-c100.rules
    sudo udevadm control --reload
    sudo udevadm trigger --subsystem-match=usb --attr-match=idVendor=16c0

The user must be in group `plugdev`. Replug the dongle if needed.


Logging
-------

The library is silent unless the application passes a `wradio::Logger`
(`common/logging.h`) to `wradio::setLogger()`. It must be thread safe.

`wradio-sapos` logs to stderr:

    -q              warnings and errors only
    -v              debug messages
    -t <component>  everything of a component, repeatable

FIB CRC errors are summed up every 10s, single ones show with `-t fic`.
After 5s of only bad FIBs the FIC memory is reset.

TODO
====

* Reconnect/Restart/die on USB Disconnect
* Reset on failed tuning/exzessive CRC errors
* fic/fib parsing may get out of sync and never finds sync
* Rare segfault in FEC code overwriting the Stack
* Reconnect NTRIP Caster
* Correctly parse NTRIP responses, support Authentication etc
* More settings configurable by command line
* Support for Audio Playback? Link libmpg123 or the like
* Support finding the service ID by name from command line

