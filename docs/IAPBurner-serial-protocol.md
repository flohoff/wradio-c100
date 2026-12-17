# IAPBurner serial (UART) upgrade protocol

Source: `IAPBurner.exe` from `MVAssistant_V3.5.2.zip` (`minitools/`), static
analysis with Ghidra 11.2.1 headless. Never run. Stripped PE32, Qt, MinGW.
Decompiler output and scripts: `IAPBurner-ghidra/` (local, not in repo).

Confidence: read from decompiled code, never seen on a wire. (inf) = inference.
Reply byte 1, 2 and the reply checksum are unknown.

## Serial port settings

* QSerialPort, opened ReadWrite
* Baud list in the UI: **115200, 256000, 512000, 1000000, 2000000**, the combo
  starts at index 0 = **115200**. Baud is `toInt()` of the combo text, applied with
  `setBaudRate(baud, AllDirections)`
* **8 data bits, no parity, 1 stop bit, no flow control** (set explicitly in
  `FUN_004085b0`)
* The port list is scanned at start by trying to open each port (`FUN_004085b0`)

## Frames

Host to chip (and chip to host, same layout (inf)):

```
idx 0   1   2   3     4   5    6 ..   n-1
    A5  5A  12  CMD   LL  HH   payload CS
```

* LL HH = total frame length in bytes, little endian (0x10 0x00 for the 16 byte frames)
* CS = (-(sum of all bytes before it)) & 0xFF, so the whole frame sums to 0 mod 256
* Replies start with byte 0 = **0x55**. Byte 3 is the reply command. Bytes 1, 2, 4, 5
  were not checked by the code I read (inf: same layout as the host)

## Dialogue (serial_Read, `FUN_0040c0c0`)

Reply bytes are matched as hex text. The reply command (byte 3) picks the answer:

| Step | Chip says | Host sends |
|---|---|---|
| 1 sync | host writes a single **0xAA** (`Uart_DataSend`) | |
| 2 | first reply byte **0x55**: log "chip reset OK..." | |
| 3 | byte 3 = **0x10** | frame `A5 5A 12 11 10 00 01 00 00 00 00 00 00 00 00 CS` |
| 4 | byte 3 = **0x20**, bytes 6..9 = `new_state`, bytes 10..13 = `new_errnum` | frame `A5 5A 12 21 10 00 00 00 00 00 00 00 00 00 00 CS`, then act on the state |
| 5 | byte 3 = **0x50**: data request | frame `A5 5A 12 51` + length + payload + CS (below) |

Step 3 logs the debug string `123456`.

### State codes (`new_state`, 8 hex chars, bytes 6..9)

* `05000000`: log "Not need Upgrade", counted as success
* `00000000`, `06000000`, `02000000`: log "Flashboot Upgrade", continue
* `01000000`, `07000000`, `11000000` (and `00000000` in a second test): the
  failure branch, "CDC Upgrade Result----->[Fail]", message built from the
  state, errnum and one more field
* Exact meaning of each code is unknown. The decompiled nesting is ambiguous,
  the grouping above is a reading, not proven

### Data phase (step 5)

The chip pulls the image, the host only answers:

1. Reply bytes 6..9 = **32 bit offset** (as hex text, most significant byte
   first), bytes 10..11 = **16 bit length** (inf: the code combines two byte
   values into `hi<<8 | lo`, which byte is hi was not pinned down)
2. Host cuts `image[offset .. offset+length]` (`QByteArray::mid`)
3. Host sends:

   ```
   A5 5A 12 51  (len+7)_lo (len+7)_hi  <len payload bytes>  CS
   ```
   Total frame = len + 7, CS at index len + 6, same checksum rule
4. A counter increments per request, progress = counter * K / image size
   (constants from float globals, not decoded)
5. The loop ends with state replies (`05000000` and so on) and
   "CDC Upgrade Result----->[Success]"

The image is the loaded `.MVA` (`DAT_0156a4f0`). Which part of the MVA the
offsets index (whole file or code section), and the cutting of Code, Const
and Config blocks, is not decoded here. IAPBurner logs `Code_Upgrade_Data.bin`
etc. only as debug dumps.

## Function map

From the Qt moc method list matched to the moc dispatch (`FUN_00417fd0`).

| Qt slot | Address | Does |
|---|---|---|
| on_pushButton_start_clicked | 004110b0 | start, UART or HID branch |
| on_OpenSerialButton_clicked | 00404270 | open/close port, setPortName and setBaudRate |
| DataSend | 004021c0 | write the global send buffer |
| Uart_DataSend | 004021f0 | send buffer with byte 0 = 0xAA |
| serial_Read | 0040c0c0 | all of the dialogue above |
| serial setup | 004085b0 | port scan, baud list, 8N1 |
| Format_256Bytes_Command | 00405460 | 256 byte HID command, tag `cxxx` |
| Open_HID_Device / open_device | 00402c70 / 00402bb0 | HID find / open |
| send_MVA | 004096e0 | HID upgrade state machine |

QSerialPort calls recognised: `FUN_00ba5220` setPortName, `FUN_00ba5480`
setBaudRate, `FUN_00ba55e0` setDataBits, `FUN_00ba5690` setParity,
`FUN_00ba5740` setStopBits, `FUN_00ba57f0` setFlowControl.

## HID path (not the UART)

* HID usage page **0xFF00**, usage **0x55AA** "SDK USB", **0xAA55** "BOOT USB"
* 256 byte command, template ASCII `cxxx` then fields: 0x08 code length,
  0x0c/0x10 file info, 0x14 flag (0x55 or 0xFF), 0x1c = 0x6E, 0x30 code CRC,
  0x34/0x35/0x36 = 2/4/5 if options, 0x38/0x39/0x3a = 1/6/0
* `cxxx` is also the tag in the SDK boot block (`cmd_cxxx ACK`)

## What it means for the D2

* Wire format is simple enough to test with a plain 3.3 V adapter: 115200 8N1,
  send `AA`, expect a first byte `55`
* This talks to the application or flash-boot stage, not the ROM. A D2 stuck at
  the `biu` banner may never listen
* Safe first test (no flash write): `AA`, then the step 3 frame, read the answer.
  The data phase only starts if the chip requests data, and the host never
  writes flash by itself
* Needs RX wired (pin 8, A0 candidate) and the user's go-ahead before sending

## Open

* Reply bytes 1, 2, 4, 5 and whether the chip checksums host frames
* State code table, errnum table
* Whether `AA` repeats on a timer and at what interval
* How the MVA is cut into Code, Const, Config for the offsets
* Same decode for the HID path (`FUN_004096e0`), likely the same frame engine
