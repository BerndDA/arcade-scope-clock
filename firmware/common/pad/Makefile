# The clock's and the gamepad's messages (padlink.h). make check: on the Mac, the HMAC against Python's
KEY = ../../../build/pad
check:
	python3 key.py
	mkdir -p build-host
	cc -std=c11 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Werror -I$(KEY) -o build-host/test test.c padlink.c
	build-host/test
	for t in "" a "The clock lends the pad its login" "$$(printf '%0200d' 7)"; do [ -z "$$t" ] || \
	  [ "$$(build-host/test "$$t")" = "$$(python3 -c 'import sys, hmac, key; print(hmac.new(key.key(), sys.argv[1].encode(), "sha256").hexdigest())' "$$t")" ] || exit 1; done; echo "HMAC as Python's: ok"
.PHONY: check
