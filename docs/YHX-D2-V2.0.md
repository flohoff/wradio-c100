YHX D2-V2.0
===========

Dual wRadio C100, single antenna, different bridge chip. Probed 2026-12-17.
Tuning not working yet. Probe sources were temporary (libusb, no repo code).

## USB

| | `05dc` (as received) | `27d8` (after sweep) |
|---|---|---|
| ID | `16c0:05dc` | `16c0:27d8` |
| bcdDevice | 1.00 | 1.00 |
| Strings | `wradio` / `DAB USB Dongle` / `01234567890` | same |
| Interface | vendor class, 1 interface | same |
| OUT endpoint | `0x03` bulk | `0x03` |
| IN endpoint | `0x82` bulk | `0x82` |

* SC2 uses OUT `0x02`, so `sc2tunerinput.cpp` does not work as is
* udev rule needs the PID, `27d8` needs its own line

## Protocol (as received)

Same framing as the SC2: request opcode, reply opcode + `0x80`.

| Request | Reply | Meaning |
|---|---|---|
| `00 00 00 00` | `80 "DAB"` | ID |
| `02 00 00 00` | `82 "D2 "` | variant (SC2: `C2D`) |
| `01 00 00 00` | `81 03` | version (SC2: `0x18`) |
| `43 00 00 00` | `c3 00` | stop |
| `10 00 00 01` | `90 00` | init |
| `46 00 00 <seq>` | `c6 00 00 00` | status, 4 bytes only |
| `44 00 80 01` | `c4 00 80 01` + 384 zeros | FIC, always empty |
| `49 00 <kHz:4> <kbit:2> <subch> 01` | `c9 00` | accepted, no effect |
| `43 00 00 01` | `c3 00` | accepted, no effect |

Other opcodes answering with zero payload:

`03`=`05`, `04`=`01`, `05`=`01`, `0d`=`00 00`, `0f`=`00 00`,
`11` 7 zero bytes, `12`=`01 01`+5 zero, `13`=`01 01`+10 zero,
`20`-`23`,`27`,`2a`-`2d` 4 zero bytes, `24`,`25` 3 zero bytes.

## Tuning

* `59` and `48` (5C, 178352 kHz): accepted, never answered (10s)
* Same with antenna connected
* Same with byte 1 = 0/1/2 as tuner number
* Status stays `c6 00 00 00`, FIC stays zero, 150 polls at 20ms
* No watchdog reset seen while "streaming" (SC2: 1.4s)
* Replies to slow opcodes can arrive late, drain before the next request

## Byte 1 sweep (as received)

Opcodes `03 04 05 0d 0f 11 12 13`, byte 1 = 0..255, one request at a time.

* `03`, `04`, `0f`: index ignored
* `0d`: `00 03` when index low 2 bits are `11`, else `00 00`
* `05`: arbitrary values (`02`, `44`), no table seen
* `11`: zeros up to index `0xeb`
* At `11 0xec` the endpoint stalled, device gone from the bus

## State after the sweep

Device came back as `16c0:27d8`, also after replug. Not a DFU/bootloader
interface (same strings and endpoints). Persistent.
Probably some request of the sweep or the earlier `10`/`59` variants changed it.
Not pinned down.

Earlier drop: `10 01 00 01` and `59` with non-zero args stalled the
endpoint (`-9`), device vanished and returned as `05dc`.

| Opcode | `27d8` | `05dc` |
|---|---|---|
| `00` | `DAB` | `DAB` |
| `01` | `00` | `03` |
| `02` | `DD` `00` | `D2 ` |
| `03` | `01` | `05` |
| `04`, `05` | `01` | `01` |
| `0b` | 50 zero bytes | none |
| `0d` | `00 00` | `00 00` |
| `0e` | `00` | none |
| `0f`, `11`-`13`, `20`-`2d` | none | answered |
| `43`, `44`, `46` | none | answered |

Scan range `0x00`-`0x5f`, zero payload, 1.5s timeout. Opcodes above `0x5f`
not tried (could be erase/write).

## Outcome

* After the `0b`/`0e` reads and an unplug, the device did not enumerate again
* No kernel log entry at all for it (no enumeration attempt, no error)
* Unclear if dead or a contact/power problem, not tried on other port/cable
* The `0b`/`0e` argument probes were never run

## UART (header: VDD? SWDIO SWCLK GND TX, 115200 8N1)

* Board: MV Silicon chip + 2x wRadio C100 (20240613), one antenna connector
* Working firmware log (`uart-tx-boot-115200.log`, local, not in repo):
  `biu`, `e 1, ff ff ff ff`, `biu biu`, `AudioDAC0_PowerOn OK!`,
  `waiting for usb`, `version: 3`, `Nov  1 2024 19:42:12`, `dab reset`,
  `check ok` + `ok 1`, `check ok` + `ok 2`
* `version: 3` matches opcode `01` reply `03`
* After the failure (no USB, no LED) TX shows only the first part, twice:
  `biu`, `e 1, ff ff ff ff`, `biu biu`, then restart before `AudioDAC0_PowerOn`
* Chip alive, boot loop before the application stage; cause not known
  (flash image, brownout or watchdog)
* TX read 0.0 V on the Bus Pirate between boots
* Bus Pirate resets during my remote commands, do not drive it remotely

## Chip and documentation

* Bridge chip: MV Silicon BP1048B2 (LQFP48, 16 Mbit flash inside), core is an Andes
  NDS32 (V3 ISA, D1088), not RISC-V
