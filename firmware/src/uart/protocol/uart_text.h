#pragma once

#include <avr/pgmspace.h>
#include "psg_config.h"
#include "../../../firmware.h"

namespace UART
{
	// text output for the replies of the streamer
	void WriteText(const char* text_P);
	void WriteHexU32(uint32_t value);
	void WriteConfig(const psg_config_t& config); // 'SABC1773400', 'MONO1773400'
	void WriteChipName(PSG::ChipId chipid);
	void WriteLineEnd();

#if CFG_HIGH_SPEED
	void WriteHighSpeed(); // 'HS250000'

	// the text of the high speed 'HS250000', in PROGMEM
	extern const char HIGH_SPEED_P[];
#endif
}
