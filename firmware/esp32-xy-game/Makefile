# ESP32 XY game: build, flash, monitor and the host preview.
# Run `make` for the list. PORT=/dev/cu.usbserial-... picks the board when
# more than one is connected (the ODROID-GO pad shows up as one too).

PIO  ?= pio
PORT ?=
CXX  ?= c++
HOST := build-host
SRC  := src/game.cpp src/draw.cpp src/runner.cpp src/logo.cpp src/menu.cpp src/clock.cpp
DEPS := tools/preview.cpp $(SRC) $(wildcard src/*.h tools/host/*.h)

.PHONY: help build flash monitor run reset preview gen clean

help:
	@echo "make build      compile the firmware"
	@echo "make flash      compile and flash (PORT=/dev/cu.usbserial-... to pick the board)"
	@echo "make monitor    serial monitor: log and keyboard control"
	@echo "make run        flash, then the monitor"
	@echo "make reset      restart the board (as the EN button)"
	@echo "make preview    host preview images in $(HOST)/: game, runner, digital, analog, test, logo, menu, z"
	@echo "make gen        regenerate src/font.h and src/levels.h from the simulator"
	@echo "make clean      remove the build folders"

build:
	$(PIO) run

flash:
	$(PIO) run -t upload $(if $(PORT),--upload-port $(PORT))

monitor:
	$(PIO) device monitor $(if $(PORT),--port $(PORT))

run: flash monitor

# esptool pulls EN low through the USB adapter's RTS line, as before a flash
reset:
	$(PIO) pkg exec -p tool-esptool -- esptool $(if $(PORT),--port $(PORT)) run

# Host preview: the same game and drawing code, one frame as an image.
# PGM from the preview; on macOS also a PNG (sips).
$(HOST)/preview: $(DEPS)
	@mkdir -p $(HOST)
	$(CXX) -O2 -std=c++17 -Itools/host -Isrc -o $@ tools/preview.cpp $(SRC)

TOPNG = command -v sips >/dev/null && sips -s format png $(HOST)/$(1).pgm --out $(HOST)/$(1).png >/dev/null || true

preview: $(HOST)/preview
	$(HOST)/preview 600 $(HOST)/game.pgm
	@$(call TOPNG,game)
	$(HOST)/preview 600 $(HOST)/runner.pgm runner
	@$(call TOPNG,runner)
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

gen:
	node tools/gen_font.js > src/font.h
	node tools/gen_levels.js > src/levels.h

clean:
	$(PIO) run -t clean
	rm -f $(HOST)/preview $(HOST)/*.pgm $(HOST)/*.png
