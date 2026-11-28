#pragma once

#include "uart_parser.h"
#include "uart_text.h"
#include "frame_timer.h"
#include "../../psg/model/psg_turbosound.h"
#include "../../../firmware.h"

static_assert(OUT_ABC == uint8_t(UART::Output::ABC) && OUT_ACB == uint8_t(UART::Output::ACB) &&
	OUT_MONO == uint8_t(UART::Output::MONO), "OUT_* must be the values of UART::Output");
static_assert(CFG_OUTPUT == OUT_ABC || CFG_OUTPUT == OUT_ACB || CFG_OUTPUT == OUT_MONO,
	"CFG_OUTPUT must be OUT_ABC, OUT_ACB or OUT_MONO");

namespace UART
{
	// The host stream and the PSG player to the chips of Basic or of
	// Advanced model: the TurboSound chips, or one chip of the model
	// without the TurboSound layer (CFG_TURBOSOUND).
	template<class PSGModel>
	class Protocol
	{
	public:
#if CFG_TURBOSOUND
		using psg_t = PSG::TurboSound<PSGModel>;
#else
		using psg_t = PSGModel;
#endif
		using TextHandler = void (*)(const char* text);

		// the handler gets the text commands that are not the config
		void Start(TextHandler handler = nullptr)
		{
			m_handler = handler;
			m_parser.Start();
		}

		// handle the received bytes and the frame timeout
		void Process(psg_t& psg)
		{
#if CFG_PSG_PLAYER
			if (m_play)
			{
				play(psg);
				return;
			}
#endif
			stream(psg);
		}

		// Apply a config as the config command does, without a reply.
		// The config starts a new stream: the reset clears the registers
		// of the last stream, a host can send only the changed ones.
		static void SetConfig(psg_t& psg, const psg_config_t& config)
		{
			psg.Reset();
			psg.SetClock(config.clock);
			set_output(psg, config.output);
		}

		// The config the chips use: Advanced clamps the clock to 1-2 MHz,
		// Basic plays on the real clock with the outputs as wired.
		static psg_config_t GetConfig(psg_t& psg)
		{
			return psg_config_t{ get_output(psg), psg.GetClock() };
		}

		// the chips of the board: 2 on a TurboSound board, else 1
		static uint8_t GetChips(psg_t& psg)
		{
#if CFG_TURBOSOUND
			return (psg.GetBoard() == PSG::Board::TurboSound ? 2 : 1);
#else
			(void)psg;
			return 1;
#endif
		}

		// the type of a chip, the selected chip is kept
		static PSG::ChipId GetChipId(psg_t& psg, uint8_t chip)
		{
#if CFG_TURBOSOUND
			const uint8_t selected = psg.GetSelected();
			psg.Select(chip);
			const PSG::ChipId chipid = psg.GetChipId();
			psg.Select(selected);
			return chipid;
#else
			(void)chip;
			return psg.GetChipId();
#endif
		}

		// The info of the streamer, sent when the port opens (the MCU
		// starts) and as the reply to the config command, 4 lines: the
		// type, the high speed 'HS250000' (when CFG_HIGH_SPEED is on), the
		// chips (chip 0 + chip 1 on a TurboSound board, chip 0 only on a
		// single chip board), the config in use 'SABC1773400'.
		static void SendInfo(psg_t& psg)
		{
			WriteText(is_advanced() ? PSTR("Advanced") : PSTR("Basic"));
			WriteLineEnd();
#if CFG_HIGH_SPEED
			WriteHighSpeed();
			WriteLineEnd();
#endif

			// TurboSound 'AY8910+VARIANT', a single chip 'AY8930'
			const uint8_t chips = GetChips(psg);
			for (uint8_t chip = 0; chip < chips; ++chip)
			{
				if (chip) WriteText(PSTR("+"));
				WriteChipName(GetChipId(psg, chip));
			}
			WriteLineEnd();

			WriteConfig(GetConfig(psg));
			WriteLineEnd();
		}

