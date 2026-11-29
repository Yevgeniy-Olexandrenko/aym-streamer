#pragma once

#include <avr/pgmspace.h>
#include "psg_config.h"
#include "../../../firmware.h"

namespace UART
{
	// text output for the replies of the streamer
	void WriteText(const char* text);
	void WriteHexU32(uint32_t value);
	void WriteConfig(const psg_config_t& config);
	void WriteChipId(PSG::ChipId chipid);
	void WriteLineEnd();

	#if CFG_HIGH_SPEED
	void WriteHighSpeed();
	extern const char HIGH_SPEED_P[];
	#endif
}
