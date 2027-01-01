# The SIDKick pico as the SNES' sound chip, beside its own firmware: README.md
#   make loader     the loader, and the original's first 4 KB that lead to it: build/ (from the backup)
#   make build      the tryout firmware, for the RAM only: build/pico/tryout.uf2
#   make tryout     loads it into the SIDKick's RAM (in its boot mode) and starts it; its flash stays as it is
#   make run        the same with the sound chip, build/pico/snes.uf2 (that or the tryout already in it: sent to boot mode first)
#   make sidtest    the same with the SID's code, to measure it (#33): then tools/sidtest.py
#   make stick-file TO=/Volumes/NAME   a test file onto the USB stick (the clock: @stick SCOPE.BIN); make check-stick: both ends, on the Mac
#   make image      build/flash.bin, the whole flash as it shall be: the original, ours, the loader. Nothing is sent
#   make server     ours for the clock's server (server/sidkick.bin): SIDKICK in the clock's menu takes it from there. make update: by the Mac over the clock's USB
#   make flash      ours and the loader into the SIDKick's flash (boot mode); make unflash: out again, only its own left
#                   SKPICO=0.30: with its own firmware as it came, instead of 0.31 beta; both also change the version
#   make check-loader   the loader's code and the SIDKick's DAC mode in an emulated processor; flash.py against a file
#   make check-tracker   trackers' songs and samples by the bus (part of make check)
#   make check      the game's sound over the bus and through player.c beside a chip told directly (WAV=1: build/player.wav); what the tryout's `s` must say
SHELL = /bin/bash
ROOT = $(abspath ../..)
B = build
BACKUP = $(ROOT)/build/sidkick/sidkick-original.bin
# Its own firmware: 0.31 beta, from the release's file (U64_C64U/UF2/SKpico2350_DAC_RGB.uf2), or 0.30, the backup
SKPICO ?= 0.31
UF2 = $(ROOT)/build/sidkick/SKpico2350_DAC_RGB-0.31b-U64.uf2
# as the file is, its DAC mode silent (tools/version.py): only to be replaced
PLAIN = $(B)/skpico-0.31-plain.bin
ifeq ($(SKPICO),0.31)
BASE = $(B)/skpico-0.31.bin
OTHER = $(BACKUP) $(PLAIN)
else ifeq ($(SKPICO),0.30)
BASE = $(BACKUP)
OTHER = $(B)/skpico-0.31.bin $(PLAIN)
else
$(error SKPICO is 0.31 or 0.30)
endif
ENV = . ../controller/env.sh > /dev/null &&
SNES = ../common/snes
# Never without: the clock is a Pico, too
CHIP = FE07A113D0193951

loader: $(B)/start.bin
$(B)/loader.elf: src/loader.c src/loader.ld $(SNES)/slink.h $(SNES)/sload.h $(SNES)/schip.h
	@mkdir -p $(B)
	$(ENV) cd $(CURDIR) && CC=$$(command -v arm-none-eabi-gcc || ls $$PICO_TOOLCHAIN_PATH/bin/arm-none-eabi-gcc) && \
	$$CC -mcpu=cortex-m33 -mthumb -mfloat-abi=soft -Os -std=gnu11 -Wall -Wextra -ffreestanding -nostdlib -fno-pic \
	  -I$(SNES) -I$$PICO_SDK_PATH/src/rp2350/hardware_regs/include -I$$PICO_SDK_PATH/src/rp2350/pico_platform/include \
	  -T src/loader.ld src/loader.c -lgcc -o $@ && $${CC%gcc}objcopy -O binary $@ $(B)/loader.raw && $${CC%gcc}objdump -d $@ > $(B)/loader.lst
$(B)/skpico-0.31.bin: tools/version.py $(UF2) $(BACKUP)
	@mkdir -p $(B)
	python3 tools/version.py $(BACKUP) $(UF2) $@ $(PLAIN)
$(PLAIN): $(B)/skpico-0.31.bin
	@test -f $@ || python3 tools/version.py $(BACKUP) $(UF2) $< $@
$(UF2):
	@echo "missing: $@, see README.md, Its own firmware"; exit 1
$(B)/start.bin: $(B)/loader.elf tools/image.py $(BASE) FORCE
	python3 tools/image.py $(BASE) $(B)/loader.raw $(B)

build:
	$(ENV) cd $(CURDIR) && unset PICO_BOARD && cmake -S . -B $(B)/pico > /dev/null && ninja -C $(B)/pico
