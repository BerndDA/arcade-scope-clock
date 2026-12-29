# Jack in the Dark on the clock's Pico 2 W, a firmware of its own: README.md
#   make build     build/scope_jack.uf2 (Pico SDK from ../controller/env.sh; the engine and the game's files from make get
#                  in ../../simulator/tools/jack). The game is in it: never in the repo. LANGUAGE=DEUTSCH, FRANCAIS,
#                  ITALIANO, ESPAGNOL: its texts (after make clean)
#   make flash     the game into Kart's place beside the clock (../boot), and start it; and a copy for the clock's server
#   make image     only that copy: JACK IN THE DARK in the clock's menu loads it
#   make viewer    the picture live over USB, in Chrome (../controller's viewer page); Ctrl+C stops it
#   make check     on the Mac: the lean engine's strokes are the original's, on a way through the game and through its
#                  menus (but for the windows themselves), and in the demo, the whole game; the song beside the original's (build-host/song/song.wav)
#   make still FRAMES=1000,2300 [KEYS=...]   frames of the lean engine as PNGs, to build-host/still
JACK = $(abspath ../../build/jack)
SRC = $(JACK)/fitd/FitdLib
SIM = ../../simulator/tools/jack
DOOMSIM = ../../simulator/tools/doom
H = build-host
DATA = $(H)/data.bin
LANGUAGE = ENGLISH
FILES = $(shell awk '/^[A-Za-z0-9]+\.cpp/ { print $$1 }' engine.txt)
ADLIB = ../wolfenstein/engine
LEAN = $(notdir $(wildcard engine/*.cpp)) adlib.cpp
STROKES = jackseen.cpp jacklines.cpp jackfly.cpp jackdemo.cpp
HEADS = $(wildcard engine/*.h $(SIM)/*.h $(DOOMSIM)/*.h ../common/scope/*.h $(ADLIB)/adlib.h)
INC = -DNDEBUG -DJACK_FINE=1 -DJACK_LEAN -include engine/config.h -I engine -I $(SIM) -I $(DOOMSIM) -I ../common/scope -isystem $(H)/engine -isystem $(SIM)/stub
CXX = c++ -std=gnu++20 -g -O2 -fsanitize=address,undefined -fno-sanitize=alignment,shift,signed-integer-overflow $(INC)
WARN = -Wall -Wextra -Wdouble-promotion -Wno-unused-parameter -Wno-missing-field-initializers

PICO = . ../controller/env.sh &&
build: $(H)/engine/cut $(DATA)
	$(PICO) cmake -S . -B build -DCMAKE_BUILD_TYPE=MinSizeRel > /dev/null && ninja -C build

IMAGES = ../../server/firmware
image: build
	@mkdir -p $(IMAGES)
	cp build/scope_jack.bin $(IMAGES)/jack.bin.new && mv $(IMAGES)/jack.bin.new $(IMAGES)/jack.bin
	python3 ../controller/tools/serve.py --write > /dev/null
flash: build
	$(MAKE) -C ../boot load N=2 BIN=$(CURDIR)/build/scope_jack.bin
	python3 ../kart/tools/start.py jack
viewer:
	$(MAKE) -C ../controller viewer
clean:
	rm -rf build $(H)

# The engine's files as engine.txt has them
$(H)/engine/cut: engine.txt tools/lean.py
	python3 tools/lean.py $(SRC) $(H)/engine
	@touch $@
# The game's data for the flash, by the original engine
$(DATA): tools/pack.cpp engine/data.h engine/view.h $(SIM)/jackart.cpp $(SIM)/jacktrace.cpp $(SIM)/jackroom.cpp $(SIM)/jackfly_make.cpp $(SIM)/jackfly.h $(SIM)/build.js
	@mkdir -p $(H)
	node -e "require('$(abspath $(SIM))/build.js').pack()"
	cd $(JACK)/data && ../obj/jack_pack $(CURDIR)/$@.new $(LANGUAGE) && mv $(CURDIR)/$@.new $(CURDIR)/$@

$(H)/e/%.o: $(H)/engine/cut $(HEADS) Makefile
	@mkdir -p $(H)/e
	$(CXX) -w -c $(H)/engine/$*.cpp -o $@
$(H)/o/%.o: engine/%.cpp $(H)/engine/cut $(HEADS) Makefile
	@mkdir -p $(H)/o
	$(CXX) $(WARN) -c $< -o $@
$(H)/o/%.o: $(ADLIB)/%.cpp $(H)/engine/cut $(HEADS) Makefile
	@mkdir -p $(H)/o
	$(CXX) $(WARN) -c $< -o $@
$(H)/o/%.o: $(SIM)/%.cpp $(H)/engine/cut $(HEADS) Makefile
	@mkdir -p $(H)/o
	$(CXX) $(WARN) -c $< -o $@
$(H)/o/doomtext.o: $(DOOMSIM)/doomtext.c $(HEADS) Makefile
	@mkdir -p $(H)/o
	cc -std=gnu99 -g -O2 $(WARN) -I $(DOOMSIM) -I ../common/scope -c $< -o $@
$(H)/lean_host: test/lean_host.cpp $(FILES:%.cpp=$(H)/e/%.o) $(LEAN:%.cpp=$(H)/o/%.o) $(STROKES:%.cpp=$(H)/o/%.o) $(H)/o/doomtext.o
	c++ -std=gnu++20 -g -O2 -fsanitize=address,undefined -I engine -I $(SIM) -I $(DOOMSIM) -I ../common/scope $(WARN) $^ -o $@

# Past the intro into the house, then through its rooms; or the menus: the inventory, the game's own
IN = .60,S4,.60,S4,.60,S4,.60,S4,.60,S4,.60,S4,.60,S4,.60,S4,.60,S4,.60,S4,.60,S4,.60,S4,.800
WALK = $(IN),L180,U1430,L200,U300,L120,U150,R110,U540,R195,U400
MENUS = $(IN),L60,N4,.60,D4,.30,S4,.40,D4,.30,U4,.30,B4,.40,B4,.80,E4,.60,D4,.30,U4,.30,E4,.100,L120,U600
KEYS = $(WALK)
check: $(H)/lean_host $(DATA)
	@node -e "require('$(abspath $(SIM))/build.js').coarse()"
	@$(MAKE) --no-print-directory -j5 check-walk check-menus check-song check-demo check-behind
check-walk: WAY = $(WALK)
check-menus: WAY = $(MENUS)
check-walk check-menus: check-%:
	@mkdir -p $(H)/$*
	@cd $(JACK)/data && ../obj/jack_host1 $(CURDIR)/$(H)/$*/original all $(WAY) > /dev/null
	@$(H)/lean_host $(DATA) $(H)/$*/lean $(WAY) 2> $(H)/$*/lean.log || { tail -20 $(H)/$*/lean.log; exit 1; }
	@tail -1 $(H)/$*/lean.log
	@printf '$*: '; python3 test/compare.py $(H)/$*/original $(H)/$*/lean $(filter menus,$*)
check-song:
	@mkdir -p $(H)/song
	@node -e "require('$(abspath $(SIM))/build.js').song()"
	@cd $(JACK)/data && ../obj/jack_song $(CURDIR)/$(H)/song/original
	@$(H)/lean_host $(DATA) $(H)/song/lean song
	@python3 test/song.py $(H)/song/original $(H)/song/lean 14084 $(H)/song/song.wav
# The whole demo, to the game's end: the original engine and ours, stroke by stroke; and with the camera behind
check-behind: export JACK_FOLLOW = 1
check-demo check-behind: check-%:
	@mkdir -p $(H)/$*
	@cd $(JACK)/data && JACK_DEMO=1 ../obj/jack_host1 $(CURDIR)/$(H)/$*/original all > /dev/null
	@$(H)/lean_host $(DATA) $(H)/$*/lean demo 2> $(H)/$*/lean.log || { tail -20 $(H)/$*/lean.log; exit 1; }
	@tail -1 $(H)/$*/lean.log
	@printf '$*: '; python3 test/compare.py $(H)/$*/original $(H)/$*/lean demo
still: $(H)/lean_host $(DATA)
	@$(H)/lean_host $(DATA) $(H)/still.bin $(KEYS)
	@node test/still.js $(H)/still.bin $(FRAMES) $(H)/still

.PHONY: build image flash viewer check check-walk check-menus check-song check-demo check-behind still clean
.SECONDARY:
