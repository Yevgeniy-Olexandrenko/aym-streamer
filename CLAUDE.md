# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this
repository.

## Rules

- Never commit to this repository (no `git commit`, `git push`, amend, merge, or rebase), even when
  a task seems finished. The user reviews every change and commits it themselves, so leave all
  changes uncommitted in the working tree. The same rule holds in psg-tools.
- Before a commit, the user runs the `prepare-commit` skill (`.claude/skills/prepare-commit/`).

## What this is

AYM Streamer is a USB device that plays a real AY-3-8910 / AY-3-8912 / YM2149F / AY8930 sound chip
(PSG). A PC streams register writes to it over a serial port, the firmware writes them to the chip,
and the chip's analog output goes to a stereo jack. The PC side is **psg-tools** (see below).

- `firmware/`: the current firmware (Arduino sketch, ATmega328P). This is where work happens.
- `hardware/v1.2/`: the current board (schematic PDF, BOM, Gerbers). `v1.1` is the previous one.
  `hardware/drivers.zip`: CH340 drivers.
- `datasheet/`: MCU, CH340N, NE5532, LEDs (`datasheet/leds/`) and all supported PSG datasheets
  (`datasheet/sound/`).
- `software/`: zipped Windows programs for the users of the streamer: `AYPlayer-13.7.zip`,
  `teraterm-5.7.1-x64.zip`. `PSGTools-1.0.zip` is an old build that does not know the current
  protocol: do not link it in the README.

## Hardware (v1.2)

- ATmega328P at 16 MHz (crystal), CH340N USB-to-serial on USB-C. CH340 RTS# drives the MCU reset
  through a capacitor, so opening the port resets the MCU like an Arduino (Uno/Nano style).
- One PSG: a DIP-40 socket (AY-3-8910 / YM2149F / AY8930) or a DIP-28 socket (AY-3-8912), never
  both. BC2 and A8 are tied high, A9# low.
- Pin map (`firmware/src/psg/driver/psg_wiring.h`, matches the schematic): DA0-DA3 = PC0-PC3,
  DA4-DA7 = PD4-PD7, BC1 = PB0, BDIR = PB1, RESET# = PD2, CLOCK = PD3 (OC2B; Timer2 makes the PSG
  clock from 16 MHz by an integer divider, so e.g. 1.7734 MHz is really 16/9 = 1.7778 MHz).
- LEDs: RXD and TXD are on the CH340 lines; the PSG LED is on PSG_RES# (lit while the chip is out
  of reset).
- Analog: the three channels are mixed to L/R by resistors and buffered by an NE5532.
- J1 EXP header: VBUS, VCC, GND, I2C (SDA/SCL on PC4/PC5), ADC6, ADC7. J2 is ICSP. Free MCU pins
  beyond these: PB2-PB5 (SPI, on ICSP).

## Build

There is no `arduino-cli`. Arduino IDE 1.8.19 is installed at `C:\Program Files (x86)\Arduino`
(avr-gcc 7.3.0, AVR core 1.8.3). Compile from the command line with its `arduino-builder`, run from
the IDE folder:

```bash
cd "/c/Program Files (x86)/Arduino" && ./arduino-builder.exe -compile -hardware hardware -tools tools-builder -tools hardware/tools/avr -built-in-libraries libraries -fqbn arduino:avr:uno -build-path "$(cygpath -w "$TEMP")\\aym-build" -warnings all 'D:\projects\github\aym-streamer\firmware\firmware.ino'
```

- The build path must exist (`mkdir -p`); `-build-cache` speeds up rebuilds of the core.
- It prints flash and RAM usage at the end. RAM is 2 KB: watch the global variables figure.
- Arduino compiles `firmware.ino` plus everything under `firmware/src/` recursively. The sketch
  folder is not on the include path of the files in `src/`: only `firmware.ino` includes
  `"src/..."`, the files in `src/` include relative to themselves (`"../driver/psg_driver.h"`).
- There are no tests and no linter. Checking on hardware is done by the user.

## Firmware architecture (`firmware/src/`)

Layered, each layer only uses the one below:
- `psg/driver/` (`PSG::Driver`): bus timing for latch address / write / read / reset (the
  strictest delays of all supported chip datasheets; the write pulse runs with interrupts off),
  Timer2 clock setup (the real clock of the divider is cached), the TurboSound chip select
  (`Select`: a latch of `0xFF`/`0xFE`, only when it changes; every latch of `0xF8-0xFF` is
  tracked, `Reset` latches the selected chip again, chip 0 from the start). Direct port
  access, no Arduino API.
