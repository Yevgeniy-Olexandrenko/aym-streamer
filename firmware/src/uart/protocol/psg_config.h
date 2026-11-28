#pragma once

#include "../../psg/model/psg_advanced.h"

namespace UART
{
	// the config of the chips: the stereo and the clock,
	// as text 'ABC1773400'
	struct psg_config_t { PSG::Stereo stereo; PSG::Clock clock; };
}
