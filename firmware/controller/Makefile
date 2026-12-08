# Host checks of the platform-free parts (the firmware itself: cmake, see README.md)
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wdouble-promotion -Werror -Isrc -I../common/scope

check: build-host/stream_test
	build-host/stream_test

build-host/stream_test: test/stream_test.c src/stream.c src/stream.h ../common/scope/dlist.c
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/stream_test.c src/stream.c ../common/scope/dlist.c -lm

clean:
	rm -rf build-host

.PHONY: check clean
