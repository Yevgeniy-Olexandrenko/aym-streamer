#pragma once

#include "uart_parser.h"
#include "uart_text.h"
#include "frame_timer.h"
#include "../../psg/model/psg_turbosound.h"

namespace UART
{
	// The host stream and the PSG player to the TurboSound chips of Basic
	// or of Advanced model.
	template<class PSGModel>
	class Protocol
	{
	public:
		using psg_t = PSG::TurboSound<PSGModel>;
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
			if (m_play) play(psg);
			else stream(psg);
		}

		// Apply a config as the config command does, without a reply.
		// The config starts a new stream: the reset clears the registers
		// of the last stream, a host can send only the changed ones.
		static void SetConfig(psg_t& psg, const psg_config_t& config)
		{
			psg.Reset();
			psg.SetClock(config.clock);
			set_stereo(psg, config.stereo);
		}

		// The config the chips use: Advanced clamps the
		// clock to 1-2 MHz, Basic plays ABC on the real clock.
		static psg_config_t GetConfig(psg_t& psg)
		{
			return psg_config_t{ get_stereo(psg), psg.GetClock() };
		}

		// The info of the streamer, sent when the port opens (the MCU
		// starts) and as the reply to the config command, 4 lines: the
		// type, the high speed 'HS250000', the chips (chip 0 + chip 1 on
		// a TurboSound board, chip 0 only on a single chip board), the
		// config in use 'ABC1773400'.
		static void SendInfo(psg_t& psg)
		{
			WriteText(is_advanced() ? PSTR("Advanced") : PSTR("Basic"));
			WriteLineEnd();
			WriteHighSpeed();
			WriteLineEnd();

			// TurboSound 'AY8910+VARIANT', a single chip 'AY8930'
			const uint8_t chips = (psg.GetBoard() == PSG::Board::TurboSound ? 2 : 1);
			uint8_t selected = psg.GetSelected();
			for (uint8_t chip = 0; chip < chips; ++chip)
			{
				if (chip) WriteText(PSTR("+"));
				psg.Select(chip);
				WriteChipName(psg.GetChipId());
			}
			psg.Select(selected);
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
					psg.Select(0);
					break;

				case Event::Chip1:
					psg.Select(1);
					break;

				case Event::Register:
					psg.SetRegister(m_parser.GetAddr(), m_parser.GetData());
					break;

				case Event::Config:
					SetConfig(psg, m_parser.GetConfig());
					SendInfo(psg);
					break;

				case Event::Speed:
					set_speed();
					break;

				case Event::Text:
					if (m_handler) m_handler(m_parser.GetText());
					break;

				case Event::Timeout:
					// the host stopped: mute the chips. Advanced keeps the
					// state, the next frame of the host restores it
					psg.Mute();
					break;

				case Event::Play:
					start_play(psg);
					return;

				default:
					break;
				}
			}
		}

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
					psg.Select(m_parser.GetChip());
					psg.SetRegister(m_parser.GetAddr(), m_parser.GetData());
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

		// The speed command: the streamer replies the same line at the
		// old speed and goes to the high speed, the host follows it.
		void set_speed()
		{
			WriteHighSpeed();
			WriteLineEnd();
			m_parser.SetHighSpeed();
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

		// the model differences, specialized below
		static bool is_advanced();
		static void set_stereo(psg_t& psg, PSG::Stereo stereo);
		static PSG::Stereo get_stereo(psg_t& psg);
		static void commit(psg_t& psg);

	private:
		Parser m_parser;
		TextHandler m_handler{ nullptr };

		// the player
		FrameTimer m_timer;
		bool     m_play{ false };  // the player is on
		bool     m_ready{ false }; // all registers of the frame are parsed
		bool     m_late{ false };  // the tick waits for the frame
		uint16_t m_hold{ 0 };      // empty frames before the next frame
		uint16_t m_next{ 1 };      // frames from this frame to the next
	};

	// Basic does not process the stream: it writes each register at once,
	// and the channels go to the outputs as wired, so the stereo is ABC.
	template<> inline bool Protocol<PSG::Basic>::is_advanced() { return false; }
	template<> inline void Protocol<PSG::Basic>::set_stereo(psg_t&, PSG::Stereo) {}
	template<> inline PSG::Stereo Protocol<PSG::Basic>::get_stereo(psg_t&) { return PSG::Stereo::ABC; }
	template<> inline void Protocol<PSG::Basic>::commit(psg_t&) {}

	// Advanced writes a frame on commit and remaps the channels.
	template<> inline bool Protocol<PSG::Advanced>::is_advanced() { return true; }
	template<> inline void Protocol<PSG::Advanced>::set_stereo(psg_t& psg, PSG::Stereo stereo) { psg.SetStereo(stereo); }
	template<> inline PSG::Stereo Protocol<PSG::Advanced>::get_stereo(psg_t& psg) { return psg.GetStereo(); }
	template<> inline void Protocol<PSG::Advanced>::commit(psg_t& psg) { psg.Update(); }
}
