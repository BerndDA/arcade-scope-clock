# The clock's sound driver: host checks.
#   make check   compile with the Pico's strictness (no double math), then compare with the
#                simulator's former JavaScript driver (simulator/tools/port-check-sound.js; rebuild
#                the WebAssembly first: make -C ../../../simulator/wasm)
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wdouble-promotion -Wshadow -Werror

check:
	mkdir -p build-host
	cc $(CFLAGS) -c sid_driver.c -o build-host/sid_driver.o
	cc $(CFLAGS) -c sid_env.c -o build-host/sid_env.o
	cc $(CFLAGS) -c digi.c -o build-host/digi.o
	cc $(CFLAGS) -c digi_levels.c -o build-host/digi_levels.o
	cc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -o build-host/digi_test digi_test.c digi.c digi_levels.c -lm
	build-host/digi_test
	node ../../../simulator/tools/port-check-sound.js

clean:
	rm -rf build-host

.PHONY: check clean
