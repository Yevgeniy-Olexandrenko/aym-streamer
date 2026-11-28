#include <avr/eeprom.h>
#include <avr/pgmspace.h>
#include "firmware.h"
#include "src/psg/model/psg_turbosound.h"
#include "src/uart/protocol/uart_protocol.h"

// the PSG model of the streamer, CFG_ADVANCED in firmware.h
#if CFG_ADVANCED
using PSGModel = PSG::Advanced;
#else
using PSGModel = PSG::Basic;
#endif

PSG::TurboSound<PSGModel> m_psg;
UART::Protocol<PSGModel>  m_protocol;

// The config saved by the 'save' command, applied at the start. It is
// for hosts that do not send the config. A host config overrides it.
struct config_t { uint8_t magic; UART::psg_config_t psg; uint8_t check; };
static constexpr uint8_t CONFIG_MAGIC = 0xA5;
static config_t EEMEM s_config;

static uint8_t config_check(const config_t& config)
{
	// a sum of all bytes before the check, an erased EEPROM is 0xFF
	const uint8_t* data = reinterpret_cast<const uint8_t*>(&config);
	uint8_t sum = 0;
	for (uint8_t i = 0; i < offsetof(config_t, check); ++i) sum += data[i];
	return ~sum;
}

static void load_config()
{
	// the saved config, else stereo ABC (or mono) and CFG_DEF_CLOCK
	config_t config;
	eeprom_read_block(&config, &s_config, sizeof(config));
	if (config.magic != CONFIG_MAGIC || config.check != config_check(config))
	{
		config.psg = UART::psg_config_t{ UART::Output::ABC, PSG::Clock(CFG_DEF_CLOCK) };
	}
	m_protocol.SetConfig(m_psg, config.psg);
}

static void save_config()
{
	// the config the streamer uses: for Basic the real clock and the wiring
	config_t config;
	config.magic = CONFIG_MAGIC;
	config.psg = m_protocol.GetConfig(m_psg);
	config.check = config_check(config);

	// the update writes only the changed bytes, 3.3 ms each
	eeprom_update_block(&config, &s_config, sizeof(config));
	UART::WriteConfig(config.psg);
	UART::WriteLineEnd();
}

static void send_chips()
{
	// 'E6D5F1AE - AY8910' for each chip of the board (2 on a TurboSound
	// board, 1 on a single chip board), the selected chip is kept
	const uint8_t chips = (m_psg.GetBoard() == PSG::Board::TurboSound ? 2 : 1);
	uint8_t selected = m_psg.GetSelected();
	for (uint8_t chip = 0; chip < chips; ++chip)
	{
		m_psg.Select(chip);
		PSG::ChipId id = m_psg.GetChipId();
		UART::WriteHexU32(uint32_t(id));
		UART::WriteText(PSTR(" - "));
		UART::WriteChipName(id);
		UART::WriteLineEnd();
	}
	m_psg.Select(selected);
}

// The text commands for a terminal, they are not a part of the protocol:
// 'info' - the info of the streamer, as it is sent when the port opens,
// 'chip' - the ChipId hash and the type of each chip,
// 'save' - save the config in use for the next starts, reply 'SABC1773400'.
static void handle_text(const char* text)
{
	if (!strcmp_P(text, PSTR("info")))
	{
		m_protocol.SendInfo(m_psg);
	}
	else if (!strcmp_P(text, PSTR("chip")))
	{
		send_chips();
	}
	else if (!strcmp_P(text, PSTR("save")))
	{
		save_config();
	}
}

void setup()
{
	m_psg.Init();
	load_config();
	m_protocol.Start(handle_text);

	// the host resets the MCU when it opens the port,
	// so the info comes at each open of the port
	m_protocol.SendInfo(m_psg);
}

void loop()
{
	m_protocol.Process(m_psg);
}