- `psg/model/psg_basic` (`PSG::Basic`): power on, reset (clears all registers), mute (volumes to
  zero), clock (clamped to 1-2 MHz, `GetClock` gives the real clock), direct register writes and
  reads (`0x00-0x0F`), and chip detection: `detect_chipid` runs write/read tests (incl. AY8930
  expanded mode) and hashes the read-back values into a `ChipId` enum value. Changing the tests or
  the bus timing can change the hashes: then the `ChipId` constants must be measured again on the
  chips.
- `psg/model/psg_advanced` (`PSG::Advanced`): hides the methods of `Basic` (no virtual calls).
  `m_input` is the state the host wrote (all 25 registers: bank A `0x00-0x0D`, AY8930 bank B
  `0x10-0x1A`), read back by `GetRegister`. `SetRegister` takes addresses `0x00-0x0F` and follows
  the bank selected through R13 (expanded mode only on AY8930: `0xA0`/`0xB0`). `Update()` copies
  the input to `m_output`, processes it (clock conversion as in psg-tools `ChipClockRateConvert`,
  stereo channel remapping of any layout, the AY8930 pure-envelope fix) and
  writes only the registers that differ from the previous `m_output`, which mirrors the chip, plus
  the envelope shapes the host wrote. The write order is that of psg-tools `ChipEncoder`.
- `psg/model/psg_turbosound` (`PSG::TurboSound<PSGModel>`): two chips of `Basic` or `Advanced` model
  behind one API, no direct access to them. `Init` detects the board (`SingleChip` or
  `TurboSound`) apart from the chip types; `Select(0/1)` sets the current chip, the driver
  selects it on the bus before each access. Clock and reset are common for both chips. On a
  single chip board the calls for chip 1 are ignored; a chip that is not found still gets the data.
  `Update` and `SetStereo` exist only for `Advanced`.
- `uart/driver/uart_driver` (`UART::Driver`): USART0 at 57600 8N1 (U2X, 57143 baud). The RX ISR puts
  bytes into a 256-byte ring buffer (one-byte indexes wrap by themselves, no `cli`); lost bytes
  (frame error, overrun, full buffer) increment an error counter. `Write` sends a byte and waits
  for the transmitter (short replies only, no TX buffer). `SetFlowControl` (the player only)
  turns on XON/XOFF: the ISR sends XOFF at 120 bytes, `Read` sends XON at 60. Measured with Tera
  Term in 64-byte chunks: up to 2 chunks (~120 bytes) still come after XOFF; without chunks the
  CH340 driver sends ~2 KB after it. `SetHighSpeed` goes to `BAUD_HS` (250000, `UBRR0` = 7, no
  error at 16 MHz; 115200 would be +2.1%) when the last byte is out (`Write` clears `TXC0`, the
  wait is for it); `CFG_HIGH_SPEED` makes the text `HS250000` at compile time, a static_assert
  stops a speed with an error above 2%. Flow control and the high speed exist only with their
  build options on.
- `uart/protocol/` is the protocol of the streamer, in components: `psg_config.h`
  (`psg_config_t`, the `Output` (a stereo layout or `MONO`) and the clock), `uart_text` (the text
  output), `uart_parser`
  (`UART::Parser`), `frame_timer` (`UART::FrameTimer` of the player), `uart_protocol.h`
  (`UART::Protocol<PSGModel>`). `UART::Parser` turns the received bytes into events in the main
  loop. `0xFF` is a frame (the previous frame is committed, so the chips follow the host frame
  timer, one frame late) and selects chip 0, `0xFE` selects chip 1, then `addr, data` pairs go to
  `SetRegister`. A bad address or a driver error skips to the next `0xFF`. A printable char where
  an address is expected starts a text, `\r`/`\n` ends it (16 chars max, `0xFF` aborts it). The
  protocol knows only the config command (see below); other texts are the terminal commands, they
  go to the text handler that the streamer passes to `Start`. Timer1 runs free at F_CPU/1024 (no
  ISR): when no frame comes for 100 ms the chips are muted (`Mute`: Advanced keeps the state, the
  next frame restores it).
  `UART::Protocol<PSGModel>` sends the events to `TurboSound<Basic>` or `TurboSound<Advanced>`,
  or with `CFG_TURBOSOUND 0` to one chip of the model itself (`psg_t`; `select` and
  `set_register` skip the writes to chip 1). `GetChips` and `GetChipId(psg, chip)` give the
  chips of the board for the info and the `chip` command of `firmware.ino`;
  the model differences are specializations of its private members (`is_advanced`, `commit`,
  `set_output`, `get_output`), the models have no stubs for the protocol. Basic replies the
  wiring (`CFG_OUTPUT`). Advanced on a stereo wiring maps the layout of the host to the chip
  channels: `PSG::Stereo(output ^ CFG_OUTPUT)` (ACB wiring swaps B and C, XOR 1 in the order of
  `PSG::Stereo`, and the same XOR maps back); on a mono wiring it does not remap (the remap code
  of `psg_advanced.cpp` is not compiled) and replies `MONO`.
  It also gives the streamer `SetConfig` (a `psg_config_t`, the output and the clock; resets the
  chips, no reply), `GetConfig` (the config the chips use, from the model) and `SendInfo` (the
  info, 4 lines: at the start and as the reply to the config command); `uart_text` has the text
  output helpers (`WriteText`, `WriteHexU32`, `WriteConfig`, `WriteHighSpeed`, `WriteChipName`,
  `WriteLineEnd`).
