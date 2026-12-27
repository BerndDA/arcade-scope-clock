# CRAZY CLOCK: host checks.
#   make check    every act at many times of the day (test/crazy_test.c)
#   make stills   pictures, 8 of each act: build-host/stills.png; SEED=3 for others
KART = ../../../simulator/tools/mario-kart
WORLD = ../../../simulator/tools/mario-world
SRC = crazy.c figures.c ../bubble/ember.c $(KART)/smkdrivers.c $(WORLD)/smwhero.c ../scope/dlist.c ../scope/sfx.c ../scope/trailer.c
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion -Werror -I. -I../scope -I../bubble -I../sound -I$(KART) -I$(WORLD) -I../../controller/test
SEED = 7

check: build-host/crazy_test
	build-host/crazy_test
build-host/crazy_test: test/crazy_test.c $(SRC) $(wildcard *.h ../scope/*.h) ../../controller/test/svg.h
	@mkdir -p build-host
	cc $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover -o $@ test/crazy_test.c $(SRC) -lm
stills: build-host/crazy_test
	@rm -rf build-host/stills && mkdir -p build-host/stills
	build-host/crazy_test build-host/stills $(SEED)
	python3 test/sheet.py build-host/stills build-host/stills.png
clean:
	rm -rf build-host
.PHONY: check stills clean
