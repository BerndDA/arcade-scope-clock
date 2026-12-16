# VICE, the C64 emulator (our fork, the submodule ../../vice), with the clock: README.md
#   make vice     build it, in build-vice/
#   make vice-run ARGS="game.d64"     start it, with the clock's SID board (over USB) as its SID
#   make vice-scope ARGS="game.d64"   with its picture on the clock (scene VIDEO), the sound on the Mac
#   make vice-game ARGS="giana.d64"   games it knows as shapes, like a vector arcade game (title screens as pictures)
#   make fake     a pseudo-terminal in place of the clock, to try VICE's SID without hardware

# From a copy of the submodule: autogen.sh and configure leave files all over the source tree.
# Needs from Homebrew: autoconf automake pkgconf xa dos2unix sdl2 sdl2_image libusb
VICE_UI ?= --enable-sdl2ui
vice:
	@[ -f ../../vice/vice/configure.ac ] || { echo "VICE is missing: git submodule update --init vice"; exit 1; }
	mkdir -p build-vice
	rsync -a ../../vice/vice/ build-vice/
	cd build-vice && { [ configure -nt configure.ac ] || ./autogen.sh; }
	cd build-vice && { [ config.status -nt configure ] || ./configure $(VICE_UI) --disable-pdf-docs --disable-html-docs; }
	$(MAKE) -C build-vice -j8

ARGS ?=
vice-run:
	build-vice/src/x64sc -directory $(CURDIR)/build-vice/data -sidengine 9 $(ARGS)
vice-scope:
	build-vice/src/x64sc -directory $(CURDIR)/build-vice/data -scopevideo $(ARGS)
vice-game:
	build-vice/src/x64sc -directory $(CURDIR)/build-vice/data -scopevideo -scopevideomode 2 $(ARGS)

# The clock's end of the link, without the clock (test/fake_clock.c)
fake:
	mkdir -p build-host
	cc -std=c11 -Wall -Wextra -g -I../common/vice test/fake_clock.c ../common/vice/vice_link.c -o build-host/fake_clock
	build-host/fake_clock build-host/writes.txt

.PHONY: vice vice-run vice-scope vice-game fake
