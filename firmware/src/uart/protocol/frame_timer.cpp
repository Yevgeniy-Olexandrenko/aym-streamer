#include "frame_timer.h"
#include <avr/io.h>

namespace UART
{
	// Timer1 counts in one second
	static constexpr uint16_t TIMER_RATE = uint16_t(uint32_t(F_CPU) / 1024);

	void FrameTimer::Start(uint8_t rate, uint8_t delay)
	{
		m_rate = rate;
		m_period = TIMER_RATE / rate;
		m_rest = uint8_t(TIMER_RATE % rate);
		m_sum = 0;
		m_tick = TCNT1;
		while (delay--) Next();
	}

	bool FrameTimer::IsDue() const
	{
		return int16_t(TCNT1 - m_tick) >= 0;
	}

	void FrameTimer::Next()
	{
		// the fractions sum up to one more count now and then
		m_tick += m_period;
		if (m_sum >= m_rate - m_rest)
		{
			m_sum -= (m_rate - m_rest);
			m_tick++;
		}
		else m_sum += m_rest;
	}

	void FrameTimer::Restart()
	{
		m_tick = TCNT1;
		Next();
	}
}
