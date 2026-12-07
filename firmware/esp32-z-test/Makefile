# ESP32 Z input test. PORT=/dev/cu.usbserial-... picks the board when more than one is connected.
PIO  ?= pio
PORT ?=

.PHONY: help build flash monitor run clean

help:
	@echo "make build      compile"
	@echo "make flash      compile and flash (PORT=/dev/cu.usbserial-... to pick the board)"
	@echo "make monitor    serial monitor: keys pick the test picture"
	@echo "make run        flash, then the monitor"
	@echo "make clean      remove .pio/"

build:
	$(PIO) run

flash:
	$(PIO) run -t upload $(if $(PORT),--upload-port $(PORT))

monitor:
	$(PIO) device monitor $(if $(PORT),--port $(PORT))

run: flash monitor

clean:
	$(PIO) run -t clean
