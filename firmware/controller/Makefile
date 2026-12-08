# Host checks of the platform-free parts (the firmware itself: cmake, see README.md)
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wdouble-promotion -Werror -Isrc -I../common/scope

check: build-host/stream_test
	build-host/stream_test

build-host/stream_test: test/stream_test.c src/stream.c src/stream.h ../common/scope/dlist.c
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/stream_test.c src/stream.c ../common/scope/dlist.c -lm

# The menu as the beam would draw it: build-host/menu-1..3.png, the third also
# as docs/menu.png for the README (needs rsvg-convert)
preview: build-host/preview
	build-host/preview
	for n in 1 2 3; do rsvg-convert build-host/menu-$$n.svg -o build-host/menu-$$n.png; done
	cp build-host/menu-3.png docs/menu.png

build-host/preview: test/preview.c src/menu.c src/menu.h $(wildcard ../common/scope/*.c ../common/scope/*.h)
	@mkdir -p build-host
	cc $(CFLAGS) -o $@ test/preview.c src/menu.c $(wildcard ../common/scope/*.c) -lm

clean:
	rm -rf build-host

.PHONY: check preview clean
