#pragma once

// The build options of the firmware. The compiler can also get each of
// them (-D), then the value here is not used.

// The PSG model: 1 Advanced (processes the stream before the chip), 0 Basic
// (writes the registers to the chip as they come).
#ifndef CFG_ADVANCED
#define CFG_ADVANCED 1
#endif

// 1: one or two chips, the TurboSound board is detected at the start.
// 0: one chip only, the model works without the TurboSound layer.
#ifndef CFG_TURBOSOUND
#define CFG_TURBOSOUND 1
#endif

// The wiring of the chip outputs to the audio jack, from the left to the
// right. The values are those of UART::Output.
#define OUT_ABC  0 // A left, B to both sides, C right (AYM Streamer)
#define OUT_ACB  1 // A left, C to both sides, B right
#define OUT_MONO 6 // all channels to one output
#ifndef CFG_OUTPUT
#define CFG_OUTPUT OUT_ABC
#endif

// The chip clock in Hz at the start, when no config is saved in EEPROM.
#ifndef CFG_DEF_CLOCK
#define CFG_DEF_CLOCK 1773400
#endif

// The high speed in baud that the host can ask for, 0 for none. The UART
// makes F_CPU / 8 / N: at 16 MHz 250000 baud is exact, 115200 is not.
#ifndef CFG_HIGH_SPEED
#define CFG_HIGH_SPEED 250000
#endif

// 1: the PSG player, a terminal sends a PSG file and the streamer plays it.
#ifndef CFG_PSG_PLAYER
#define CFG_PSG_PLAYER 1
#endif
