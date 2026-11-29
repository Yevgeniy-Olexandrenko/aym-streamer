#pragma once

#include "../../psg/model/psg_advanced.h"

namespace UART
{
	// the output of the config: a stereo layout or mono
	enum class Output : uint8_t
	{
		ABC, ACB, BAC, BCA, CAB, CBA, MONO
	};

	// the config of the chips: the output and the clock
	struct psg_config_t
	{ 
		Output output;
		PSG::Clock clock;
	};
}
