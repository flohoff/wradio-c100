
This repository contains code for the wRadio C100 DAB USB Radios 
being sold cheap on Amazon, Ebay etc as "Android Only".

It implements most of the DAB(+) Stack as a library for DAB(+) applications.

* `lib/` - the library `libwradio`
    * `usb/`, `tuner/` - USB access and receiver chip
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
Include library headers relative to `lib/`, e.g. `tuner/raontunerinput.h`.

If you run `wradio-sapos` it will initialize the wRadio USB DAB Receiver,
tune to the "Bundesmux" on Channel 5C and starts to decode the Data Packet
only Subchannel 32.

It will apply FEC (Forward Error Correction) on packets received, and pass
on the RTCM frames to a unix socket or an NTRIP Caster.

The output is set by command line, the rest is hardcoded.

    ./wradio-sapos --ntrip [-s address] [-p port] [-m mount]
    ./wradio-sapos [-u /path/to/socket]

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

