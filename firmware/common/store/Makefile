# The clock's files in the flash, on the Mac.
#   make check   the store with the power cut at random moments, then the controller's tools/store.py against it
CFLAGS = -std=c11 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -Wdouble-promotion -Werror -I.

build-host/store_test: test/store_test.c store.c store.h store_link.c store_link.h
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/store_test.c store.c store_link.c

check: build-host/store_test
	build-host/store_test
	python3 test/tool_test.py build-host/store_test

clean:
	rm -rf build-host

.PHONY: check clean