- The player, a part of the protocol: the text `PSG` with `0x1A` (the signature of a PSG file)
  starts it, so a terminal can play a PSG file of psg-tools without a host. Tera Term: Flow control
  Xon/Xoff, Send file Binary, Delay type "per sendsize", Send size 64, Delay time 2 ms. The
  format: a header of 16 bytes (frame rate in byte 5 from version 10) or of 4 bytes, `0xFF` a
  frame, `0xFE N` N * 4 frames (N = 0: none), `0xFD` the end, `R V` a register (`0x00-0x0F` chip
  0, `0x80-0x8F` chip 1, others skipped). `UART::FrameTimer` makes the ticks on Timer1 (the
  period keeps its fraction). The registers of a frame go to the model at once, the frame is
  committed on its tick; a late frame makes the tick wait and plays at once when it comes. The
  first tick is 3 frames after the header, so the sender fills the buffer. `0xFD`, or no byte for
  100 ms while the player waits (a pause in Tera Term, the end of the file), mutes the chips; the
  next frame restores them. The player stays on until the MCU reset. A printable char is never
  an address of a PSG file, so in the player it starts a text: the signature of the next file,
  the terminal commands, or the config command of a host, which ends the player (the host stream
  goes on, as `0xFE` differs: chip 1 in the stream, frames in PSG). The player resets the chips
  at each file and uses the config in use (output, clock). Real tracks need ~1 KB/s at most
  (median frame 5-9 bytes), far below the 5.7 KB/s of the line.
- `firmware.h` has the build options (each can also come as `-D`): `CFG_ADVANCED` (1 Advanced,
  0 Basic), `CFG_TURBOSOUND` (0: one chip, no TurboSound layer), `CFG_OUTPUT` (the wiring of the
  chip outputs: `OUT_ABC`, `OUT_ACB`, `OUT_MONO`, the values of `UART::Output`), `CFG_DEF_CLOCK`
  (the clock at the start without a saved config, applied in `firmware.ino` only, not in the
  models), `CFG_HIGH_SPEED` (baud, 0 none), `CFG_PSG_PLAYER`. Files in `src/` include it as `"../../../firmware.h"`. Build each changed option, e.g.
  with `-prefs "build.extra_flags=-DCFG_OUTPUT=6"`.
- `firmware.ino` is the streamer: it picks the PSG model by `CFG_ADVANCED`, two firmwares to
  study the hardware and the host processing. Its text handler
  has the terminal commands, not a part of the protocol: `info` (the info, as at the start),
  `chip` (a line `E6D5F1AE - AY8910`, the `ChipId` hash and the type, for each chip of the board:
  2 on a TurboSound board, 1 on a single chip board),
  `save` (the config in use to EEPROM, for Basic the real clock and the wiring, with a magic byte
  and a checksum; replies the saved config, e.g. `SABC1750000`). At the start a valid saved config
  is applied, else stereo ABC and `CFG_DEF_CLOCK`, for hosts that do not send one; a host config
  overrides it until the next start. At
  the end of `setup` the streamer sends its info: the host resets the MCU when it opens the port.

Keep the code free of Arduino runtime classes (`Serial`, `delay`, ...) where the old code avoided
them; use registers directly. Store constant tables in `PROGMEM`.

## Related project: psg-tools (host side)

psg-tools lives next to this repo at `D:\projects\github\psg-tools` (C++17, Windows, its own
`CLAUDE.md`). **Never commit in psg-tools**: its CLAUDE.md requires leaving changes uncommitted.

