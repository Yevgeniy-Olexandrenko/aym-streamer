#pragma once

#include <stdint.h>

namespace UART
{
	// The frame clock of the player on Timer1 (F_CPU / 1024, 64 us). The
	// period has a fraction: 50 Hz is 312.5 counts, the ticks keep it.
	class FrameTimer
	{
	public:
		// the first tick comes 'delay' frames later
		void Start(uint8_t rate, uint8_t delay);

		// the time of the tick has come
		bool IsDue() const;

		// the next tick, one frame after the last tick
		void Next();

		// the next tick, one frame after now (after a late frame)
		void Restart();

	private:
		uint16_t m_tick{ 0 };   // Timer1 count of the next tick
		uint16_t m_period{ 0 }; // counts of one frame
		uint8_t  m_rest{ 0 };   // fraction of the period, in 1/rate
		uint8_t  m_sum{ 0 };    // sum of the fractions, in 1/rate
		uint8_t  m_rate{ 50 };
	};
}
