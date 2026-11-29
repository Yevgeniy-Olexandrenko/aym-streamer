#pragma once

#include "psg_config.h"
#include "../../../firmware.h"

namespace UART
{
	// The stream of the host: each frame is one packet, 0xFF (chip 0)
	// and for TurboSound 0xFE (chip 1), each followed by the 'addr, data'
	// pairs of the changed registers. Addresses are 0x00-0x0F, so 0xFF
	// and 0xFE are markers only where an address is expected.
	//
	// A printable char where an address is expected starts a text,
	// '\r' or '\n' ends it. The config command 'SABC1773400' or
	// 'MONO1773400' sets the output and the clock. The speed command
	// 'HS250000' asks for the high speed of the streamer. Other texts
	// are the terminal commands of the streamer, they are not a part
	// of the protocol.
	//
	// The text 'PSG' with 0x1A starts the player: a PSG file of psg-tools
	// (a header of 16 or 4 bytes, then 0xFF a frame, 0xFE N N * 4 frames,
	// 0xFD the end, 'R V' a register: 0x00-0x0F chip 0, 0x80-0x8F chip 1).
	// The sender is paced by XON/XOFF. 0xFD, or no byte for 100 ms while
	// the player waits for one (a pause, the end), mutes the chips. The
	// player stays on until the MCU reset. A printable char is never an
	// address of a PSG file: in the player it starts a text too, so the
	// next file and the commands work. The config command comes from a
	// host: it ends the player, the stream of the host goes on.
	class Parser
	{
	public:
		enum class Event : uint8_t
		{
			None,      // no more received bytes
			Frame,     // 0xFF: a new frame, chip 0
			Chip1,     // 0xFE: chip 1
			Register,  // a register: GetAddr, GetData, player: GetChip
			Config,    // the config command: GetConfig
			HighSpeed, // the speed command with the high speed of the streamer
			Text,      // other text command: GetText
			Timeout,   // no frame for 100 ms
			Play,      // the player starts a file: GetFrameRate
			PlayFrame, // the player frame ends, the next is GetFrames later
			PlayMute   // the player has no data: a pause or the end
		};

		// open the UART and start the frame timer
		void Start();

		// take the next event from the received bytes
		Event Next();

		uint8_t     GetAddr()   const { return m_addr; }
		uint8_t     GetData()   const { return m_data; }
		const char* GetText()   const { return m_text; }
#if CFG_PSG_PLAYER
		uint8_t     GetChip()   const { return m_chip; }
		uint8_t     GetFrameRate() const { return m_rate; }
		uint16_t    GetFrames() const { return m_frames; }
#endif

		// the output and the clock of the config command
		const psg_config_t& GetConfig() const { return m_config; }

#if CFG_HIGH_SPEED
		// go to the high speed after the reply to the speed command
		void SetHighSpeed();
#endif

	private:
		Event parse_byte(uint8_t data);
		void  start_text(uint8_t data);
		Event parse_text_byte(uint8_t data);
		Event parse_text();
		bool  parse_config();
#if CFG_HIGH_SPEED
		bool  parse_speed();
#endif
#if CFG_PSG_PLAYER
		Event parse_play(uint8_t data);
		Event start_play();
		void  leave_play();
#endif

		static bool is_printable(uint8_t data) { return (data >= 0x20 && data < 0x7F); }

	private:
		enum class State : uint8_t
		{
			Marker,  // wait for 0xFF after a start, an error or a timeout
			Address, // wait for a marker, an address or a text
			Data,    // wait for the data of the address
			Text,    // wait for the end of the text

			// the player, from Header on
			Header,  // the header of the PSG file
			PlayAddr,// wait for a marker or a register
			PlayData,// wait for the data of the register
			PlaySkip // wait for N of 0xFE N
		};

		static constexpr uint8_t TEXT_SIZE = 16;

		State       m_state{ State::Marker };
		uint8_t     m_addr{ 0 };
		uint8_t     m_data{ 0 };
		uint8_t     m_errors{ 0 };      // last error count of the driver
		bool        m_playing{ false }; // frames come, the chips sound
		uint16_t    m_frame_time{ 0 };  // Timer1 count at the last frame
		uint8_t     m_length{ 0 };      // 0xFF when the text is too long
		char        m_text[TEXT_SIZE + 1];
		psg_config_t m_config{ Output::ABC, PSG::Clock::F_DEF };

#if CFG_PSG_PLAYER
		// the player
		bool        m_player{ false };  // the player is on
		uint8_t     m_chip{ 0 };        // chip of the register
		uint8_t     m_rate{ 50 };       // frames per second
		uint16_t    m_frames{ 1 };      // frames to the next frame
		bool        m_waiting{ false }; // no byte at the last Next
		bool        m_muted{ false };   // PlayMute is sent for this wait
		uint16_t    m_wait_time{ 0 };   // Timer1 count when the wait began
#endif
	};
}
