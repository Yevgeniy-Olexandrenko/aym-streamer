#include "uart_parser.h"
#include "uart_text.h"
#include "../driver/uart_driver.h"
#include <avr/io.h>

namespace UART
{
	// Timer1 counts at F_CPU / 1024 (64 us at 16 MHz, it wraps after 4.2 s).
	// No frame for 100 ms (5 frames at 50 Hz) is a stop of the host.
	static constexpr uint16_t FRAME_TIMEOUT = uint16_t(uint32_t(F_CPU) / 1024 / 10);

	void Parser::Start()
	{
		// Timer1 in normal mode counts freely, no interrupts: the main loop
		// reads TCNT1, no ISR uses the 16-bit registers of Timer1
		TCCR1A = 0;
		TCCR1B = (1 << CS12 | 1 << CS10); // clock F_CPU / 1024
		TIMSK1 = 0;

		Driver::Open();
		m_errors = Driver::GetErrors();
	}

	Parser::Event Parser::Next()
	{
		uint8_t data;
		while (Driver::Read(data))
		{
			// a lost byte breaks the pairs: skip to the next frame,
			// the player has no sync byte and goes on
			uint8_t errors = Driver::GetErrors();
			if (errors != m_errors)
			{
				m_errors = errors;
#if CFG_PSG_PLAYER
				if (!m_player)
#endif
				m_state = State::Marker;
			}

#if CFG_PSG_PLAYER
			m_waiting = false;
			m_muted = false;
#endif
			Event event = parse_byte(data);
			if (event != Event::None) return event;
		}

#if CFG_PSG_PLAYER
		if (m_player)
		{
			// the player waits for a byte: no byte for 100 ms
			// is a pause or the end of the file, mute once
			uint16_t time = TCNT1;
			if (!m_waiting)
			{
				m_waiting = true;
				m_wait_time = time;
			}
			else if (!m_muted && uint16_t(time - m_wait_time) >= FRAME_TIMEOUT)
			{
				m_muted = true;
				return Event::PlayMute;
			}
			return Event::None;
		}
#endif

		if (m_playing && uint16_t(TCNT1 - m_frame_time) >= FRAME_TIMEOUT)
		{
			m_state = State::Marker;
			m_playing = false;
			return Event::Timeout;
		}
		return Event::None;
	}

	Parser::Event Parser::parse_byte(uint8_t data)
	{
		if (m_state == State::Text) return parse_text_byte(data);
#if CFG_PSG_PLAYER
		if (m_state >= State::Header) return parse_play(data);
#endif

		if (m_state == State::Data)
		{
			m_data = data;
			m_state = State::Address;
			return Event::Register;
		}

		if (data == 0xFF)
		{
			m_state = State::Address;
			m_playing = true;
			m_frame_time = TCNT1;
			return Event::Frame;
		}

		if (is_printable(data))
		{
			// a printable char is never an address
			start_text(data);
		}
		else if (m_state == State::Address)
		{
			if (data == 0xFE) return Event::Chip1;
			if (data < 0x10)
			{
				m_addr = data;
				m_state = State::Data;
			}
			else m_state = State::Marker;
		}
		return Event::None;
	}

	void Parser::start_text(uint8_t data)
	{
		m_text[0] = data;
		m_length = 1;
		m_state = State::Text;
	}

	Parser::Event Parser::parse_text_byte(uint8_t data)
	{
		// the stream or the player goes on after the text
#if CFG_PSG_PLAYER
		const State next = (m_player ? State::PlayAddr : State::Marker);
#else
		const State next = State::Marker;
#endif
		if (data == '\r' || data == '\n')
		{
			m_state = next;
			Event event = parse_text();

#if CFG_PSG_PLAYER
			// the config in the player comes from a host:
			// back to the stream of the host
			if (event == Event::Config && m_player) leave_play();
#endif
			return event;
		}
		if (is_printable(data))
		{
			// a too long text is not a command
			if (m_length < TEXT_SIZE) m_text[m_length++] = data;
			else m_length = 0xFF;
			return Event::None;
		}
#if CFG_PSG_PLAYER
		if (data == 0x1A && m_length == 3 &&
			m_text[0] == 'P' && m_text[1] == 'S' && m_text[2] == 'G')
		{
			// the signature of a PSG file, the header goes on
			m_state = State::Header;
			m_length = 4;
			return Event::None;
		}
#endif

		// another byte ends the text, parse it again
		m_state = next;
		return parse_byte(data);
	}

