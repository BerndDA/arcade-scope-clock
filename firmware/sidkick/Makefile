# The SIDKick pico as the SNES' sound chip, beside its own firmware: README.md
#   make loader     the loader, and the original's first 4 KB that lead to it: build/ (from the backup)
#   make build      the tryout firmware, for the RAM only: build/pico/tryout.uf2
#   make tryout     loads it into the SIDKick's RAM (in its boot mode) and starts it; its flash stays as it is
#   make check      what the tryout's `s` must say
SHELL = /bin/bash
ROOT = $(abspath ../..)
BACKUP = $(ROOT)/build/sidkick/sidkick-original.bin
ENV = . ../controller/env.sh > /dev/null &&
SNES = ../common/snes
B = build
# Never without: the clock is a Pico, too
CHIP = FE07A113D0193951

loader: $(B)/start.bin
$(B)/loader.elf: src/loader.c src/loader.ld $(SNES)/slink.h $(SNES)/schip.h
	@mkdir -p $(B)
	$(ENV) cd $(CURDIR) && CC=$$(command -v arm-none-eabi-gcc || ls $$PICO_TOOLCHAIN_PATH/bin/arm-none-eabi-gcc) && \
	$$CC -mcpu=cortex-m33 -mthumb -mfloat-abi=soft -Os -std=gnu11 -Wall -Wextra -ffreestanding -nostdlib -fno-pic \
	  -I$(SNES) -I$$PICO_SDK_PATH/src/rp2350/hardware_regs/include -I$$PICO_SDK_PATH/src/rp2350/pico_platform/include \
	  -T src/loader.ld src/loader.c -lgcc -o $@ && $${CC%gcc}objcopy -O binary $@ $(B)/loader.raw && $${CC%gcc}objdump -d $@ > $(B)/loader.lst
$(B)/start.bin: $(B)/loader.elf tools/image.py
	python3 tools/image.py $(BACKUP) $(B)/loader.raw $(B)

build:
	$(ENV) cd $(CURDIR) && unset PICO_BOARD && cmake -S . -B $(B)/pico > /dev/null && ninja -C $(B)/pico
tryout: build
	$(ENV) cd $(CURDIR) && picotool load -x $(B)/pico/tryout.uf2 --ser $(CHIP)
check:
	@mkdir -p $(B)
	@cc -std=gnu11 -O2 -Wall -Wextra -Isrc -I$(SNES) test/bench.c src/bench.c $(SNES)/schip.c -o $(B)/bench && $(B)/bench

.PHONY: loader build tryout check
