# AYM Streamer firmware

## Serial protocol

The host sends register writes of one or two PSG chips (AY-3-8910/8912, YM2149F, AY8930) to the
streamer over a serial port; the streamer writes them to the chips. Text lines in the same byte
stream configure the streamer and report its state.

### Link

| | |
|---|---|
| Port | USB serial (CH340N), **57600 baud 8N1**, no flow control |
| High speed | 250000 baud, on request (see [High speed](#high-speed)) |
| Text lines | ASCII; the streamer ends a line with `\r\n`, the host with one `\n` (or one `\r`) |
| Reset | the RTS line resets the MCU (RTS# to RESET through a capacitor), DTR is not used |

The MCU starts after a reset in about 1-2 s (bootloader, chip detection). Every start is at
57600 baud.

### Session

1. Open the port at 57600 8N1, DTR and RTS off.
2. Reset the MCU: RTS off, wait 20 ms, RTS on, wait 20 ms, RTS off. RTS# falls and resets the MCU.
3. Read the [info](#info) for up to 3 s. No info: a simple streamer, see [Defaults](#defaults).
4. Optional: go to the [high speed](#high-speed) when the info has a `HS…` line.
5. Before each track send the [config command](#config-command) and read the info it replies.
6. Send one [frame](#frames) per frame of the track, at the frame rate of the track.
7. Before the close send an empty frame (silence).

Do not reopen the port in a session: a reopen can toggle RTS and reset the MCU.

### Info

The streamer sends its info at each start (so after the reset of step 2) and as the reply to the
config command. It is one burst of lines; read until no byte comes for about 50 ms.

```
Advanced
HS250000
AY8910+VARIANT
ABC1773400
```

| Line | Form | Meaning |
|---|---|---|
| Type | `Advanced` or `Basic` | the firmware type, see [Basic and Advanced](#basic-and-advanced) |
| High speed | `HS` + baud | the streamer can go to this speed |
| Chips | `NAME` or `NAME+NAME` | chip 0, and chip 1 on a TurboSound board |
| Config | 3 channels + 7 digits | the stereo and the chip clock in Hz the streamer uses |

Rules:
- Each line is optional, and the order is not fixed. Recognize each line by its form and skip
  the lines you do not know (later firmwares can add lines).
- Chip names: `AY8910` (GI AY-3-8910/8912, Microchip AY38910), `AY8930` (Microchip AY8930),
  `YM2149` (Yamaha YM2149F), `VARIANT` (a compatible clone: WF19054, JFC95101, KC89C72...),
  `NONE` (no chip in the socket), `Unknown` (a chip the firmware does not know; use it as a
  compatible AY).
- The chips line has one name on a single chip board, two names on a TurboSound board. One name:
  the streamer never has chip 1.

### Defaults

A streamer that sends no info (AYPlayer-type streamers), or an info without a line:

| Item | Default |
|---|---|
| Chips | one AY/YM compatible chip |
| Config | `ABC1773400`: stereo ABC, 1773400 Hz |
| High speed | none |

Do not send the config command to a streamer that sent no info.

### Config command

```
ABC1773400\n
```

3 letters: the order of the channels A, B, C from left to right (`ABC`, `ACB`, `BAC`, `BCA`,
`CAB`, `CBA`); 7 digits: the chip clock of the track in Hz.

The streamer:
1. Resets the chips: all registers are 0, the chips are silent.
2. Takes the config, or the nearest one it can use.
3. Replies its [info](#info) with the config it uses, within a few ms (read up to 250 ms).

The host reads the reply and sets its output:

| Reply | Host |
|---|---|
| Config line, stereo as sent | sends the channels in the order of the track; the streamer reorders them |
| Config line, other stereo | reorders the channels itself to the stereo of the reply |
| Config line, any clock | converts the periods of the track to the clock of the reply |
| No config line | uses its last known config (from the info at the start, else the default) |
| Chips | uses chip 1 only when the track has two chips and the line has chip 1 other than `NONE` |

The config starts a new stream: after it the host can send only the changed registers, starting
from all registers 0.

### High speed

When the info has `HS250000`:

1. Send `HS250000\n` at 57600 baud, then nothing until the reply.
2. The streamer replies `HS250000` at 57600, waits until the line is sent, and goes to 250000.
3. After the reply, set the open port to 250000 (do not reopen it).
4. Check the link: send the config command; the info must come back at 250000.
5. On any failure (no reply, no info): set the port to 57600 and reset the MCU (session step 2).

The high speed lasts until the next MCU reset. A `HS` line with another speed is not a command
for this streamer and gets no reply.

### Frames

One frame is one packet, sent at once:

```
FF  addr data  addr data ...      chip 0
FE  addr data  addr data ...      chip 1 (TurboSound only)
```

- `0xFF` starts a frame and selects chip 0; `0xFE` selects chip 1. A frame has chip 0 first.
- `addr` is a register 0x00-0x0F, `data` any byte. Send only the registers that changed.
- `0xFF` and `0xFE` are markers only where an address is expected; data can be any value.
- An empty frame (`FF` alone) is valid.
- A text line (a command) can come between frames, where an address is expected: a byte
  0x20-0x7E there starts a text, `\r` or `\n` ends it. After a text the streamer waits for
  `0xFF`. End a command with one byte: in the PSG player a second one (`\n` = 0x0A) is a register.
- A bad address (0x10-0x1F, 0x7F-0xFD) or a lost byte makes the streamer skip to the next `0xFF`.
- A chip that is not on the board (chip 1 on a single chip board) ignores its writes.

Timing:
- The Advanced streamer writes a frame to the chips when the next `0xFF` comes, so the chips
  follow the frame clock of the host, one frame late. Basic writes each register at once.
- No `0xFF` for 100 ms mutes the chips (volumes to 0). Advanced keeps its state: the next frame
  restores the sound. Basic does not.
- Registers 14, 15 (I/O ports) are written by Basic and ignored by Advanced.

### Envelope and AY8930 expanded mode

- A write of R13 (envelope shape) restarts the envelope, even with the same value. Write R13 only
  when the track restarts the envelope.
- AY8930 expanded mode (only when the chip is `AY8930`): R13 bits 7-4 are `1010` (mode on,
  bank A) or `1011` (mode on, bank B); bits 3-0 are the shape of envelope A. Bank B registers
  are reached through the same addresses 0x00-0x0C while bank B is selected.
- Write order in a frame (as psg-tools `ChipEncoder`): on a mode change R13 first (the change
  clears the chip registers, so send all of them); then bank A registers; then, if bank B has
  changes, R13 with bank B, the bank B registers; last R13 with bank A. Each R13 write restarts
  envelope A.
- For a track with expanded mode use the stereo `ABC` or `ACB` only: other layouts move channel
  A to another channel, and every R13 (bank) write restarts its envelope.

### Basic and Advanced

| | Basic | Advanced |
|---|---|---|
| Registers | written at once, as received | kept, the frame is written on the next `0xFF`, only the changes |
| Clock | nearest divider of 16 MHz (e.g. 1773400 → 1777777), the host converts | any clock 1000000-2000000 Hz, the streamer converts the periods |
| Stereo | always ABC (chip outputs as wired) | any layout, the streamer reorders the channels |
| Config reply | `ABC` + the real clock | the stereo and the clock sent (clock clamped to 1-2 MHz) |
| Silence after 100 ms | volumes to 0, state lost | volumes to 0, state kept |
| AY8930 | registers as received | expanded mode banks, pure envelope fix |

### PSG player (for a terminal)

The streamer plays a PSG file sent by a terminal, without a host. This is a part of the
protocol, but a host does not need it.

- Start: the bytes `PSG` `0x1A` (the PSG signature) where an address is expected. The header is
  16 bytes (frame rate in byte 5 from version 10, else 50 Hz) or 4 bytes (version byte `0xFF`).
- Data: `0xFF` a frame, `0xFE N` N × 4 frames (N = 0: no frame), `0xFD` the end, `R V` a
  register: R 0x00-0x0F chip 0, 0x80-0x8F chip 1, other R are skipped.
- The streamer plays the frames at the frame rate of the file and paces the sender with
  XON/XOFF (`0x13` at 120 bytes in its buffer, `0x11` at 60). The sender must stop within about
  130 bytes after XOFF. Tera Term: Flow control Xon/Xoff, Send file Binary, Delay type "per
  sendsize", Send size 64, Delay time 2 ms.
- `0xFD`, or no byte for 100 ms (a pause, the end of the file): the chips are muted. The next
  data plays on.
- The player stays on until the MCU reset. The signature of a next file starts it again; the
  terminal commands work; the config command ends it (a host is connected); the `HS` command
  is ignored.

### Terminal commands

Text commands for a person at a terminal. They are not a part of the protocol; a host must not
use them.

| Command | Reply |
|---|---|
| `info` | the info |
| `chip` | `E6D5F1AE - AY8910`: the detection hash and the name of each chip of the board |
| `save` | saves the config in use to EEPROM and replies it; the streamer uses it after each start |

A text line is up to 16 characters; a longer line is ignored.
