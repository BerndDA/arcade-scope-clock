# Super Mario Kart's processors on the clock's Pico 2 W, a measuring firmware
#   make build     build/kart_measure.uf2 (the game in it: never in the repo)
#   make backup    the clock's whole flash to build/kart/clock.bin in the repo's root, as in ../doom. Not in git: it
#                  has the Wi-Fi password. An existing one is kept: move it away for a new one
#   make flash     the measurement instead of the clock's firmware (needs the backup)
#   make measure   its times over USB, the checksums compared with the Mac's
#   make restore   the clock as it was, from the backup
ROOT = $(abspath ../..)
SNES = ../common/snes
TOOL = $(ROOT)/simulator/tools/mario-kart
GAME = $(ROOT)/build/snes
ROM = $(GAME)/Super Mario Kart (USA).sfc
BACKUP = $(ROOT)/build/kart/clock.bin
H = build-host
PICO = . ../controller/env.sh &&

build: $(H)/kart.sfc $(H)/ipl.bin
	$(PICO) cmake -S . -B build > /dev/null && ninja -C build
$(H)/kart.sfc:
	@mkdir -p $(H)
	cp "$(ROM)" $@
$(H)/ipl.bin: $(H)/kart.sfc
	$(MAKE) -C $(SNES) theirs
	head -c 64 $(SNES)/build/theirs.bin > $@
$(H)/run: $(wildcard $(SNES)/*.[ch] $(SNES)/test/*.[ch])
	c++ -std=c++11 -O2 -w -I $(GAME)/dsp1 -I $(TOOL) -c $(TOOL)/dsp1.cpp -o $(H)/dsp1.o
	cc -std=gnu11 -O2 -Wall -Wextra -I $(TOOL) $(SNES)/test/run.c $(SNES)/console.c $(SNES)/w65.c $(SNES)/spc.c $(H)/dsp1.o -lc++ -o $@

backup:
	@mkdir -p $(dir $(BACKUP))
	@if [ -f $(BACKUP) ]; then echo "$(BACKUP) is there already: kept"; else \
	$(PICO) umask 077 && picotool save -a $(BACKUP).new -t bin -f && sleep 4 && \
	picotool verify $(BACKUP).new -t bin -o 0x10000000 -f && mv $(BACKUP).new $(BACKUP); fi
flash: build
	@[ -f $(BACKUP) ] || { echo "make backup first: this writes over the clock's firmware and files"; exit 1; }
	$(PICO) picotool load build/kart_measure.uf2 -u -v -x -f
measure: $(H)/run $(H)/ipl.bin
	python3 tools/measure.py $(H)/run $(H)/kart.sfc $(H)/ipl.bin
restore:
	@[ -f $(BACKUP) ] || { echo "no $(BACKUP)"; exit 1; }
	$(PICO) picotool load $(BACKUP) -t bin -o 0x10000000 -u -v -F && picotool reboot

.PHONY: build backup flash measure restore
