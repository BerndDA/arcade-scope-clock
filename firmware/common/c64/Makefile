# C64 emulator: host tests with the Mac's own compiler.
#   make test       CPU functional test and the HVSC sample
#   make test-cpu   only the CPU functional test
#   make test-rsid  only the RSID tunes of the sample (quick)
#   make test-paged the sample flat and with C64_PAGED (the ESP32's RAM in pages):
#                   every tune must write the same; then the pages per tune
#   make clean

HVSC ?= $(HOME)/Downloads/C64Music
TEST_BIN = test/6502_functional_test.bin
JOBS ?= $(shell sysctl -n hw.ncpu 2>/dev/null || nproc)
TEST_URL =https://github.com/Klaus2m5/6502_65C02_functional_tests/raw/master/bin_files/6502_functional_test.bin

.PHONY: test test-cpu test-sid test-rsid test-paged clean

test: test-cpu test-sid test-paged

build-host:
	mkdir -p $@

build-host/cpu_test: test/cpu_test.c cpu6502.c cpu6502.h | build-host
	cc -O2 -Wall -Wextra -o $@ test/cpu_test.c cpu6502.c

build-host/sid_test: test/sid_test.c c64.c c64.h cpu6502.c cpu6502.h | build-host
	cc -O2 -Wall -Wextra -o $@ test/sid_test.c c64.c

build-host/sid_test_paged: test/sid_test.c c64.c c64.h cpu6502.c cpu6502.h | build-host
	cc -O2 -Wall -Wextra -DC64_PAGED -o $@ test/sid_test.c c64.c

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

test-paged: build-host/sid_test build-host/sid_test_paged
	@test -d "$(HVSC)" || { echo "no HVSC at $(HVSC) (set HVSC=...)"; exit 1; }
	@test/paged.sh "$(HVSC)" $(JOBS)

test-rsid:
	@$(MAKE) --no-print-directory test-sid RSID=1

clean:
	rm -rf build-host