The host side of the serial protocol is
`psg-tools/psg-tools/psg_audio/sources/player/streamer/Streamer.cpp`. The firmware must match it,
and a protocol change must be made on both sides. The root `README.md` is the main
documentation, with four sections: Hardware, Protocol (in general terms, for developers of any
streamer or host; AYM Streamer and PSG-Tools only as the reference implementations), Firmware
(features, terminal commands, build and flash), Software (PSG-Tools, AYPlayer, a terminal).
Update it with each protocol, firmware or hardware change. Style: no "we"/"our"; horizontal rules
only under the main section headings (GitHub draws them for `##`, so subsections are `###`); no
diagrams; no empty table cells; no semicolons in sentences, use separate sentences.
- The open (`DeviceOpen`): the host opens the port at **57600 8N1**, DTR and RTS off, then resets
  the MCU with an RTS edge (RTS on for 20 ms: RTS# resets the MCU through a capacitor). After the
  bootloader and `Init` the streamer sends its info, 4 lines (`\r\n`): its type
  (`Advanced`/`Basic`), its high speed (`HS250000`), the chips and the config it uses (`SABC1773400`,
  the saved one or the default). The chips line is chip 0 + chip 1 on a TurboSound board
  (`AY8910+VARIANT`) and chip 0 only on a single chip board or a streamer without TurboSound
  (`AY8930`); the names are `NONE` (no chip), `UNKNOWN` (a chip of an unknown type), `VARIANT`,
  `AY8910`, `AY8930`, `YM2149`. psg-tools: `UNKNOWN` and `VARIANT` are `Compatible`, `NONE` is
  `Unknown`, and `DeviceInit` returns false (no playback) when chip 0 is `Unknown`. Each line is
  optional and has its own form: a streamer sends the lines it knows, the host parses each line
  apart and skips the ones it does not know. The info is one burst: the host waits for it up to 3 s,
  it ends when no byte comes for 50 ms. A streamer that sends nothing (AYPlayer, AVR-AY and other
  simple streamers) gets the defaults: one Compatible chip, ABC, 1.7734 MHz, and no config command;
  a missing line keeps its default. The host does not use `info`, `chip`, `save`: they are for a
  terminal only.
- The high speed: a host that sees `HS250000` in the info sends `HS250000\n`. The streamer replies
  the same line at 57600, waits until it is sent and goes to 250000; the host changes the speed of
  the open port (no reopen: a reopen can toggle RTS and reset the MCU) and checks the link with
  the config in use (the reply is the info). On any failure the host goes back to 57600 and resets
  the MCU, which starts at 57600 again; the high speed lasts until the MCU reset, so each open
  starts at 57600 (terminals and simple hosts see nothing). Another speed in the command is a
  text the streamer does not know. The streamer has one high speed, the host takes it or not.
  The player ignores the command: a host starts in the stream after the MCU reset.
- The config: before each track (`DeviceInit`) the host sends `SABC1773400\n` (stereo layout) or
  `MONO1773400\n` (a mono track), and the clock of the destination chip. The config starts a new
  stream: the streamer resets the chips (a host can send only the changed registers, the last
  stream leaves nothing) and replies its info, the same lines, with the config it takes
  (`SACB1773400`); a stereo streamer replies a layout to `MONO`, a mono streamer replies `MONO` to
  any layout. The lines that a reply does not have keep their values. A
  host takes the info after the open or from this reply; psg-tools takes it from the reply, as it
  sets the destination chip in `DeviceInit`. Advanced takes both and processes the stream; Basic
  only sets the nearest clock divider and replies its real clock and its wiring. The host picks the
  stereo: for a stream with AY8930 expanded mode only ABC or ACB, as psg-tools does (other layouts
  move channel A envelope writes to bank B, and each R13 write restarts it); with `MONO` nobody
  remaps, so the limit does not apply.
- The host sets its destination chip from the reply: the clock (its own `ChipClockRateConvert`
  then converts to it), the models (the second chip only for a stream of two chips
  and when the streamer has it, so the UI shows only chip 0 for a one-chip track), the output
  (`MONO` makes the destination chip mono). On a stereo reply the host reorders the channels from
  the reply layout to the track layout (`Output::DeviceLayout`, `HostLayout` in `Streamer.cpp`:
  the streamer channel at each position carries the track channel for that position); the same
  layout gives ABC, no reorder.
- Each frame (paced by the host at the song's frame rate, usually 50 Hz) is sent as one packet:
  for each chip a marker `0xFF` (chip 0) or `0xFE` (chip 1, TurboSound), followed by `addr, data`
  pairs of the changed registers only.
- Addresses are `0x00-0x0F` only. AY8930 bank B is reached through R13 bank switching, written by
  psg-tools' `ChipEncoder` (R13 first on a mode change, else last, after returning to bank A). Every
  R13 write restarts envelope A on the chip.
- On close the host writes an empty (silent) frame.
- AYPlayer (`software/AYPlayer-13.7.zip`) sends only the frames (`0xFF` and pairs of registers 0-13),
  no text: the firmware must keep working without the config.
