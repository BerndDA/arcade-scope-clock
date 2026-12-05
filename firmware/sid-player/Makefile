# SID player: build, flash and test.
#   make            both firmware images
#   make flash-dk   build and flash the nRF52840 DK
#   make test       host tests (CPU functional test, HVSC sample)
#   make test-rsid  only the RSID tunes of the sample (quick)
#   make clean

WEST = . ./env.sh && west
HVSC ?= $(HOME)/Downloads/C64Music
TEST_BIN = test/6502_functional_test.bin
JOBS ?= $(shell sysctl -n hw.ncpu 2>/dev/null || nproc)
TEST_URL =https://github.com/Klaus2m5/6502_65C02_functional_tests/raw/master/bin_files/6502_functional_test.bin

.PHONY: all dk nano flash-dk test test-cpu test-sid test-rsid clean

all: dk nano

dk:
	$(WEST) build -b nrf52840dk/nrf52840 -d build-dk --no-sysbuild

nano:
	$(WEST) build -b promicro_nrf52840/nrf52840/uf2 -d build-nano --no-sysbuild
	@echo "UF2: build-nano/zephyr/zephyr.uf2 (double-tap reset, copy onto NICENANO)"

flash-dk: dk
	$(WEST) flash -d build-dk

test: test-cpu test-sid

build-host:
	mkdir -p $@

build-host/cpu_test: test/cpu_test.c src/cpu6502.c src/cpu6502.h | build-host
	cc -O2 -Wall -Wextra -o $@ test/cpu_test.c src/cpu6502.c

build-host/sid_test: test/sid_test.c src/c64.c src/c64.h src/cpu6502.c src/cpu6502.h | build-host
	cc -O2 -Wall -Wextra -o $@ test/sid_test.c src/c64.c

$(TEST_BIN):
	curl -sSfL -o $@ $(TEST_URL)

test-cpu: build-host/cpu_test $(TEST_BIN)
	build-host/cpu_test $(TEST_BIN)

# Every 40th tune of a local HVSC copy, on all cores; prints a summary and the
# failing files. RSID=1 keeps only the RSID files (their first bytes are "RSID").
test-sid: build-host/sid_test
	@test -d "$(HVSC)" || { echo "no HVSC at $(HVSC) (set HVSC=...)"; exit 1; }
	@cd "$(HVSC)" && find MUSICIANS DEMOS GAMES -name '*.sid' | sort | awk 'NR%40==0' | \
		{ if [ -n "$(RSID)" ]; then tr '\n' '\0' | \
			xargs -0 env LC_ALL=C awk 'FNR == 1 && /^RSID/ { print FILENAME } { nextfile }'; \
			else cat; fi; } | \
		tr '\n' '\0' | xargs -0 -n 1 -P $(JOBS) $(CURDIR)/build-host/sid_test > $(CURDIR)/build-host/sweep.txt; \
		cd $(CURDIR) && LC_ALL=C awk '{print $$1, $$3}' build-host/sweep.txt | LC_ALL=C sort | uniq -c; \
		LC_ALL=C grep '^BAD' build-host/sweep.txt | LC_ALL=C cut -d: -f1 || true

test-rsid:
	@$(MAKE) --no-print-directory test-sid RSID=1

clean:
	rm -rf build-dk build-nano build-host
