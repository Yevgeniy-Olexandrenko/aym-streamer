#pragma once

#include <avr/pgmspace.h>
#include "psg_config.h"

namespace UART
{
	// text output for the replies of the streamer
	void WriteText(const char* text_P);
	void WriteHexU32(uint32_t value);
	void WriteConfig(const psg_config_t& config); // 'ABC1773400'
	void WriteHighSpeed(); // 'HS250000'
	void WriteChipName(PSG::ChipId chipid);
	void WriteLineEnd();

	// the text of the high speed 'HS250000', in PROGMEM
	extern const char HIGH_SPEED_P[];
}