	Parser::Event Parser::parse_text()
	{
		// 0xFF: the text was too long
		if (m_length > TEXT_SIZE) return Event::None;
		if (parse_config()) return Event::Config;
#if CFG_HIGH_SPEED
		if (parse_speed()) return Event::HighSpeed;
#endif

		m_text[m_length] = '\0';
		return Event::Text;
	}

	bool Parser::parse_config()
	{
		// 'SABC1773400': stereo, the order of the channels from the left
		// to the right, or 'MONO1773400'; then the clock in Hz
		if (m_length != 11) return false;

		uint32_t clock = 0;
		for (uint8_t i = 4; i < 11; ++i)
		{
			uint8_t digit = m_text[i] - '0';
			if (digit > 9) return false;
			clock = clock * 10 + digit;
		}

		Output output = Output::MONO;
		if (m_text[0] == 'S')
		{
			uint8_t a = m_text[1] - 'A';
			uint8_t b = m_text[2] - 'A';
			uint8_t c = m_text[3] - 'A';
			if (a > 2 || b > 2 || c > 2 || a == b || a == c || b == c) return false;

			// ABC, ACB, BAC, BCA, CAB, CBA: two values for each first channel
			output = Output(2 * a + (b > c));
		}
		else if (m_text[0] != 'M' || m_text[1] != 'O' || m_text[2] != 'N' || m_text[3] != 'O') return false;

		m_config.output = output;
		m_config.clock = PSG::Clock(clock);
		return true;
	}

#if CFG_HIGH_SPEED
	bool Parser::parse_speed()
	{
		// 'HS250000', the high speed of the streamer only: another
		// speed is a text that the streamer does not know
		m_text[m_length] = '\0';
		return !strcmp_P(m_text, HIGH_SPEED_P);
	}

	void Parser::SetHighSpeed()
	{
		Driver::SetHighSpeed();
	}
#endif

#if CFG_PSG_PLAYER
	Parser::Event Parser::parse_play(uint8_t data)
	{
		switch (m_state)
		{
		case State::Header:
			// byte 4 is the version, byte 5 the frame rate (version 10
			// and later). A version 0xFF is a header of 4 bytes, then
			// this 0xFF opens frame 1: the player starts at it.
			if (m_length == 4)
			{
				if (data == 0xFF)
				{
					m_rate = 50;
					return start_play();
				}
				m_data = data;
			}
			else if (m_length == 5)
			{
				m_rate = (m_data >= 10 && data ? data : 50);
			}
			if (++m_length == 16) return start_play();
			break;

		case State::PlayAddr:
			// a printable char is never an address of a PSG file:
			// a command, or the signature of the next file
			if (is_printable(data)) start_text(data);
			else if (data == 0xFF)
			{
				m_frames = 1;
				return Event::PlayFrame;
			}
			else if (data == 0xFE) m_state = State::PlaySkip;
			else if (data == 0xFD) return Event::PlayMute;
			else
			{
				m_addr = data;
				m_state = State::PlayData;
			}
			break;

		case State::PlayData:
			// 0x00-0x0F chip 0, 0x80-0x8F chip 1, the other
			// registers are of other devices (MSX): skip them
			m_state = State::PlayAddr;
			if (m_addr & 0x70) break;
			m_chip = (m_addr >> 7);
			m_addr &= 0x0F;
			m_data = data;
			return Event::Register;

		default: // State::PlaySkip
			// 0xFE 0 opens no frame, the frame goes on
			m_state = State::PlayAddr;
			if (data)
			{
				m_frames = uint16_t(data) * 4;
				return Event::PlayFrame;
			}
			break;
		}
		return Event::None;
	}

	Parser::Event Parser::start_play()
	{
		// the frame timeout of the stream does not work in the player
		m_state = State::PlayAddr;
		m_player = true;
		m_playing = false;
		m_waiting = false;
		m_muted = false;
		Driver::SetFlowControl(true);
		return Event::Play;
	}

	void Parser::leave_play()
	{
		m_state = State::Marker;
		m_player = false;
		Driver::SetFlowControl(false);
	}
#endif
}