tryout: build
	$(ENV) cd $(CURDIR) && picotool load -x $(B)/pico/tryout.uf2 --ser $(CHIP)
run: build
	$(ENV) cd $(CURDIR) && python3 tools/boot.py && picotool load -x $(B)/pico/snes.uf2 --ser $(CHIP)
sidtest: build
	$(ENV) cd $(CURDIR) && python3 tools/boot.py && picotool load -x $(B)/pico/sidtest.uf2 --ser $(CHIP)
# Ours for the flash, with TinyUSB 0.22.0 as the host for a stick (CMakeLists.txt)
TINYUSB = $(CURDIR)/$(B)/tinyusb
TINYUSB_IS = f13b33e5fa944b170e356d1d599fbd494aaba7be
$(B)/tinyusb/src/tusb.c:
	git -c advice.detachedHead=false clone -q --depth 1 -b 0.22.0 https://github.com/hathach/tinyusb $(B)/tinyusb
build-flash: $(B)/tinyusb/src/tusb.c
	@[ "$$(git -C $(B)/tinyusb rev-parse HEAD)" = $(TINYUSB_IS) ] || { echo "$(B)/tinyusb: not the 0.22.0 we know"; exit 1; }
	$(ENV) cd $(CURDIR) && unset PICO_BOARD && cmake -S . -B $(B)/pico-flash -G Ninja -DPICO_TINYUSB_PATH=$(TINYUSB) > /dev/null && ninja -C $(B)/pico-flash snes_flash
# A test file onto a stick, for the clock's @stick; and both ends, on the Mac
stick-file:
	python3 tools/stick.py "$(TO)"
check-stick:
	@$(ENV) cd $(CURDIR) && test/stick.sh $$PICO_SDK_PATH/lib/tinyusb/lib/fatfs/source