	private:
		// the stream of the host
		void stream(psg_t& psg)
		{
			using Event = Parser::Event;
			for (;;)
			{
				switch (m_parser.Next())
				{
				case Event::None:
					return;

				case Event::Frame:
					// a new frame starts at the time of the host frame
					// timer: write the previous frame to the chips
					commit(psg);
					select(psg, 0);
					break;

				case Event::Chip1:
					select(psg, 1);
					break;

				case Event::Register:
					set_register(psg, m_parser.GetAddr(), m_parser.GetData());
					break;

				case Event::Config:
					SetConfig(psg, m_parser.GetConfig());
					SendInfo(psg);
					break;

#if CFG_HIGH_SPEED
				case Event::Speed:
					set_speed();
					break;
#endif

				case Event::Text:
					if (m_handler) m_handler(m_parser.GetText());
					break;

				case Event::Timeout:
					// the host stopped: mute the chips. Advanced keeps the
					// state, the next frame of the host restores it
					psg.Mute();
					break;

#if CFG_PSG_PLAYER
				case Event::Play:
					start_play(psg);
					return;
#endif

				default:
					break;
				}
			}
		}

#if CFG_PSG_PLAYER
		// The player: the registers of a frame go to the model at once,
		// the frame is committed on its tick. When its bytes are late,
		// the tick waits for them. The next frame is parsed after the
		// commit and after the empty frames of 0xFE N.
		void play(psg_t& psg)
		{
			using Event = Parser::Event;
			while (!m_ready && !m_hold)
			{
				Event event = m_parser.Next();
				if (event == Event::None) break;
				switch (event)
				{
				case Event::Register:
					select(psg, m_parser.GetChip());
					set_register(psg, m_parser.GetAddr(), m_parser.GetData());
					break;

				case Event::PlayFrame:
					m_ready = true;
					m_next = m_parser.GetFrames();
					break;

				case Event::PlayMute:
					// a pause or the end: Advanced keeps the
					// state, the next frame of the file restores it
					psg.Mute();
					break;

				case Event::Play:
					// the next file
					start_play(psg);
					break;

				case Event::Text:
					if (m_handler) m_handler(m_parser.GetText());
					break;

				case Event::Speed:
					// ignored: the speed command is for a host, and a host
					// starts in the stream after the MCU reset
					break;

				case Event::Config:
					// a host: the parser is back to its stream
					m_play = false;
					SetConfig(psg, m_parser.GetConfig());
					SendInfo(psg);
					return;

				default:
					break;
				}
			}

			// a late frame plays at once, the ticks start again from it
			// (Timer1 wraps after 4.2 s, a long pause must not wait for it)
			if (!m_late && !m_timer.IsDue()) return;
			if (m_hold)
			{
				m_hold--;
				m_timer.Next();
			}
			else if (m_ready)
			{
				commit(psg);
				m_ready = false;
				m_hold = m_next - 1;
				if (m_late) m_timer.Restart();
				else m_timer.Next();
				m_late = false;
			}
			else m_late = true;
		}

		void start_play(psg_t& psg)
		{
			// a known state for the file, the config stays;
			// 3 frames of time let the sender fill the buffer
			psg.Reset();
			m_play = true;
			m_ready = false;
			m_late = false;
			m_hold = 0;
			m_timer.Start(m_parser.GetFrameRate(), 3);
		}
#endif

#if CFG_HIGH_SPEED
		// The speed command: the streamer replies the same line at the
		// old speed and goes to the high speed, the host follows it.
		void set_speed()
		{
			WriteHighSpeed();
			WriteLineEnd();
			m_parser.SetHighSpeed();
		}
#endif

		// the chip for the next registers; with one chip (no TurboSound)
		// the registers of chip 1 are skipped, as on a single chip board
		void select(psg_t& psg, uint8_t chip)
		{
#if CFG_TURBOSOUND
			psg.Select(chip);
#else
			(void)psg;
			m_chip1 = chip;
#endif
		}

		void set_register(psg_t& psg, uint8_t addr, uint8_t data)
		{
#if !CFG_TURBOSOUND
			if (m_chip1) return;
#endif
			psg.SetRegister(addr, data);
		}

		// the model differences, specialized below
		static bool is_advanced();
		static void set_output(psg_t& psg, Output output);
		static Output get_output(psg_t& psg);
		static void commit(psg_t& psg);

	private:
		Parser m_parser;
		TextHandler m_handler{ nullptr };
#if !CFG_TURBOSOUND
		bool m_chip1{ false }; // chip 1 is selected
#endif

#if CFG_PSG_PLAYER
		// the player
		FrameTimer m_timer;
		bool     m_play{ false };  // the player is on
		bool     m_ready{ false }; // all registers of the frame are parsed
		bool     m_late{ false };  // the tick waits for the frame
		uint16_t m_hold{ 0 };      // empty frames before the next frame
		uint16_t m_next{ 1 };      // frames from this frame to the next
#endif
	};

	// Basic does not process the stream: it writes each register at once,
	// and the channels go to the outputs as wired (CFG_OUTPUT).
	template<> inline bool Protocol<PSG::Basic>::is_advanced() { return false; }
	template<> inline void Protocol<PSG::Basic>::set_output(psg_t&, Output) {}
	template<> inline Output Protocol<PSG::Basic>::get_output(psg_t&) { return Output(CFG_OUTPUT); }
	template<> inline void Protocol<PSG::Basic>::commit(psg_t&) {}

	// Advanced writes a frame on commit and remaps the channels for the
	// stereo outputs. The layout of the host is from the left to the
	// right; the chip channels go to the outputs as wired. With ACB
	// wiring chip channels B and C swap places: in the order of
	// PSG::Stereo values XOR 1 swaps the last two letters, and the same
	// XOR maps back. A mono output plays the channels as they come.
	template<> inline bool Protocol<PSG::Advanced>::is_advanced() { return true; }
	template<> inline void Protocol<PSG::Advanced>::commit(psg_t& psg) { psg.Update(); }
#if CFG_OUTPUT != OUT_MONO
	template<> inline void Protocol<PSG::Advanced>::set_output(psg_t& psg, Output output)
	{
		// a stereo output plays mono as ABC
		if (output == Output::MONO) output = Output::ABC;
		psg.SetStereo(PSG::Stereo(uint8_t(output) ^ CFG_OUTPUT));
	}
	template<> inline Output Protocol<PSG::Advanced>::get_output(psg_t& psg)
	{
		return Output(uint8_t(psg.GetStereo()) ^ CFG_OUTPUT);
	}
#else
	template<> inline void Protocol<PSG::Advanced>::set_output(psg_t&, Output) {}
	template<> inline Output Protocol<PSG::Advanced>::get_output(psg_t&) { return Output::MONO; }
#endif
}
