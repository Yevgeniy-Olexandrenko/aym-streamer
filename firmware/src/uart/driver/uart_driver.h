#pragma once

#include <stdint.h>
#include "../../../firmware.h"

// interrupts
#define disable_interrupts() uint8_t sreg = SREG; cli();
#define restore_interrupts() SREG = sreg;

namespace UART
{
	// USART0: the RX interrupt puts the bytes into a ring buffer, the main
	// loop takes them with Read while it works with the chips. Write waits
	// for the transmitter, it is used only for short replies.
	namespace Driver
	{
		// the speed after the start, and the high speed (CFG_HIGH_SPEED)
		constexpr uint32_t BAUD    = 57600;
		constexpr uint32_t BAUD_HS = CFG_HIGH_SPEED;

		// start the receiver and the transmitter at BAUD 8N1
		void Open();

		#if CFG_HIGH_SPEED
		// go to BAUD_HS after the last byte of Write is sent,
		// call it after a Write only (it waits for that byte)
		void SetHighSpeed();
		#endif

		// send one byte, wait while the transmit buffer is full
		void Write(uint8_t data);

		// take the next received byte, false when the buffer is empty
		bool Read(uint8_t &data);

		// count of the lost bytes (frame error, overrun, buffer full),
		// it wraps after 255: compare it with the last value
		uint8_t GetErrors();

		#if CFG_PSG_PLAYER
		// XON/XOFF for a sender that is faster than the main loop:
		// the RX ISR sends XOFF when the buffer is nearly full, Read
		// sends XON when it drains
		void SetFlowControl(bool on);
		#endif
	}
}
