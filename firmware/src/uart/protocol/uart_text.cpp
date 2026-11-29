#include "uart_text.h"
#include "../driver/uart_driver.h"

namespace UART
{
	// the channels of each stereo Output value, 3 chars each
	static const char STEREO_P[] PROGMEM = "ABCACBBACBCACABCBA";

	// the text of the high speed 'HS250000', in PROGMEM
	#if CFG_HIGH_SPEED
	#define TEXT(value) #value
	#define TEXT_OF(value) TEXT(value)
	const char HIGH_SPEED_P[] PROGMEM = "HS" TEXT_OF(CFG_HIGH_SPEED);
	#endif

	void WriteText(const char* text)
	{
		while (char c = pgm_read_byte(text++)) Driver::Write(c);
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
		// 'MONO', or 'S' and the channels from the left to the right
		if (config.output == Output::MONO) WriteText(PSTR("MONO"));
		else
		{
			Driver::Write('S');
			const char* text = STEREO_P + 3 * uint8_t(config.output);
			for (uint8_t i = 0; i < 3; ++i) 
				Driver::Write(pgm_read_byte(text + i));
		}

		// the clock is 7 digits, from 1000000 to 2000000 Hz
		char digits[7];
		uint32_t value = uint32_t(config.clock);
		for (uint8_t i = 7; i-- > 0; value /= 10)
			digits[i] = char('0' + value % 10);
		for (uint8_t i = 0; i < 7; ++i)
			Driver::Write(digits[i]);
	}

	void WriteChipId(PSG::ChipId chipid)
	{
		// a chip that the tests do not know: it is there, its type is not
		const char* name_P = PSTR("UNKNOWN");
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

	#if CFG_HIGH_SPEED
	void WriteHighSpeed()
	{
		WriteText(HIGH_SPEED_P);
	}
	#endif
}
