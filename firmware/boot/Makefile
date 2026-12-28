# The boot loader: the clock and Super Mario Kart side by side, the Wi-Fi firmware once: README.md
#   make build    build/scope_boot.uf2, and the Wi-Fi firmware for its partition
#   make flash    once for a Pico (or after ../doom, which writes over it): both, then the clock. The settings stay
#   make build TALK=1   it tells over USB what it loads
#   make build TUBE=DG7-32   for the other tube, as in ../controller (kept)
#   make load N=1 BIN=file.bin   a program into partition N (1 the clock, 2 Kart, F-Zero, Super Mario World, Wolfenstein or Jack in the Dark), for the Makefiles there
PICO = . ../controller/env.sh &&
# The clock's own number: the SIDKick on USB is a Pico, too
CLOCK = --ser 46B26BC426FFEDA9

build:
	$(PICO) cmake -S . -B build -DCMAKE_BUILD_TYPE=MinSizeRel -DTALK=$(or $(TALK),0) $(if $(TUBE),-DTUBE=$(TUBE)) > /dev/null && ninja -C build
	@n=$$(stat -f %z build/scope_boot.bin); echo "build/scope_boot.bin: $$n bytes of 94208"; [ $$n -le 94208 ]    # behind it its record
# The first image has the partition table, which counts from the next start on
flash: build
	$(MAKE) -C ../controller build
	$(PICO) picotool load build/scope_boot.bin -t bin -o 0x10000000 --ignore-partitions -u -v -F $(CLOCK)
	$(PICO) picotool reboot -u $(CLOCK) && sleep 3
	$(PICO) picotool load build/scope_boot_wifi_firmware.bin -t bin -p 0 -u -v $(CLOCK)
	$(MAKE) load N=1 BIN=$(abspath ../controller/build/scope_clock.bin)
# What is flashed is what the server has for the way back from Doom. The record (src/main.c): erased, the clock and Kart
IMAGES = ../../server/firmware
NAME = $(if $(filter 1,$(N)),clock,$(or $(findstring fzero,$(notdir $(BIN))),$(findstring mworld,$(notdir $(BIN))),$(findstring wolf,$(notdir $(BIN))),$(findstring jack,$(notdir $(BIN))),kart))
there = @$(PICO) picotool info $(CLOCK) -F > /dev/null; picotool partition info $(CLOCK) 2>/dev/null | grep -q '00051000->00200000' || \
	{ picotool reboot $(CLOCK); echo "no boot loader on this Pico, or an older one: make flash in firmware/boot first"; exit 1; }
load:
	$(there)
	$(PICO) picotool load $(BIN) -t bin -p $(N) -u -v $(CLOCK)
	$(PICO) picotool erase -r 10017000 10018000 $(CLOCK) > /dev/null && picotool reboot $(CLOCK)
	@mkdir -p $(IMAGES)
	@case $(BIN) in *measure*) ;; *) cp $(BIN) $(IMAGES)/$(NAME).bin.new && mv $(IMAGES)/$(NAME).bin.new $(IMAGES)/$(NAME).bin; python3 ../controller/tools/serve.py --write > /dev/null;; esac    # (what make serve serves, also while it runs)
load-doom:
	$(there)
	$(PICO) picotool erase -r 10017000 10018000 $(CLOCK) > /dev/null
	$(PICO) picotool load $(BIN) -t bin -o 0x10051000 --ignore-partitions -u -v $(CLOCK)
	python3 -c "import struct; open('build/record.bin', 'wb').write(struct.pack('<I', 0xB0075C02).ljust(256, b'\xff') + bytes(256))"
	$(PICO) picotool load build/record.bin -t bin -o 0x10017000 --ignore-partitions -v $(CLOCK) && picotool reboot $(CLOCK)

.PHONY: build flash load load-doom