KART = ../kart
TOOL = ../../simulator/tools/mario-kart
ROM = $(ROOT)/build/snes/Super Mario Kart (USA).sfc
THEIRS = $(SNES)/build
PARTS = $(THEIRS)/w65hot.o $(THEIRS)/w65step.o $(THEIRS)/spchotd.o $(THEIRS)/spcstepd.o $(THEIRS)/dsp1.o
$(B)/player: test/player.c src/player.c $(KART)/src/sound_snes.c $(SNES)/slink.c $(SNES)/schip.c $(SNES)/console.c $(wildcard src/*.h $(SNES)/*.h $(KART)/src/sound.h) FORCE
	@mkdir -p $(B)
	@$(MAKE) --no-print-directory -s -C $(SNES) $(PARTS:$(SNES)/%=%) theirs
	@cc -std=gnu11 -O2 -Wall -Wextra -Wdouble-promotion -Isrc -I$(SNES) -I$(SNES)/test -I$(KART)/src -I$(TOOL) $(filter %.c,$^) $(PARTS) -lc++ -lm -o $@
FORCE:
image: build build-flash $(B)/loader.elf $(BASE) $(OTHER)
	python3 tools/image.py $(BASE) $(B)/loader.raw $(B) $(B)/pico-flash/snes_flash.bin $(B)/pico/updater.bin
flash: image check-loader
	$(ENV) cd $(CURDIR) && python3 tools/flash.py install $(BASE) $(B)/flash.bin $(CHIP) $(OTHER)
unflash: image
	$(ENV) cd $(CURDIR) && python3 tools/flash.py remove $(BASE) $(B)/flash.bin $(CHIP) $(OTHER)
$(B)/venv/ok:
	python3.11 -m venv $(B)/venv && $(B)/venv/bin/pip -q install unicorn==2.1.3 && touch $@
$(B)/update.so: src/update.c test/light.c src/update.h src/pulse.h $(SNES)/sload.h
	@mkdir -p $(B)
	cc -std=gnu11 -O2 -Wall -Wextra -fsanitize=undefined -fno-sanitize-recover=all -shared -fPIC -Isrc -I$(SNES) $< test/light.c -o $@
# its parts don't depend on each other: side by side
PARTS_LOADER = check-start check-update check-dac check-led $(addprefix check-flash-,$(notdir $(OTHER)))
# ours for the clock's server, from where SIDKICK in its menu takes it (../controller/src/sound/sidkick_server.h)
server: image check-loader check-stick check-tracker
	@python3 -c "d = open('$(B)/flash.bin', 'rb').read()[0x100000:0x1F0000].rstrip(b'\xff'); open('../../server/sidkick.bin.new', 'wb').write(d.ljust(-len(d) % 4096 + len(d), b'\xff'))"
	mv ../../server/sidkick.bin.new ../../server/sidkick.bin
	python3 ../controller/tools/serve.py --write > /dev/null
	@echo "on the clock: SETTINGS, SIDKICK"
# Ours over the SID's bus, by the clock on USB (not the SIDKick's own USB); look: only compares
update: image check-loader check-stick check-tracker
	python3 tools/bus.py snes $(B)/flash.bin
# The SIDKick's own, 0.31 or with SKPICO=0.30 that; its settings stay, or DEFAULTS=1: those of the file
update-sid: image check-loader
	python3 tools/bus.py sid $(B)/flash.bin $(BASE) $(OTHER) $(if $(DEFAULTS),--defaults)
look: image
	python3 tools/bus.py look $(B)/flash.bin
check-loader: image $(B)/venv/ok $(B)/update.so
	@$(MAKE) --no-print-directory -j4 $(PARTS_LOADER)
check-start: ; $(B)/venv/bin/python test/loader.py $(B)/flash.bin $(BASE)
check-update: ; $(B)/venv/bin/python test/update.py $(B)/update.so $(B)/flash.bin $(BASE) $(OTHER)
check-dac: ; $(B)/venv/bin/python test/dac.py $(BACKUP) $(PLAIN) $(B)/skpico-0.31.bin
check-led: ; $(B)/venv/bin/python test/led.py $(B)/skpico-0.31.bin ../controller/src/sound/sid_bus.c
$(addprefix check-flash-,$(notdir $(OTHER))): check-flash-%: ; test/flash.sh $(BASE) $(B)/flash.bin $(filter %/$*,$(OTHER))
check: $(B)/player
	@$(B)/player "$(ROM)" $(THEIRS)/theirs.bin 6000 $(if $(WAV),$(B)/player.pcm)
	@$(if $(WAV),python3 -c "import wave; w = wave.open('$(B)/player.wav', 'wb'); w.setparams((2, 2, 32000, 0, 'NONE', '')); w.writeframes(open('$(B)/player.pcm', 'rb').read())")
	@cc -std=gnu11 -O2 -Wall -Wextra -Wdouble-promotion -Isrc test/glow.c src/glow.c -lm -o $(B)/glow && $(B)/glow
	@$(MAKE) --no-print-directory check-tracker check-sid
	@cc -std=gnu11 -O2 -Wall -Wextra -Isrc test/pulse.c src/pulse.c -o $(B)/pulse && $(B)/pulse
	@cc -std=gnu11 -O2 -Wall -Wextra -Isrc -I$(SNES) test/bench.c src/bench.c $(SNES)/schip.c -o $(B)/bench && $(B)/bench

# the SID mode (src/sidplay.c), with the clock's commands
RESID = ../sidkick-pico/Source/reSID16
check-sid:
	@mkdir -p $(B)
	@clang -c -O2 -Wall -Wextra -Isrc -Itest/shim -I$(SNES) src/sidplay.c -o $(B)/sidplay.o && clang -c -O2 -Wall -Wextra -Isrc test/sidplay.c -o $(B)/sidplay-test.o
	@clang++ -std=gnu++17 -O2 -w -DVERSION='"0.16"' -Itest/shim -Isrc -I$(RESID)/.. -I$(RESID) src/sidchip.cc $(addprefix $(RESID)/,sid.cc voice.cc wave.cc envelope.cc filter.cc extfilt.cc pot.cc version.cc) $(B)/sidplay.o $(B)/sidplay-test.o -o $(B)/sidplay && $(B)/sidplay
# trackers' songs (src/tracker.c) and samples by the bus (SFILE_DAC), through player.c
MOD = ../common/mod
check-tracker:
	@mkdir -p $(B); $(MAKE) --no-print-directory -s -C $(MOD) build-host/song.mod build-host/song8.mod build-host/song.xmc
	@cc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wdouble-promotion -Wno-unused-function -Isrc -I$(MOD) -I../common/scope -I$(SNES) test/tracker.c src/tracker.c src/player.c \
	  $(addprefix $(MOD)/,song.c mod.c xmc.c told.c) $(addprefix $(SNES)/,sfile.c slink.c schip.c) -lm -o $(B)/tracker && $(B)/tracker $(MOD)/build-host/song.mod $(MOD)/build-host/song8.mod $(MOD)/build-host/song.xmc

.PHONY: server check-tracker check-sid build-flash stick-file check-stick update update-sid look $(PARTS_LOADER) loader build tryout run sidtest image flash unflash check-loader check FORCE
