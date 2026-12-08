# ESP32 XY game: build, flash, monitor and the host preview.
# Run `make` for the list. PORT=/dev/cu.usbserial-... picks the board when
# more than one is connected (the ODROID-GO pad shows up as one too).

PIO  ?= pio
PORT ?=
CXX  ?= c++
CC   ?= cc
HOST := build-host
# The games, clock faces and font: firmware/common/scope (C). SCOPE_DL_MAX as in platformio.ini.
COMMON := ../common/scope
DEFS := -DSCOPE_DL_MAX=256
SRC  := src/draw.cpp src/orbits.cpp src/logo.cpp src/menu.cpp src/clock.cpp
CSRC := $(wildcard $(COMMON)/*.c)
COBJ := $(patsubst $(COMMON)/%.c,$(HOST)/scope/%.o,$(CSRC))
DEPS := tools/preview.cpp $(SRC) $(wildcard src/*.h $(COMMON)/*.h)

.PHONY: help build flash uploadfs monitor run reset preview clean

help:
	@echo "make build      compile the firmware"
	@echo "make flash      compile and flash (PORT=/dev/cu.usbserial-... to pick the board)"
	@echo "make uploadfs   the .sid files in data/ to the flash, for SID TUNES (replaces what was there)"
	@echo "make monitor    serial monitor: log and keyboard control"
	@echo "make run        flash, then the monitor"
	@echo "make reset      restart the board (as the EN button)"
	@echo "make preview    host preview images in $(HOST)/: game, runner, diver, digital, analog, test, logo, menu, z"
	@echo "make clean      remove the build folders"

build:
	$(PIO) run

flash:
	$(PIO) run -t upload $(if $(PORT),--upload-port $(PORT))

uploadfs:
	$(PIO) run -t uploadfs $(if $(PORT),--upload-port $(PORT))

monitor:
	$(PIO) device monitor $(if $(PORT),--port $(PORT))

run: flash monitor

# esptool pulls EN low through the USB adapter's RTS line, as before a flash
reset:
	$(PIO) pkg exec -p tool-esptool -- esptool $(if $(PORT),--port $(PORT)) run

# Host preview: the same game and drawing code, one frame as an image.
# PGM from the preview; on macOS also a PNG (sips).
$(HOST)/scope/%.o: $(COMMON)/%.c $(wildcard $(COMMON)/*.h)
	@mkdir -p $(HOST)/scope
	$(CC) -O2 -std=c11 $(DEFS) -c $< -o $@

$(HOST)/preview: $(DEPS) $(COBJ)
	$(CXX) -O2 -std=c++17 $(DEFS) -Isrc -I$(COMMON) -o $@ tools/preview.cpp $(SRC) $(COBJ)

TOPNG = command -v sips >/dev/null && sips -s format png $(HOST)/$(1).pgm --out $(HOST)/$(1).png >/dev/null || true

preview: $(HOST)/preview
	$(HOST)/preview 600 $(HOST)/game.pgm
	@$(call TOPNG,game)
	$(HOST)/preview 600 $(HOST)/runner.pgm runner
	@$(call TOPNG,runner)
	$(HOST)/preview 600 $(HOST)/diver.pgm diver
	@$(call TOPNG,diver)
	$(HOST)/preview 1 $(HOST)/digital.pgm digital
	@$(call TOPNG,digital)
	$(HOST)/preview 1 $(HOST)/analog.pgm analog
	@$(call TOPNG,analog)
	$(HOST)/preview 1 $(HOST)/test.pgm test
	@$(call TOPNG,test)
	$(HOST)/preview 1 $(HOST)/logo.pgm logo
	@$(call TOPNG,logo)
	$(HOST)/preview 1 $(HOST)/menu.pgm menu
	@$(call TOPNG,menu)
	$(HOST)/preview 600 $(HOST)/z.pgm game z
	@$(call TOPNG,z)

clean:
	$(PIO) run -t clean
	rm -rf $(HOST)
