# Picture code: host checks.
#   make check   compile with the Pico's strictness (no double math), play BEAM RUNNER's levels
#                to their exits (tools/runner_test.c), then compare with the
#                simulator's former JavaScript (simulator/tools/port-check.js; rebuild the
#                WebAssembly first: make -C ../../../simulator/wasm)
#   make kiwi-answers   fetch KIWI DES SCHICKSALS' answers again into kiwi_answers.c (checked in);
#                then rebuild the WebAssembly and the firmware
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wdouble-promotion -Wshadow -Werror

check:
	mkdir -p build-host
	for f in *.c; do cc $(CFLAGS) -c $$f -o build-host/$${f%.c}.o || exit 1; done
	cc $(subst c11,gnu11,$(CFLAGS)) -I. -o build-host/runner_test tools/runner_test.c dlist.c sfx.c runner_levels.c -lm
	build-host/runner_test
	node ../../../simulator/tools/port-check.js

kiwi-answers:
	node tools/kiwi-answers.js

clean:
	rm -rf build-host

.PHONY: check kiwi-answers clean
