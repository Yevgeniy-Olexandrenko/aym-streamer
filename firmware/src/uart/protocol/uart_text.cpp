#include "uart_text.h"
#include "../driver/uart_driver.h"

namespace UART
{
	// the channels of each PSG::Stereo value, 3 chars each
	static const char s_stereo[] PROGMEM = "ABCACBBACBCACABCBA";

	#define TEXT(value) #value
	#define TEXT_OF(value) TEXT(value)
	const char HIGH_SPEED_P[] PROGMEM = "HS" TEXT_OF(UART_BAUD_HS);

	void WriteText(const char* text_P)
	{
		while (char c = pgm_read_byte(text_P++)) Driver::Write(c);
	}

	void WriteHexU32(uint32_t value)
	{
		for (uint8_t i = 8; i-- > 0;)
		{
			uint8_t digit = uint8_t(value >> (4 * i)) & 0x0F;
			Driver::Write(digit < 10 ? '0' + digit : 'A' - 10 + digit);
		}
	}

	void WriteConfig(const psg_config_t& config)
	{
		const char* channels_P = s_stereo + 3 * uint8_t(config.stereo);
		for (uint8_t i = 0; i < 3; ++i) Driver::Write(pgm_read_byte(channels_P + i));

		// the clock is 7 digits, from 1000000 to 2000000 Hz
		char digits[7];
		uint32_t value = uint32_t(config.clock);
		for (uint8_t i = 7; i-- > 0; value /= 10) digits[i] = char('0' + value % 10);
		for (uint8_t i = 0; i < 7; ++i) Driver::Write(digits[i]);
	}

	void WriteHighSpeed()
	{
		WriteText(HIGH_SPEED_P);
	}

	void WriteChipName(PSG::ChipId chipid)
	{
		const char* name_P = PSTR("Unknown");
		switch (chipid)
		{
		case PSG::ChipId::AY8910:  name_P = PSTR("AY8910" ); break;
		case PSG::ChipId::AY8930:  name_P = PSTR("AY8930" ); break;
		case PSG::ChipId::YM2149:  name_P = PSTR("YM2149" ); break;
		case PSG::ChipId::VARIANT: name_P = PSTR("VARIANT"); break;
		case PSG::ChipId::NONE:    name_P = PSTR("NONE"   ); break;
		}
		WriteText(name_P);
	}

	void WriteLineEnd()
	{
		Driver::Write('\r');
		Driver::Write('\n');
	}
}
