# The boot loader: the clock and Super Mario Kart side by side, the Wi-Fi firmware once: README.md
#   make build    build/scope_boot.uf2, and the Wi-Fi firmware for its partition
#   make flash    once for a Pico (or after ../doom, which writes over it): both, then the clock. The settings stay
#   make load N=1 BIN=file.bin   a program into partition N (1 the clock, 2 Kart), for the Makefiles there
PICO = . ../controller/env.sh &&
# The clock's own number: the SIDKick on USB is a Pico, too
CLOCK = --ser 46B26BC426FFEDA9

build:
	$(PICO) cmake -S . -B build > /dev/null && ninja -C build
# The first image has the partition table, which counts from the next start on
flash: build
	$(MAKE) -C ../controller build
	$(PICO) picotool load build/scope_boot.bin -t bin -o 0x10000000 --ignore-partitions -u -v -F $(CLOCK)
	$(PICO) picotool reboot -u $(CLOCK) && sleep 3
	$(PICO) picotool load build/scope_boot_wifi_firmware.bin -t bin -p 0 -u -v $(CLOCK)
	$(MAKE) load N=1 BIN=$(abspath ../controller/build/scope_clock.bin)
load:
	@$(PICO) picotool info $(CLOCK) -F > /dev/null; picotool partition info $(CLOCK) 2>/dev/null | grep -q '"Wi-Fi firmware"' || \
	{ picotool reboot $(CLOCK); echo "no boot loader on this Pico: make flash in firmware/boot first"; exit 1; }
	$(PICO) picotool load $(BIN) -t bin -p $(N) -u -v $(CLOCK) && picotool reboot $(CLOCK)

.PHONY: build flash load
