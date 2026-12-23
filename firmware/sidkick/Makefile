# The SIDKick pico as the SNES' sound chip, beside its own firmware: README.md
#   make loader     the loader, and the original's first 4 KB that lead to it: build/ (from the backup)
SHELL = /bin/bash
ROOT = $(abspath ../..)
BACKUP = $(ROOT)/build/sidkick/sidkick-original.bin
ENV = . ../controller/env.sh > /dev/null &&
SNES = ../common/snes
B = build

loader: $(B)/start.bin
$(B)/loader.elf: src/loader.c src/loader.ld $(SNES)/slink.h $(SNES)/schip.h
	@mkdir -p $(B)
	$(ENV) cd $(CURDIR) && CC=$$(command -v arm-none-eabi-gcc || ls $$PICO_TOOLCHAIN_PATH/bin/arm-none-eabi-gcc) && \
	$$CC -mcpu=cortex-m33 -mthumb -mfloat-abi=soft -Os -std=gnu11 -Wall -Wextra -ffreestanding -nostdlib -fno-pic \
	  -I$(SNES) -I$$PICO_SDK_PATH/src/rp2350/hardware_regs/include -I$$PICO_SDK_PATH/src/rp2350/pico_platform/include \
	  -T src/loader.ld src/loader.c -lgcc -o $@ && $${CC%gcc}objcopy -O binary $@ $(B)/loader.raw && $${CC%gcc}objdump -d $@ > $(B)/loader.lst
$(B)/start.bin: $(B)/loader.elf tools/image.py
	python3 tools/image.py $(BACKUP) $(B)/loader.raw $(B)

.PHONY: loader