* Datasheet and English copy: `BP1048B2datasheet_V2.1.pdf` (vendor PDF, not in repo),
  `BP1048B2-datasheet-V2.1-EN.md`, `BP1048B2-pinout.txt` (local, not in repo)
* TX pad goes to pin 9 (GPIO_A1, UART0). Pin 8 (GPIO_A0) is the RX candidate
* SWCLK / SWDIO pads should reach pins 38 / 39 (GPIO_B0 / B1, SW_CLK / SW_D),
  tracing in progress. These pins are shared with LINEIN4 and ADC
* Debug port is Andes 2-wire SDP, not IEEE 1149.7 cJTAG. `ice/openocd.cfg.v5`
  is for RISC-V (IDCODE 0x1000563D), the chip is probably target type v3
* ICEman: `interface/aice_sdp.cfg`, `ftdi_two_wire_mode`, AndeSight starts it
  with `-A -N reset-hold-script.tpl -H` (reset and hold)
* Boot stage prints on a UART pin chosen in flash (SDK `flash_boot.h`, option
  `BOOT_UART_TX_A1` = pin 9). `biu` is probably that stage, not the ROM
* GPIO are floating inputs after power-on reset, so 0 V on TX proves nothing

## Recovery routes (from the SDK manual, see `BP10-upgrade-methods-EN.md` (local, not in repo))

* PC-Uart handshake: Flash Burner Lite dongle plugged into the board USB port,
  tool MVAssistant. The USB lines are used as UART, probably GPIO_A18/A19
  (pins 26/27, USB_DM/DP = UART1 RXD/TXD). Protocol not documented
* Dual bank: ROM boot checks the CRC of the code at 0x0. If bad it searches flash
  for an MVA package (Bank B, suggested 0x100000) and copies it over
* Both need an MVA image for the D2. We have none, no flash dump
* Possible key encryption (error 11, key mismatch)
* Not tried: any of this. Corrects an earlier note, a UART loader does exist
* PC-Uart handshake protocol is not in the SDK (checked sources, manuals, boot
  block strings, `b1_download` tool), see `BP10-upgrade-methods-EN.md` (local, not in repo)
* SDK boot block (64 KB, USB/SD/U-disk upgrader with USB PC-tool commands
  `chiperas`, `upinfo`, `bootdat`, `codedata`, `constdat`, `cnfgdat`) has no UART
  strings. Handshake is probably in the mask ROM / dongle / MVAssistant
* Sources for it: MVAssistant + V1.3 upgrade guide from MVSilicon, a sniffed
  dongle upgrade (D+/D- lines), or the ROM read via SDP

## MVAssistant V3.5.2 (found by user, `MVAssistant_V3.5.2.zip`, vendor download, not in repo)

* Contains `MVAssistant_V3.5.2.exe` plus `minitools/IAPBurner.exe`,
  `MvTools_FirewareUpgrader_v0.0.7.exe`, `ParameterUpgrader.exe`. Read by strings
  only, never run
* The exe embeds the official manual V1.6 (68 pages). Saved as
  `MVAssistant-manual-V1.6-embedded.pdf` (vendor PDF, not in repo), summary in
  `MVAssistant-manual-V1.6-summary-EN.md`
* Upgrade dongle (升级狗, DIP switch left = BP10XX/BP15XX/U1XX) plugs into the
  target board interface and can power it. The PC tool only talks to the dongle
  over USB HID. The dongle-to-chip handshake is not in the PC tools
* Programmer error codes E-13..E-15, E-20 show a ROM handshake plus a RAM-loaded
  flash driver. Wires and bytes not documented
* `PC_Tools` / IAPBurner upgrades over the chip own USB (HID or CDC), needs the
  target to enumerate. The D2 does not, so it cannot be used as is
* IAPBurner also has a serial port path (baud list 115200..2000000, default 115200, 8N1). Function names suggest the
  same 256 byte command frames as over HID (`Format_256Bytes_Command`, `Uart_DataSend`,
  `serial_Read`). This matches the SDK boot block command set (`chiperas`, `bootdat`,
  `codedata`, ...). Bytes and trigger timing unread. Plan: plain 3.3 V USB-UART adapter,
  D2 TX (pin 9, A1) to adapter RX, adapter TX to the RX candidate (pin 8, A0), common GND,
  115200 8N1 (the boot UART baud seen in the log)
* Ghidra analysis of the UART path: see `IAPBurner-serial-protocol.md`.
  Sync byte 0xAA (expect 0x55), then frames `A5 5A 12 CMD LL HH payload CS` (CS = -sum, LL HH = length).
  115200 8N1. Chip pulls the image with cmd 0x50, host answers 0x51. Details in that doc
* Chip type map: `0xB200` = BP10_16M
* Encryption: a chip with KEY1/KEY2 only runs code encrypted with the same key.
  A wrong key downloads fine but the chip does not run. We do not know if the
  vendor encrypted the D2
* Still missing: the D2 firmware image (MVA/MVAX) and the dongle-to-chip wiring

## Open

* Boot loop cause and recovery (SWD/cJTAG failed, UART RX pad unknown)
* Which request switched the PID/mode, and how to switch back
* Maintenance mode: `0b` (50 byte block) maybe memory/flash read, `0e`
* Real init/tune sequence, probably only visible in a vendor app capture
* Firmware image for the D2 (vendor), handshake protocol of the upgrade dongle
* Whether IAPBurner serial mode works with a plain UART adapter, and on which pins
* Whether the D2 chip is key-encrypted
* Do not sweep unknown opcodes blindly, it cost the device its state
