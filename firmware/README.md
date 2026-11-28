# AYM Streamer firmware

AYM Streamer plays a real PSG sound chip from a PC. The host streams register writes over a USB
serial port; the firmware writes them to one or two chips (AY-3-8910/8912, YM2149F, AY8930), and
the analog output of the chips goes to a stereo jack.

This document describes the serial protocol for host developers. You can add streamer support to
a host with it alone, without the firmware sources.

**Contents**

- [Serial protocol](#serial-protocol)
  - [Overview](#overview)
  - [Minimal compatible exchange](#minimal-compatible-exchange)
  - [Link](#link)
  - [Session](#session)
  - [Info](#info)
  - [Defaults](#defaults)
  - [Config command](#config-command)
  - [High speed](#high-speed)
  - [Frames](#frames)
  - [Envelope and AY8930 expanded mode](#envelope-and-ay8930-expanded-mode)
  - [Basic and Advanced](#basic-and-advanced)
  - [PSG player](#psg-player)
  - [Terminal commands](#terminal-commands)

## Serial protocol

### Overview

The protocol is one byte stream in each direction:

- **Frames** (binary) carry the register writes, one packet per frame of the track.
- **Text lines** (ASCII) between the frames carry the commands of the host and the replies of
  the streamer: the [info](#info), the [config command](#config-command) and the
  [high speed](#high-speed) command.

All text is optional. A host that sends only frames works with the streamer, and a host works
with a streamer that sends no text: it then uses the [defaults](#defaults).

### Minimal compatible exchange

The simplest exchange has frames only, in both directions nothing else: the host sends frames,
the streamer sends nothing. This is the common ground of simple hosts and simple streamers, and
the AYM Streamer keeps it working.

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

- Without the config command nothing resets the chips between two tracks: send all registers
  0-13 in the first frame of a track.
- The stereo is ABC and the clock is 1773400 Hz (the [defaults](#defaults)): the host converts
  the periods of the track to this clock itself.
- The last `FF` makes the Advanced streamer write the silent frame at once (it writes a frame
  when the next `FF` comes). Without it, the streamer mutes the chips after 100 ms.

**Streamer**

- Opens the serial port at 57600 8N1.
- Reads `FF`, then `address, data` pairs, and writes each pair to the chip.
- Skips the bytes up to the next `FF` after a bad address.
- Sends nothing: the host then uses the [defaults](#defaults) and sends no text.

### Link

| Parameter | Value |
|---|---|
| Port | USB serial (CH340N), **57600 baud, 8N1**, no flow control |
| High speed | **250000 baud**, on request (see [High speed](#high-speed)) |
| Text lines | ASCII. The streamer ends a line with `\r\n`; the host ends it with **one** `\n` or `\r` |
| Reset | the RTS line resets the MCU (through a capacitor, as on an Arduino board); DTR is not used |
| Start time | about 1-2 s after the reset (bootloader, chip detection) |

> [!IMPORTANT]
> The streamer always starts at 57600 baud, also after it used the high speed.

### Session

1. Open the port at 57600 8N1 with DTR and RTS off.
2. Reset the MCU: RTS off, wait 20 ms, RTS on, wait 20 ms, RTS off. The falling edge of RTS#
   resets the MCU.
3. Read the [info](#info) for up to 3 s. If no info comes, use the [defaults](#defaults) and
   send no text.
4. Optional: if the info has an `HS…` line, go to the [high speed](#high-speed).
5. Before each track, send the [config command](#config-command) and read the info that comes
   back.
6. Send one [frame](#frames) for each frame of the track, at the frame rate of the track.
7. Before you close the port, send a silent frame.

> [!WARNING]
> Do not reopen the port during a session. A reopen can toggle RTS and reset the MCU, and the
> streamer then loses the high speed and the config.

### Info

The streamer sends its info when it starts (that is, after the reset of step 2) and as the reply
to the config command. The info is one burst of lines: read until no byte comes for 50 ms.

```
Advanced
HS250000
AY8910+VARIANT
ABC1773400
```

| Line | Form | Example | Meaning |
|---|---|---|---|
| Type | `Advanced` or `Basic` | `Advanced` | the firmware type, see [Basic and Advanced](#basic-and-advanced) |
| High speed | `HS` + baud | `HS250000` | the streamer can go to this speed |
| Chips | `NAME` or `NAME+NAME` | `AY8910+VARIANT` | chip 0, and chip 1 on a TurboSound board |
| Config | 3 channels + 7 digits | `ABC1773400` | the stereo and the chip clock (Hz) that the streamer uses |

**Rules**

- Each line is optional, and each line has its own form. Recognize a line by its form, and skip
  the lines you do not know.
- A line that is missing keeps its last known value (or the [default](#defaults)).
- The chips line has two names on a TurboSound board and one name on a single chip board. With
  one name, the streamer never has chip 1.

**Chip names**

| Name | Chip |
|---|---|
| `AY8910` | GI AY-3-8910 / AY-3-8912, Microchip AY38910 |
| `AY8930` | Microchip AY8930 (has the expanded mode) |
| `YM2149` | Yamaha YM2149F |
| `VARIANT` | a compatible clone: WF19054, JFC95101, KC89C72 and others |
| `NONE` | no chip in the socket |
| `Unknown` | a chip that the firmware does not know; use it as a compatible AY |

### Defaults

Use these values for a streamer that sends no info, and for each line that the info does not
have:

| Item | Default |
|---|---|
| Chips | one AY/YM compatible chip |
| Config | `ABC1773400`: stereo ABC, 1773400 Hz |
| High speed | none |

> [!CAUTION]
> Do not send the config command to a streamer that sent no info.

### Config command

```
ABC1773400\n
```

| Part | Value |
|---|---|
| 3 letters | the order of the channels A, B, C from the left to the right: `ABC`, `ACB`, `BAC`, `BCA`, `CAB`, `CBA` |
| 7 digits | the chip clock of the track in Hz |

When the streamer gets the config, it:

1. **Resets the chips.** All registers become 0, and the chips are silent.
2. **Takes the config**, or the nearest config it can use.
3. **Replies its [info](#info)** with the config it uses, within a few ms (read for up to 250 ms).

The config starts a new stream. After it, the host can send only the registers that change, and
it starts from all registers at 0.

The host reads the reply and sets its output from it:

| The reply has | The host does |
|---|---|
| the config line with the stereo it sent | sends the channels in the order of the track: the streamer reorders them |
| the config line with another stereo | reorders the channels itself, to the stereo of the reply |
| the config line with a clock | converts the periods of the track to the clock of the reply |
| no config line | uses its last known config (from the info at the start, or the default) |
| the chips line | uses chip 1 only if the track has two chips and the line has chip 1, not `NONE` |

### High speed

When the info has `HS250000`, the host can go to 250000 baud. It is optional: the frames of real
tracks need about 1 KB/s at most, and 57600 baud gives 5.7 KB/s.

1. Send `HS250000\n` at 57600 baud, and then send nothing until the reply comes.
2. The streamer replies `HS250000` at 57600, waits until the line is out, and goes to 250000.
3. After the reply, set the open port to 250000. Do not reopen the port.
4. Check the link: send the config command. The info must come back at 250000.
5. If something fails (no reply, no info), set the port to 57600 and reset the MCU
   ([session](#session) step 2).

The high speed lasts until the next MCU reset. An `HS` line with another speed is not a command
for this streamer, and it gets no reply.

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
- `addr` is a register `00`-`0F`; `data` is any byte. Send only the registers that changed.
- `FF` and `FE` are markers only where an address is expected. A data byte can have any value.
- An empty frame (`FF` alone) is valid.
- A chip that the board does not have (chip 1 on a single chip board) ignores its writes.

**A byte where an address is expected**

| Byte | Meaning |
|---|---|
| `00`-`0F` | a register address, the data byte follows |
| `FF` | a new frame, chip 0 |
| `FE` | chip 1 |
| `20`-`7E` | the start of a text line (a command) |
| `10`-`1F`, `7F`-`FD` | a bad address: the streamer skips all bytes until the next `FF` |

- **Text.** A text line ends with `\r` or `\n`; after it the streamer waits for `FF`. A text line
  is 16 characters at most: a longer line is ignored. Thus a command can come between two frames.
- **Lost bytes.** A lost byte (a frame error, an overrun) also makes the streamer skip all bytes
  until the next `FF`.

> [!TIP]
> End a command with **one** byte, `\n` or `\r`. In the stream a second byte does no harm, but in
> the [PSG player](#psg-player) a second byte (`\n` is `0A`) is read as a register address.

**Timing**

- The Advanced streamer writes a frame to the chips when the next `FF` comes. Thus the chips
  follow the frame clock of the host, one frame late. Basic writes each register when it comes.
- If no `FF` comes for 100 ms, the streamer mutes the chips (volumes to 0). Advanced keeps its
  state, so the next frame restores the sound. Basic does not.
- Registers 14 and 15 (I/O ports) are written by Basic and ignored by Advanced.

### Envelope and AY8930 expanded mode

> [!WARNING]
> A write of R13 (the envelope shape) restarts the envelope, also with the same value. Write R13
> only when the track restarts the envelope.

The AY8930 expanded mode (only when the chip is `AY8930`):

| R13 bits 7-4 | Meaning |
|---|---|
| `1010` | expanded mode on, bank A |
| `1011` | expanded mode on, bank B |

Bits 3-0 are the shape of envelope A. While bank B is selected, the bank B registers use the
same addresses `00`-`0C`.

The write order in a frame:

1. On a mode change, R13 first. The change clears the registers of the chip, so send all of them
   after it.
2. The bank A registers.
3. If bank B has changes: R13 with bank B, then the bank B registers.
4. Last, R13 with bank A.

Each of these R13 writes restarts envelope A. For a track with the expanded mode, use the stereo
`ABC` or `ACB` only: the other layouts move channel A to another output channel, and each bank
switch then restarts the envelope of that channel.

### Basic and Advanced

The streamer has two firmware types. The [info](#info) tells the host which one it talks to.

| | Basic | Advanced |
|---|---|---|
| Registers | written at once, as they come | kept; the frame is written on the next `FF`, only the changes |
| Clock | the nearest divider of 16 MHz (e.g. 1773400 → 1777777); the host converts the periods | any clock 1-2 MHz; the streamer converts the periods |
| Stereo | always ABC (the chip outputs as wired) | any layout; the streamer reorders the channels |
| Config reply | `ABC` + the real clock | the stereo and the clock that were sent (clock limited to 1-2 MHz) |
| Silence after 100 ms | volumes to 0, the state is lost | volumes to 0, the state is kept |
| AY8930 | registers as they come | expanded mode banks, pure envelope fix |

> [!NOTE]
> The host handles both types in the same way: it sends the config and follows the reply. The
> reply of Basic has `ABC` and the real clock, and the host converts the track to them.

### PSG player

The streamer can play a PSG file that a terminal sends, without a host. This is a part of the
protocol, but a host does not need it.

- **Start:** the bytes `PSG` `1A` (the PSG signature) where an address is expected.
- **Pacing:** the streamer plays the frames at the frame rate of the file and controls the
  sender with XON/XOFF: `13` (XOFF) when 120 bytes are in its buffer, `11` (XON) at 60. The
  sender must stop within about 130 bytes after XOFF.
- **Pause:** at `FD` or when no byte comes for 100 ms (a pause in the terminal, the end of the
  file), the chips are muted. The next data plays on.
- **End:** the player stays on until the MCU reset. The signature of the next file starts it
  again, and the [terminal commands](#terminal-commands) work. The config command ends it (a host
  is connected). The `HS` command is ignored.

<details>
<summary><b>PSG file format</b></summary>

| Bytes | Meaning |
|---|---|
| header, 16 bytes | `PSG` `1A`, the version in byte 4, the frame rate in byte 5 (version 10 and later; else 50 Hz) |
| header, 4 bytes | `PSG` `1A` and a version byte `FF`, which also opens frame 1; 50 Hz |
| `FF` | the next frame |
| `FE N` | N × 4 frames (`N` = 0: no frame) |
| `FD` | the end of the music |
| `R V` | a register write: `R` = `00`-`0F` chip 0, `80`-`8F` chip 1; other `R` are skipped |

</details>

<details>
<summary><b>Terminal settings (example: Tera Term)</b></summary>

| Setting | Value |
|---|---|
| Serial port | 57600 baud, 8N1, flow control **Xon/Xoff** |
| File → Send file | option **Binary** |
| Delay type | per sendsize |
| Send size | 64 |
| Delay time | 2 ms |

Without the send size, the USB serial driver can send about 2 KB after XOFF, and the buffer of
the streamer overflows.

</details>

### Terminal commands

Text commands for a person at a terminal. They are not a part of the protocol.

> [!IMPORTANT]
> A host must not use these commands. All the information a host needs comes in the
> [info](#info).

| Command | Reply |
|---|---|
| `info` | the [info](#info) |
| `chip` | `E6D5F1AE - AY8910`: the detection hash and the name of each chip of the board |
| `save` | saves the config in use to EEPROM and replies it; the streamer applies it at each start |

A text line is 16 characters at most; a longer line is ignored.
