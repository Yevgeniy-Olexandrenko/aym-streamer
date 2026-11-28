#pragma once

#include <stdint.h>

// the high speed, a number for the text 'HS250000' of the protocol
#define UART_BAUD_HS 250000

namespace UART
{
	// USART0: the RX interrupt puts the bytes into a ring buffer, the main
	// loop takes them with Read while it works with the chips. Write waits
	// for the transmitter, it is used only for short replies.
	namespace Driver
	{
		// the speed after the start and the high speed: 16 MHz / 8
		// divides 250000 without an error, 115200 has an error of 2%
		constexpr uint32_t BAUD    = 57600;
		constexpr uint32_t BAUD_HS = UART_BAUD_HS;

		// start the receiver and the transmitter at BAUD 8N1
		void Open();

		// take the next received byte, false when the buffer is empty
		bool Read(uint8_t &data);

		// count of the lost bytes (frame error, overrun, buffer full),
		// it wraps after 255: compare it with the last value
		uint8_t GetErrors();

		// send one byte, wait while the transmit buffer is full
		void Write(uint8_t data);

		// XON/XOFF for a sender that is faster than the main loop:
		// the RX ISR sends XOFF when the buffer is nearly full, Read
		// sends XON when it drains
		void SetFlowControl(bool on);

		// go to BAUD_HS after the last byte of Write is sent,
		// call it after a Write only (it waits for that byte)
		void SetHighSpeed();
	}
}
