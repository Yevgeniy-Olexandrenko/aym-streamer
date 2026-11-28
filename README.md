# AYM Streamer v1.2

![Photo](/hardware/prototype.jpg)

AYM Streamer is a USB device that plays music on a real PSG sound chip: AY-3-8910, AY-3-8912,
YM2149F, AY8930 or a compatible clone. A program on the PC (a player, a tracker, an emulator)
sends the register writes of the chip over a USB serial port, frame by frame. The firmware writes
them to the chip, and the analog output of the chip goes to a stereo jack.

- The circuit is an Arduino Nano with a PSG socket and an audio stage. The firmware is an Arduino
  sketch, and it also runs on a usual Arduino Nano with a PSG on a breadboard.
- The serial protocol is open and simple: a streamer or a host can implement only the frames,
  or the full protocol with the chip info, the output and clock config, TurboSound, a high speed
  and a PSG file player.
- [PSG-Tools](https://github.com/Yevgeniy-Olexandrenko/psg-tools) plays all popular chiptune
  formats on the streamer.

**Contents**

- [Hardware](#hardware)
  - [Board](#board)
  - [Circuit](#circuit)
  - [Files and revisions](#files-and-revisions)
  - [Arduino Nano as a streamer](#arduino-nano-as-a-streamer)
- [Protocol](#protocol)
  - [Overview](#overview)
  - [What to implement](#what-to-implement)
  - [Basic and Advanced streamers](#basic-and-advanced-streamers)
  - [Minimal compatible exchange](#minimal-compatible-exchange)
  - [Link](#link)
  - [Session](#session)
  - [Info](#info)
  - [Defaults](#defaults)
  - [Config command](#config-command)
  - [Frames](#frames)
  - [Text lines in the stream](#text-lines-in-the-stream)
  - [Envelope restart](#envelope-restart)
  - [AY8930 expanded mode](#ay8930-expanded-mode)
  - [High speed (optional)](#high-speed-optional)
  - [PSG player (optional)](#psg-player-optional)
- [Firmware](#firmware)
  - [Features](#features)
  - [Saved config](#saved-config)
  - [Terminal commands](#terminal-commands)
  - [Build options](#build-options)
  - [Build and flash](#build-and-flash)
- [Software](#software)
  - [PSG-Tools](#psg-tools)
  - [AYPlayer](#ayplayer)
  - [Terminal (Tera Term)](#terminal-tera-term)

## Hardware

### Board

| Part | Description |
|---|---|
| MCU | ATmega328P at 16 MHz, with the Arduino bootloader |
| USB | USB-C, CH340N USB serial, 0.5 A fuse |
| PSG | one chip: a DIP-40 socket (AY-3-8910, YM2149F, AY8930) or a DIP-28 socket (AY-3-8912) |
| Audio | stereo ABC, 3.5 mm jack, NE5532 output buffer |
| Indicators | RXD and TXD (serial data), PSG (the chip is out of reset) |
| Expansion | EXP header (I2C, ADC6, ADC7, VCC, VBUS), ICSP header |

Only one socket is used at a time: the two sockets are wired in parallel. A TurboSound adapter
with two chips in the PSG socket makes a TurboSound streamer. The firmware detects it.

### Circuit

The [schematic](hardware/v1.2/AYM-Streamer-v1.2_Schematic.pdf) has these blocks:

- **USB-C to serial.** The CH340N converts USB to the serial port of the MCU. Its RTS# line resets
  the MCU through a capacitor: a program that opens the port can reset the MCU, and the Arduino
  IDE uploads the firmware through the same port.
- **MCU.** The ATmega328P drives the PSG bus directly: the data bus DA0-DA7 on two ports, BC1
  and BDIR for the bus control, RESET#. Timer2 makes the chip clock on its OC2B output, as
  16 MHz divided by an integer. BC2 and A8 of the chip are tied high, A9# low.
- **PSG sockets.** DIP-40 and DIP-28, on the same bus and the same clock.
- **Analog power.** An LC filter (1 mH and capacitors) makes a clean AVCC for the chip and the
  op-amp. A divider makes a virtual ground at AVCC / 2 for the op-amp.
- **Mixer and buffer.** Resistors mix the three channels to stereo ABC: channel A to the left,
  C to the right, B to both at half level. The NE5532 buffers the left and right outputs.
- **Audio.** The 3.5 mm jack, and the ANALOG and ROUTER headers for audio add-ons.
- **Exp.** The EXP header (I2C, two ADC inputs, power) and the ICSP header for an ISP programmer.

### Files and revisions

| File | Content |
|---|---|
| [Schematic](hardware/v1.2/AYM-Streamer-v1.2_Schematic.pdf) | PDF |
| [BOM](hardware/v1.2/AYM-Streamer-v1.2_BOM.tsv) | the list of parts |
| [Gerber](hardware/v1.2/AYM-Streamer-v1.2_Gerber.zip) | the PCB for production |
| [CH340 drivers](hardware/drivers.zip) | Windows, macOS, Linux |

The changes from v1.1 to v1.2 and the photos of both PCBs are in
[hardware/README.md](hardware/README.md).

### Arduino Nano as a streamer

The firmware also runs on a usual Arduino Nano (ATmega328P, 16 MHz). Connect the PSG as in this
table (from [psg_wiring.h](firmware/src/psg/driver/psg_wiring.h)):

| PSG signal | AY-3-8910 pin (DIP-40) | AY-3-8912 pin (DIP-28) | Arduino pin |
|---|---|---|---|
| DA0-DA3 | 37, 36, 35, 34 | 28, 27, 26, 25 | A0, A1, A2, A3 |
| DA4-DA7 | 33, 32, 31, 30 | 24, 23, 22, 21 | D4, D5, D6, D7 |
| BC1 | 29 | 20 | D8 |
| BDIR | 27 | 18 | D9 |
| RESET# | 23 | 16 | D2 |
| CLOCK | 22 | 15 | D3 |
| BC2 | 28 | 19 | +5V |
| A8 | 25 | 17 | +5V |
| A9# | 24 | — | GND |
| VCC | 40 | 3 | +5V |
| GND | 1 | 6 | GND |

The analog outputs A (pin 4 / 5), B (pin 3 / 4) and C (pin 38 / 1) go to the audio jack through a
resistor mixer, as in the [schematic](hardware/v1.2/AYM-Streamer-v1.2_Schematic.pdf). Set the
wiring of the outputs in the [build options](#build-options): stereo ABC, stereo ACB, or mono when
all three outputs go to one.

> [!NOTE]
> The Arduino Nano resets on DTR, not on RTS. A host that resets the streamer with RTS can miss
> the reset of a Nano: then no info comes when the port opens, and the host uses the
> [defaults](#defaults).

## Protocol

The serial protocol between a host (a music player, a tracker, an emulator) and a streamer (a
device with a real PSG sound chip). It does not depend on AYM Streamer: any streamer and any host
can implement it. AYM Streamer and PSG-Tools are its reference implementations, and the protocol
develops together with them.

### Overview

A **streamer** is a device with one or two PSG chips (AY-3-8910/8912, YM2149F, AY8930 and
compatible clones) and a serial port. A **host** sends the register writes of a track to the
streamer, frame by frame, and the streamer writes them to its chips.

The protocol is one byte stream in each direction:

- **Frames** (binary) carry the register writes, one packet per frame of the track.
- **Text lines** (ASCII) between the frames carry the commands of the host and the replies of
  the streamer: the [info](#info), the [config command](#config-command) and the
  [high speed](#high-speed-optional) command.

A streamer with two chips is a **TurboSound** streamer. Chip 0 is always present. Chip 1 is
present only on a TurboSound streamer.

### What to implement

| Part | Streamer | Host |
|---|---|---|
| [Frames](#frames) | **required** | **required** |
| [Info](#info) | recommended: send the info at the start, with the lines you know | recommended: read the info, set the output from it |
| [Config command](#config-command) | recommended: take the config, reply the info | recommended: send it before each track, if the info came |
| [High speed](#high-speed-optional) | optional | optional |
| [PSG player](#psg-player-optional) | optional | not used (it is for a terminal) |

- **Minimal implementation: frames only.** The host sends frames, the streamer sends nothing.
  Every streamer and every host must keep this working (see
  [Minimal compatible exchange](#minimal-compatible-exchange)).
- **Good implementation: frames and the info.** The streamer tells what it is (its type, chips,
  stereo, clock), with as many info lines as it knows. The host adapts to this before it plays:
  it converts the clock, reorders the channels, and uses chip 1 only if it exists. The config
  command then lets the host and the streamer agree on the config before each track.
- **Optional extras:** the high speed and the PSG player. They do not change the sound, and a
  good implementation does not need them.

### Basic and Advanced streamers

A streamer is one of two types. It tells its type in the [info](#info).

**Basic** writes the registers to the chip directly, as they come:

- The chip clock comes from the hardware of the streamer. Often there is a small choice (a
  divider of a crystal), or no choice at all.
- The output is fixed by the circuit of the streamer: a stereo layout, usually ABC (channel A
  left, B in the middle, C right), or mono (all channels mixed to one output).
- The host does all the processing of the track: it converts the periods to the clock of the
  streamer and reorders the channels for the fixed layout.

**Advanced** is Basic plus processing of the data before it goes to the chip:

- **Clock conversion.** The host asks for the clock of the track. The streamer converts the tone,
  noise and envelope periods from this clock to a clock that its hardware can make. The track
  plays as on a chip with the clock of the track.
- **Channel remap.** On a stereo output the streamer reorders the channels for (almost) any
  layout: ABC, ACB, BAC, BCA, CAB, CBA. It knows how its outputs are wired, so the layout the
  host asks for is the layout the listener hears.
- **Full AY8930 support.** The streamer knows the AY8930 expanded mode (two register banks,
  three envelopes, duty cycle, noise masks) and processes it correctly.
- **AY8930 pure envelope fix.** The AY8930 mixer differs from the AY8910: a channel with the tone
  and the noise off and the envelope on does not play the envelope as on the AY8910. Tracks for
  the AY8910, and tracks made with AY8930 emulators that have this mixer wrong, expect the
  AY8910 sound. The streamer turns on an inaudible tone in such a channel, so the envelope plays
  as the track expects.

What the host does for each type:

| Item | Basic | Advanced |
|---|---|---|
| Clock | uses the real clock from the config reply, converts the periods itself | asks for the clock of the track, the streamer converts the periods |
| Output | uses the output from the config reply (the wiring), reorders the channels itself | asks for the layout it wants, the streamer reorders the channels |
| Registers | sends them as for a real chip | the same |

The host does not need two code paths: it sends the config and follows the reply (see
[Config command](#config-command)). A Basic streamer simply replies its real clock and its
fixed output.

### Minimal compatible exchange

The simplest exchange has frames only: the host sends frames, the streamer sends nothing. This is
the common ground of simple hosts and simple streamers, and a full implementation keeps it
working.

> [!TIP]
> At 57600 8N1, send `FF` and then `register, value` pairs (registers 0-13) for each frame.
> Nothing comes back.

**Host**

```c
open_port(57600, 8N1);               // DTR and RTS off

for (each frame of the track)        // at the frame rate of the track, usually 50 Hz
{
    write(0xFF);                     // the frame marker
    for (each register r in 0..13 that changed)
    {
        write(r);                    // the address
        write(value[r]);             // the data
    }
    wait_for_next_frame_time();
}

// a silent frame: volumes to 0, then a marker
write(0xFF, 0x08, 0x00, 0x09, 0x00, 0x0A, 0x00, 0xFF);
close_port();
```

- Without the config command nothing resets the chip between two tracks: send all registers
  0-13 in the first frame of a track.
- Use the [defaults](#defaults): stereo ABC, a clock of 1773400 Hz. The host converts the
  periods of the track to this clock itself.
- The last `FF` ends the silent frame: a streamer can write a frame to the chip when the next
  `FF` comes.

**Streamer**

- Opens the serial port at 57600 8N1.
- Reads `FF`, then `address, data` pairs, and writes each pair to the chip.
- After a bad address, skips the bytes up to the next `FF`.
- Sends nothing. The host then uses the [defaults](#defaults) and sends no text.

### Link

| Parameter | Value |
|---|---|
| Port | serial (usually USB serial), **57600 baud, 8N1**, no flow control |
| High speed | optional, a speed that the streamer offers (see [High speed](#high-speed-optional)) |
| Text lines | ASCII. The streamer ends a line with `\r\n`, the host with **one** `\n` or `\r` |
| Reset | the RTS line resets the streamer, DTR is not used |

> [!IMPORTANT]
> A streamer always starts at 57600 baud, also after it used the high speed.

### Session

1. Open the port at 57600 8N1 with DTR and RTS off.
2. Reset the streamer: RTS off, wait 20 ms, RTS on, wait 20 ms, RTS off. A streamer that has no
   reset on RTS ignores this.
3. Read the [info](#info) for up to 3 s. If no info comes, use the [defaults](#defaults) and
   send no text.
4. Optional: if the info has an `HS…` line, go to the [high speed](#high-speed-optional).
5. Before each track, send the [config command](#config-command) and read the info that comes
   back.
6. Send one [frame](#frames) for each frame of the track, at the frame rate of the track.
7. Before you close the port, send a silent frame.

> [!WARNING]
> Do not reopen the port during a session. A reopen can toggle RTS and reset the streamer, and
> the streamer then loses the high speed and the config.

### Info

The streamer sends its info when it starts (after the reset of step 2) and as the reply to the
config command. The info is one burst of lines: read until no byte comes for 50 ms.

```
Advanced
HS250000
AY8910+VARIANT
SABC1773400
```

| Line | Form | Example | Meaning |
|---|---|---|---|
| Type | `Advanced` or `Basic` | `Advanced` | the streamer type, see [Basic and Advanced streamers](#basic-and-advanced-streamers) |
| High speed | `HS` + baud | `HS250000` | the streamer can go to this speed |
| Chips | `NAME` or `NAME+NAME` | `AY8910+VARIANT` | chip 0, and chip 1 on a TurboSound streamer |
| Config | `S` + 3 channels + 7 digits, or `MONO` + 7 digits | `SABC1773400` | the output and the chip clock (Hz) that the streamer uses |

**Rules**

- Each line is optional, and each line has its own form. A streamer sends the lines it knows.
  The host recognizes a line by its form and skips the lines it does not know.
- A line that is missing keeps its last known value (or the [default](#defaults)).
- The chips line has two names on a TurboSound streamer and one name on a single chip streamer.
  With one name, the streamer has no chip 1.

**Chip names**

| Name | Chip |
|---|---|
| `AY8910` | GI AY-3-8910 / AY-3-8912, Microchip AY38910 |
| `AY8930` | Microchip AY8930 (has the expanded mode) |
| `YM2149` | Yamaha YM2149F |
| `VARIANT` | a compatible clone: WF19054, JFC95101, KC89C72 and others |
| `UNKNOWN` | a chip is in the socket, but the streamer does not know its type. Use it as a compatible chip |
| `NONE` | no chip in the socket. Without chip 0 the host does not play |

### Defaults

The host uses these values for a streamer that sends no info, and for each line that the info
does not have:

| Item | Default |
|---|---|
| Type | Basic |
| Chips | one AY/YM compatible chip |
| Config | `SABC1773400`: stereo ABC, 1773400 Hz |
| High speed | none |

> [!CAUTION]
> Do not send the config command to a streamer that sent no info.

### Config command

```
SABC1773400\n
MONO1773400\n
```

| Part | Value |
|---|---|
| `S` + 3 letters | stereo: the order of the channels A, B, C from the left to the right, `ABC`, `ACB`, `BAC`, `BCA`, `CAB` or `CBA` |
| `MONO` | mono: all channels in one output |
| 7 digits | the chip clock of the track in Hz |

When the streamer gets the config, it:

1. **Resets the chips.** All registers become 0, and the chips are silent.
2. **Takes the config**, or the nearest config it can use. A Basic streamer keeps its real clock
   and its output. A stereo streamer plays `MONO` as a stereo layout, a mono streamer plays any
   layout as `MONO`: the wiring of the outputs does not change.
3. **Replies its [info](#info)** with the config it uses, within 250 ms.

The config starts a new stream. After it, the host can send only the registers that change, and
it starts from all registers at 0.

The host reads the reply and sets its output from it:

| The reply has | The host does |
|---|---|
| `MONO` | sends the channels as they are: the order has no effect on a mono output |
| the stereo layout it asked for | sends the channels in the order of the track: the streamer reorders them |
| another stereo layout | reorders the channels itself: the channel of the streamer at each position carries the channel of the track for that position |
| a clock | converts the periods of the track to the clock of the reply |
| no config line | uses its last known config (from the info at the start, or the default) |
| chip 0 `NONE` | does not play: the streamer has no chip |
| chip 1 | uses chip 1 only if the track has two chips and the line has chip 1, not `NONE` |

For example, the host asks for `SABC1773400`, and a Basic streamer with the outputs wired as ACB
replies `SACB1777777`. The streamer plays its channel C in the middle and its channel B on the
right, so the host swaps channels B and C of the track and converts the periods to 1777777 Hz.

### Frames

One frame is one packet. Send it at once:

```
FF  addr data  addr data ...      chip 0
FE  addr data  addr data ...      chip 1 (TurboSound only)
```

An example frame:

```
FF 00 1C 01 01 08 0F FE 08 00
```

| Bytes | Meaning |
|---|---|
| `FF` | a new frame, chip 0 |
| `00 1C`, `01 01` | R0, R1: the tone period of channel A |
| `08 0F` | R8: the volume of channel A is 15 |
| `FE` | chip 1 |
| `08 00` | R8: the volume of channel A is 0 |

**Rules**

- `FF` starts a frame and selects chip 0. `FE` selects chip 1. A frame has chip 0 first.
- `addr` is a register `00`-`0F`, `data` is any byte. Send only the registers that changed.
- `FF` and `FE` are markers only where an address is expected. A data byte can have any value.
- An empty frame (`FF` alone) is valid.
- A streamer without chip 1 ignores the writes to chip 1.
- Registers 14 and 15 are the I/O ports of the chip. A Basic streamer writes them. An Advanced
  streamer can ignore them.

**A byte where an address is expected**

| Byte | Meaning |
|---|---|
| `00`-`0F` | a register address, the data byte follows |
| `FF` | a new frame, chip 0 |
| `FE` | chip 1 |
| `20`-`7E` | the start of a [text line](#text-lines-in-the-stream) |
| `10`-`1F`, `7F`-`FD` | a bad address: the streamer skips all bytes until the next `FF` |

A lost byte (a frame error, an overrun) also makes the streamer skip all bytes until the next
`FF`.

**Timing**

- The host sends the frames at the frame rate of the track. The streamer does not keep time:
  the frame rate of the host is the tempo of the music.
- A streamer can write each register when it comes, or keep the frame and write it to the chips
  when the next `FF` comes (then the chips follow the frame clock of the host, one frame late).
- When no `FF` comes for 100 ms, the host has stopped: the streamer mutes the chips (volumes to
  0). If the streamer keeps the state, the next frame restores the sound.

### Text lines in the stream

- A printable byte (`20`-`7E`) where an address is expected starts a text line. `\r` or `\n`
  ends it. Thus a command can come between two frames.
- After the text, the streamer waits for `FF`.
- A text line is 16 characters at most. The streamer ignores a longer line.
- The streamer ignores a text it does not know.

> [!TIP]
> End a command with **one** byte, `\n` or `\r`. In the stream a second byte does no harm, but in
> the [PSG player](#psg-player-optional) a second byte (`\n` is `0A`) is read as a register.

### Envelope restart

> [!WARNING]
> A write of R13 (the envelope shape) restarts the envelope, also with the same value. Write R13
> only when the track restarts the envelope.

### AY8930 expanded mode

Use the expanded mode only when the chip is `AY8930`. R13 then also selects the mode and the
register bank:

| R13 bits 7-4 | Meaning |
|---|---|
| `1010` | expanded mode on, bank A |
| `1011` | expanded mode on, bank B |

Bits 3-0 are the shape of envelope A. While bank B is selected, the bank B registers use the
same addresses `00`-`0C`. All addresses in the stream stay `00`-`0F`.

The write order in a frame:

1. On a mode change, R13 first. The change clears the registers of the chip, so send all of them
   after it.
2. The bank A registers.
3. If bank B has changes: R13 with bank B, then the bank B registers.
4. Last, R13 with bank A.

> [!IMPORTANT]
> **For a track with the expanded mode, the host must ask for the stereo `ABC` or `ACB` only.**
>
> Why: the bank switches of the track are R13 writes, and each R13 write restarts envelope A. In
> the track this restart belongs to channel A. With `ABC` and `ACB`, channel A stays on chip
> channel A, and the restarts stay where the track has them. The other layouts move channel A to
> chip channel B or C, so the shape of envelope A goes to bank B (the shape of envelope B or C).
> But each bank switch still restarts the envelope of chip channel A, which now plays another
> channel of the track, and that channel gets restarts the track does not have.
>
> The protocol does not enforce this limit, and a streamer accepts any layout: the streamer gets
> the config before the track and does not know that the track uses the expanded mode. Only the
> host knows the track, so the host must apply the limit.

On a mono output nobody reorders the channels, so the limit does not apply to `MONO`.

### High speed (optional)

A streamer can offer one speed above 57600 baud in its info, for example `HS250000`. The high
speed is optional: the frames of real tracks need about 1 KB/s at most, and 57600 baud gives
5.7 KB/s.

1. The host sends the line of the info back as a command, `HS250000\n`, at 57600 baud. Then it
   sends nothing until the reply comes.
2. The streamer replies `HS250000` at 57600, waits until the line is out, and goes to the high
   speed.
3. After the reply, the host sets the open port to the high speed. It does not reopen the port.
4. The host checks the link: it sends the config command, and the info must come back at the
   high speed.
5. If something fails (no reply, no info), the host sets the port to 57600 and resets the
   streamer ([session](#session) step 2).

The high speed lasts until the next reset of the streamer. An `HS` line with a speed that the
streamer did not offer is not a command, and it gets no reply.

### PSG player (optional)

A bonus for a person at a terminal: the streamer plays a PSG file that the terminal sends as a
binary file, without a host. A host does not need the player, and a streamer can leave it out.

**Start.** The signature of a PSG file, `PSG` `1A`, where an address is expected. The text `PSG`
starts as a text line, and the byte `1A` turns it into the header of a file.

**Pacing.** The sender sends the file as fast as it can, and the streamer controls it with
XON/XOFF: `13` (XOFF) stops the sender when the buffer of the streamer is nearly full, `11` (XON)
lets it go on. The streamer plays the frames at the frame rate of the file, on its own timer. It
can wait a few frames before the first one, so that the sender fills the buffer.

**Format.**

| Bytes | Meaning |
|---|---|
| header, 16 bytes | `PSG` `1A`, the version in byte 4, the frame rate in byte 5 (version 10 and later, else 50 Hz) |
| header, 4 bytes | `PSG` `1A` and a version byte `FF`, which also opens frame 1. The frame rate is 50 Hz |
| `FF` | the next frame |
| `FE N` | N × 4 frames (`N` = 0: no frame) |
| `FD` | the end of the music |
| `R V` | a register write: `R` = `00`-`0F` chip 0, `80`-`8F` chip 1, other `R` are skipped |

**Behavior.**

- The player resets the chips at the start of each file and uses the config in use (stereo,
  clock).
- At `FD`, or when no byte comes for 100 ms (a pause in the terminal, the end of the file), the
  chips are muted. The next data plays on.
- The player stays on until the reset of the streamer. In the player a printable byte is never a
  register of a PSG file, so a text line works there too:
  - The signature of the next file starts the next file.
  - The commands of the streamer work.
  - The config command ends the player: a host is connected, and the stream goes on.
  - The `HS` command is ignored: a host starts in the stream after the reset.

## Firmware

The firmware in [firmware](firmware) is an Arduino sketch for the ATmega328P at 16 MHz. It
implements the whole [protocol](#protocol).

### Features

| Feature | AYM Streamer firmware |
|---|---|
| Type | Basic or Advanced, a [build option](#build-options) |
| High speed | `HS250000` (250000 baud is exact at 16 MHz), a build option |
| Chips | detected at the start: `AY8910`, `AY8930`, `YM2149`, `VARIANT`, `UNKNOWN`, `NONE` |
| TurboSound | detected at the start: a TurboSound adapter gives two names in the chips line. A build option, a firmware without it drives one chip only |
| Clock | Basic: the nearest divider of 16 MHz (1773400 Hz gives 16 MHz / 9 = 1777777 Hz). Advanced: any clock from 1 to 2 MHz |
| Output | the wiring is a build option: stereo ABC, stereo ACB or mono. Basic replies the wiring. Advanced plays any layout on a stereo output |
| Frames | Basic writes each register at once. Advanced writes the frame on the next `FF`, only the changed registers |
| Stop | no frame for 100 ms mutes the chips. Advanced keeps the state, Basic loses it |
| Registers 14, 15 | Basic writes them, Advanced ignores them |
| PSG player | a build option. A 256-byte buffer: XOFF at 120 bytes, XON at 60. The sender must stop within about 130 bytes after XOFF. The first frame plays 3 frames after the header |

### Saved config

The `save` [terminal command](#terminal-commands) keeps the config in use in EEPROM. At each start
the firmware applies it, or stereo ABC and the default clock (`CFG_DEF_CLOCK`) when no config is
saved. This is for hosts that send no config command: set the output and the clock once from a
terminal, and such a host plays with them. The config command of a host overrides the saved
config until the next start.

### Terminal commands

Text commands for a person at a terminal. They are not a part of the protocol, and a host must
not use them.

| Command | Reply |
|---|---|
| `info` | the [info](#info) |
| `chip` | `E6D5F1AE - AY8910`: the detection hash and the name of each chip |
| `save` | saves the config in use to EEPROM and replies it, e.g. `SACB1773400` |
| `SACB1773400` | the [config command](#config-command): sets the output and the clock, replies the info |

### Build options

The options are in [firmware.h](firmware/firmware.h). The compiler can also get each of them as a
define (`-D`), then the value in the file is not used.

| Option | Default | Values |
|---|---|---|
| `CFG_ADVANCED` | `1` | `1` Advanced, `0` Basic |
| `CFG_TURBOSOUND` | `1` | `1` one or two chips, the board is detected at the start. `0` one chip only: the chips line has one name, the writes to chip 1 are skipped |
| `CFG_OUTPUT` | `OUT_ABC` | the wiring of the chip outputs: `OUT_ABC`, `OUT_ACB` or `OUT_MONO` |
| `CFG_DEF_CLOCK` | `1773400` | the chip clock in Hz at the start, when no config is saved |
| `CFG_HIGH_SPEED` | `250000` | the high speed in baud, `0` for none. The build fails when the UART can not make the speed with an error below 2 % |
| `CFG_PSG_PLAYER` | `1` | `1` the [PSG player](#psg-player-optional) is on, `0` off |

The options that are off take no flash and no RAM:

| Build | Flash, bytes | RAM, bytes |
|---|---|---|
| Advanced, all options on | 8894 | 470 |
| Advanced, `OUT_MONO` | 8242 | 470 |
| Advanced, no high speed, no PSG player | 7730 | 445 |
| Advanced, one chip | 8250 | 400 |
| Advanced, one chip, no high speed, no PSG player | 6804 | 375 |
| Basic, all options on | 5562 | 340 |
| Basic, no high speed, no PSG player | 4246 | 315 |
| Basic, one chip | 5182 | 335 |
| Basic, one chip, no high speed, no PSG player | 3790 | 310 |

### Build and flash

The sketch uses no Arduino libraries. Arduino IDE 1.8.19 (AVR core 1.8.3) is tested.

1. Set the [build options](#build-options) in [firmware.h](firmware/firmware.h).
2. Open `firmware/firmware.ino` in the Arduino IDE. Select the board that matches the bootloader
   of the MCU (Arduino Nano or Arduino Uno: the firmware is the same) and the COM port of the
   streamer.
3. Click **Upload**. The IDE resets the MCU through the USB port, and the bootloader writes the
   firmware.

An MCU without a bootloader is programmed through the ICSP header with an ISP programmer:
Sketch → Upload Using Programmer, or Tools → Burn Bootloader first and then the steps above.

<details>
<summary><b>Build from the command line</b></summary>

From the folder of Arduino IDE 1.8.19, with its `arduino-builder`:

```bash
cd "/c/Program Files (x86)/Arduino"
mkdir -p "$TEMP/aym-build"
./arduino-builder.exe -compile -hardware hardware -tools tools-builder \
  -tools hardware/tools/avr -built-in-libraries libraries -fqbn arduino:avr:uno \
  -build-path "$(cygpath -w "$TEMP")\\aym-build" -warnings all \
  'C:\path\to\aym-streamer\firmware\firmware.ino'
```

The build prints the flash and RAM use at the end. The firmware is in
`aym-build\firmware.ino.hex`.

</details>

## Software

Programs that work with AYM Streamer.

### PSG-Tools

[PSG-Tools](https://github.com/Yevgeniy-Olexandrenko/psg-tools) supports the whole protocol: the
info, the config command, the high speed and TurboSound. Give it the index of the COM port of
the streamer:

```powershell
psg-tools-x64.exe -p 3 music\
```

The output comes from the track or from the `--chip-output` option, for example
`--chip-output Stereo ACB`. For a mono track it asks for `MONO`. For a track with the AY8930
expanded mode it asks only for ABC or ACB, as the protocol requires.

PSG-Tools also converts tracks to PSG files for the [PSG player](#psg-player-optional):

```powershell
psg-tools-x64.exe track.pt3 -o track.psg
```

### AYPlayer

AYPlayer 13.7 is in [software/AYPlayer-13.7.zip](software/AYPlayer-13.7.zip). AYPlayer (from
version 6.0) sends only frames: `FF` and registers 0-13 at 57600 8N1, without text. Choose the COM port of the streamer as its output. To play with another stereo or clock,
first set the config from a terminal and save it (see [Saved config](#saved-config)).

### Terminal (Tera Term)

A terminal gives the [terminal commands](#terminal-commands) and the
[PSG player](#psg-player-optional). Close the host before you connect the terminal: only one
program can open the port. Tera Term 5.7.1 is in
[software/teraterm-5.7.1-x64.zip](software/teraterm-5.7.1-x64.zip).

| Setting | Value |
|---|---|
| Setup → Serial port | the COM port of the streamer, 57600 baud, 8N1, flow control **Xon/Xoff** |
| Setup → Terminal | New-line Transmit: **CR** or **LF** (one byte) |
| File → Send file | option **Binary** |
| Delay type | per sendsize |
| Send size | 64 |
| Delay time | 2 ms |

To play a file, use File → Send file with the settings above. Without the send size, the USB
serial driver can send about 2 KB after XOFF, and the buffer of the streamer overflows.

> [!NOTE]
> The terminal resets the MCU when it opens the port, so the saved config applies, and a config
> set by a host before is lost.
