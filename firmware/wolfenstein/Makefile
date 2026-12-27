# Wolfenstein 3D on the clock's Pico 2 W, a firmware of its own: README.md
#   make build     build/scope_wolf.uf2 (Pico SDK from ../controller/env.sh; the engine and its data from make get in
#                  ../../simulator/tools/wolfenstein). The data is in it: never in the repo
#   make flash     the game into Kart's place beside the clock (../boot), and start it; and a copy for the clock's server
#   make image     only that copy: WOLFENSTEIN in the clock's menu loads it
#   make viewer    the picture live over USB, in Chrome (../controller's viewer page); Ctrl+C stops it
#   make check     on the Mac: the lean engine's strokes are the original's, over the game's four demos; its AdLib beside
#                  the original's
WOLF = $(abspath ../../build/wolf)
SRC = $(WOLF)/intenseflow/src
SIM = ../../simulator/tools/wolfenstein
DOOMSIM = ../../simulator/tools/doom
H = build-host
DATA = $(H)/data.bin
LEAN = $(wildcard engine/*.cpp)
FILES = $(shell awk '!/^\#/ && NF { print $$1 }' engine.txt)
HEADS = $(wildcard engine/*.h engine/SDL3/*.h src/*.h $(SIM)/*.h $(DOOMSIM)/*.h ../common/scope/*.h)
NAMES = -DPROJECT_NAME='"Wolfenstein"' -DPROJECT_VERSION='"scope-clock"' -DPROJECT_STRING='"Wolfenstein"' -DPROJECT_LOWERNAME='"wolf"' -DARTSEXTERN -DDEMOSEXTERN -DPLAYDEMOLIKEORIGINAL
INC = -include engine/lean.h -I engine -I $(SIM) -I $(DOOMSIM) -I ../common/scope -isystem $(SRC)
CXX = c++ -std=gnu++17 -g -O2 -fsanitize=address,undefined -fno-sanitize=alignment,shift,signed-integer-overflow $(NAMES) $(INC)
WARN = -Wall -Wextra -Wdouble-promotion -Wno-unused-parameter -Wno-missing-field-initializers -Wno-c99-designator

PICO = . ../controller/env.sh &&
build: $(H)/engine/cut $(DATA)
	$(PICO) cmake -S . -B build -DCMAKE_BUILD_TYPE=MinSizeRel > /dev/null && ninja -C build

IMAGES = ../../server/firmware
image: build
	@mkdir -p $(IMAGES)
	cp build/scope_wolf.bin $(IMAGES)/wolf.bin.new && mv $(IMAGES)/wolf.bin.new $(IMAGES)/wolf.bin
	python3 ../controller/tools/serve.py --write > /dev/null
flash: build
	$(MAKE) -C ../boot load N=2 BIN=$(CURDIR)/build/scope_wolf.bin
	python3 ../kart/tools/start.py wolf
viewer:
	$(MAKE) -C ../controller viewer

# The engine's files without what we cut out of them (engine.txt)
$(H)/engine/cut: engine.txt tools/lean.py
	python3 tools/lean.py $(SRC) $(H)/engine
	@touch $@
# The game's data for the flash, by the original engine
$(DATA): tools/pack.cpp engine/data.h $(SIM)/wolftrace.cpp $(SIM)/build.js
	@mkdir -p $(H)/run
	node -e "require('$(abspath $(SIM))/build.js').pack()"
	cd $(WOLF)/data && ../obj-wolf_pack/wolf_pack $(CURDIR)/$@.new $(CURDIR)/$(H)/run && mv $(CURDIR)/$@.new $(CURDIR)/$@

$(H)/e/%.o: $(H)/engine/cut $(HEADS) Makefile
	@mkdir -p $(H)/e
	$(CXX) -w $(if $(filter wl_main,$*),-Dmain=wolf_main -DPlayDemo=wolf_demo) -c $(H)/engine/$*.cpp -o $@
$(H)/o/%.o: engine/%.cpp $(HEADS) Makefile
	@mkdir -p $(H)/o
	$(CXX) $(WARN) -c $< -o $@
$(H)/o/%.o: $(SIM)/%.cpp $(HEADS) Makefile
	@mkdir -p $(H)/o
	$(CXX) $(WARN) -c $< -o $@
$(H)/o/doomtext.o: $(DOOMSIM)/doomtext.c $(HEADS) Makefile
	@mkdir -p $(H)/o
	cc -std=gnu99 -g -O2 $(WARN) -I $(DOOMSIM) -I ../common/scope -c $< -o $@
$(H)/lean_host: test/lean_host.cpp $(patsubst engine/%.cpp,$(H)/o/%.o,$(LEAN)) $(patsubst %.cpp,$(H)/e/%.o,$(FILES)) $(patsubst %,$(H)/o/%.o,wolflines wolfart wolfscreen doomtext)
	$(CXX) $(WARN) $^ -o $@

# Our AdLib chip beside the engine's exact one: all songs and effects
$(H)/sound: test/sound.cpp engine/adlib.cpp $(HEADS) Makefile
	@mkdir -p $(H)/o
	cc -O2 -w -I $(SRC)/opl3 -c $(SRC)/opl3/opl3.c -o $(H)/o/opl3.o
	c++ -std=gnu++17 -O2 $(NAMES) $(INC) $(WARN) test/sound.cpp engine/adlib.cpp $(H)/o/opl3.o -o $@
sounds: $(H)/sound $(DATA)
	@$(H)/sound $(DATA) compare > $(H)/sounds.log || { cat $(H)/sounds.log; exit 1; }
	@tail -1 $(H)/sounds.log

check: $(H)/lean_host $(DATA)
	@node -e "require('$(abspath $(SIM))/build.js').host()"
	@$(MAKE) --no-print-directory -j5 check0 check1 check2 check3 sounds
check0 check1 check2 check3: check%:
	@mkdir -p $(H)/demo$*
	@cd $(WOLF)/data && ../obj-wolf_host/wolf_host $(CURDIR)/$(H)/demo$*/original demo$*:all -- --configdir $(CURDIR)/$(H)/demo$* --demotest --res 320 200 > $(CURDIR)/$(H)/demo$*/original.log 2>&1
	@$(H)/lean_host $(DATA) $(H)/demo$*/lean demo$* > $(H)/demo$*/lean.log 2>&1 || { tail -5 $(H)/demo$*/lean.log; exit 1; }
	@printf 'demo $*: '; python3 test/compare.py $(H)/demo$*/original $(H)/demo$*/lean

.PHONY: build image flash viewer check sounds check0 check1 check2 check3
