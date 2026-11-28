#pragma once

#include "../../psg/model/psg_advanced.h"

namespace UART
{
	// The output of the config: a stereo layout (the values of PSG::Stereo)
	// or mono. As text 'SABC1773400' or 'MONO1773400'.
	enum class Output : uint8_t
	{
		ABC, ACB, BAC, BCA, CAB, CBA, MONO
	};

	// the config of the chips: the output and the clock
	struct psg_config_t { Output output; PSG::Clock clock; };
}
