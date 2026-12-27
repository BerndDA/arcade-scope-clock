# CRAZY CLOCK: host checks.
#   make check             every act, built-in and in more/, at many times of the day; broken ones; an hour of it
#   make act ACT=x.lua     only this one, more often: what a new act has to pass
#   make stills [ACT=..]   pictures, 8 of each act: build-host/stills.png; SEED=3 for others
KART = ../../../simulator/tools/mario-kart
WORLD = ../../../simulator/tools/mario-world
SRC = crazy.c sounds.c script.c acts.c figures.c ../bubble/ember.c $(KART)/smkdrivers.c $(WORLD)/smwhero.c ../scope/dlist.c ../scope/sfx.c ../scope/trailer.c
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Wno-gnu -Wdouble-promotion -Werror -I. -I../scope -I../bubble -I../sound -I$(KART) -I$(WORLD) -I../../controller/test
SAN = -fsanitize=address,undefined -fno-sanitize-recover
SEED = 7
NEW = $(sort $(wildcard more/*.lua))

check: build-host/crazy_test
	python3 tools/acts.py | cmp - acts.c
	build-host/crazy_test $(NEW)
act: build-host/crazy_test
	build-host/crazy_test --only $(ACT)
acts.c: tools/acts.py crazy.h $(wildcard acts/*.lua)
	python3 tools/acts.py > $@.new && mv $@.new $@
build-host/lua/%.o: ../lua/%.c $(wildcard ../lua/*.h)
	@mkdir -p build-host/lua
	cc -std=gnu11 -O2 $(SAN) -c -o $@ $<
build-host/crazy_test: test/crazy_test.c $(SRC) $(patsubst ../lua/%.c,build-host/lua/%.o,$(wildcard ../lua/*.c)) $(wildcard *.h ../scope/*.h) ../../controller/test/svg.h
	cc $(CFLAGS) $(SAN) -o $@ test/crazy_test.c $(SRC) build-host/lua/*.o -lm
stills: build-host/crazy_test
	@rm -rf build-host/stills && mkdir -p build-host/stills
	build-host/crazy_test $(if $(ACT),--only $(ACT),$(NEW)) --stills build-host/stills $(SEED)
	python3 test/sheet.py build-host/stills build-host/stills.png
clean:
	rm -rf build-host
.PHONY: check act stills clean
