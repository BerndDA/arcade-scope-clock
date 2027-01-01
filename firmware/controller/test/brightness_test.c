/* The tube's brightness against a model of the MCP4725, and its line in the menu (make check) */
#include <stdio.h>
#include <string.h>

#include "brightness.h"
#include "menu.h"
#include "programs.h"
#include "settings.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "../src/system/roms.h"

struct settings settings;
const char *roms_label(enum rom_kind k) { (void)k; return ""; }
void roms_step(enum rom_kind k, int dir) { (void)k; (void)dir; }
bool sid_bus_wired(void) { return false; }
void sid_bus_mute(bool on) { (void)on; }
void sid_bus_speaker(bool on) { (void)on; }
bool roms_known(void) { return false; }
bool roms_reached(void) { return false; }
const char *timesync_state(void) { return ""; }
bool app_game_waits(const char *name) { (void)name; return false; }
const char *shelf_title(const char *name) { return name; }
const char *shelf_next(const char *from, int dir) { (void)from; (void)dir; return ""; }
bool shelf_there(const char *name) { (void)name; return false; }
bool shelf_here(const char *name) { (void)name; return false; }
bool shelf_coming(void) { return false; }

i2c_inst_t fake_i2c1;
static bool plugged;
static int dac = 0x800, eeprom = 0x800, writes, burns;
unsigned i2c_init(i2c_inst_t *i, unsigned baud) { (void)i; return baud; }
int i2c_write_timeout_us(i2c_inst_t *i, uint8_t addr, const uint8_t *s, size_t len, bool nostop, unsigned us)
{
	(void)i; (void)nostop; (void)us;
	if (!plugged || addr != 0x60) return -1;
	writes++;
	if (len == 2 && !(s[0] & 0xF0)) dac = s[0] << 8 | s[1];
	else if (len == 3 && s[0] == 0x60) { dac = eeprom = s[1] << 4 | s[2] >> 4; burns++; }
	else { printf("an unknown command\n"); dac = -1; }
	return (int)len;
}
int i2c_read_timeout_us(i2c_inst_t *i, uint8_t addr, uint8_t *d, size_t len, bool nostop, unsigned us)
{
	const uint8_t b[5] = {0xC0, (uint8_t)(dac >> 4), (uint8_t)(dac << 4), (uint8_t)(eeprom >> 8), (uint8_t)eeprom};
	(void)i; (void)nostop; (void)us;
	if (!plugged || addr != 0x60) return -1;
	memcpy(d, b, len);
	return (int)len;
}

static int bad;
#define OK(c) do { if (!(c)) { printf("brightness_test: line %d: %s\n", __LINE__, #c); bad++; } } while (0)

/* To the settings page, whose first line is BRIGHTNESS */
static void settings_page(void)
{
	struct scope_menu_line l[MENU_LINES_MAX];
	const char *title;
	int sel;
	menu_reset(NULL);
	do { menu_key(MENU_UP); menu_lines(&title, l, &sel); } while (strcmp(l[sel].label, "SETTINGS"));
	menu_key(MENU_OK);
}
static bool shown(const char *value)
{
	struct scope_menu_line l[MENU_LINES_MAX];
	const char *title;
	int sel;
	menu_lines(&title, l, &sel);
	return !strcmp(title, "SETTINGS") && !strcmp(l[sel].label, "BRIGHTNESS") && !strcmp(l[sel].value, value) && l[sel].edit == !!strcmp(value, "NO I2C");
}

int main(void)
{
	/* Nothing on the bus: nothing is written, the menu says so */
	OK(!brightness_look() && !brightness_there());
	OK(!brightness_set(5) && !brightness_raw(100));
	brightness_save();
	settings_page();
	OK(shown("NO I2C"));
	menu_key(MENU_RIGHT);
	menu_key(MENU_OK);
	OK(shown("NO I2C") && writes == 0);

	/* The tube board comes later; what it holds stays as it is */
	plugged = true;
	OK(!brightness_there());
	menu_key(MENU_OK);                   /* looks again, changes nothing */
	OK(shown("5") && writes == 0);
	OK(brightness_look() && brightness_level() == 5 && brightness_code() == 0x800 && writes == 0);
	settings_page();
	OK(shown("5"));
	brightness_save();
	OK(burns == 0);

	/* Changed: at once in the register, in the EEPROM only when saved, and once */
	OK(menu_key(MENU_RIGHT) == MENU_NONE && shown("6"));
	OK(dac < 0x800 && eeprom == 0x800 && burns == 0);
	for (int i = 0; i < 20; i++) menu_key(MENU_RIGHT);
	OK(shown("10") && dac == 0);
	brightness_save();
	brightness_save();
	OK(eeprom == 0 && burns == 1);
	menu_key(MENU_OK);                   /* one button does it all: round */
	OK(shown("1") && dac == BRIGHTNESS_CODE_DARK);
	for (int i = 0; i < 3; i++) menu_key(MENU_LEFT);
	OK(shown("1") && dac == BRIGHTNESS_CODE_DARK);
	for (int i = 1; i <= BRIGHTNESS_MAX; i++) OK(brightness_set(i) && brightness_look() && brightness_level() == i);
	OK(!brightness_set(0) && !brightness_set(BRIGHTNESS_MAX + 1) && dac == 0);

	/* A code of its own isn't saved */
	OK(brightness_raw(4095) && dac == 4095 && brightness_level() == 1);
	brightness_save();
	OK(burns == 1 && !brightness_raw(4096) && !brightness_raw(-1));

	/* Its power goes: the EEPROM's level is back; pulled out in the open menu: nothing happens */
	OK(brightness_set(3));
	brightness_save();
	dac = 0;
	dac = eeprom;
	OK(brightness_look() && brightness_level() == 3);
	settings_page();
	plugged = false;
	menu_key(MENU_RIGHT);
	OK(!brightness_there() && shown("NO I2C") && burns == 2);
	brightness_save();
	OK(!brightness_look() && shown("NO I2C"));
	if (!bad) printf("brightness_test: ok\n");
	return bad != 0;
}
