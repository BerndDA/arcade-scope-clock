# The firmware's shared C code as WebAssembly, each packed into a js/*-wasm.js
# file (base64), so the simulator stays plain files: no fetch, works from file://.
#   make          needs Emscripten (brew install emscripten)
C64 = ../../firmware/common/c64
SCOPE = ../../firmware/common/scope
SOUND = ../../firmware/common/sound
GIANA = ../../firmware/common/giana
BUBBLE = ../../firmware/common/bubble
VICE = ../../vice/vice/src
EMCC = emcc -O2 --no-entry -sSTANDALONE_WASM -sALLOW_MEMORY_GROWTH=0 -sFILESYSTEM=0

all: ../js/c64-wasm.js ../js/scope-wasm.js ../js/giana-wasm.js ../js/bubble-wasm.js ../js/kart-wasm.js ../js/sidkick-wasm.js

../js/c64-wasm.js: c64-glue.c $(C64)/c64.c $(C64)/c64.h $(C64)/cpu6502.c $(C64)/cpu6502.h $(SOUND)/sid_driver.c $(SOUND)/sid_driver.h $(SOUND)/trailer_cues.h pack.cjs
	$(EMCC) -DC64_RAW_SID -DC64_SID_IN -I$(C64) -I$(SOUND) c64-glue.c $(C64)/c64.c $(SOUND)/sid_driver.c -o c64.wasm \
		-sERROR_ON_UNDEFINED_SYMBOLS=0 -sINITIAL_MEMORY=262144 -sSTACK_SIZE=16384
	node pack.cjs c64.wasm $@ C64_WASM "the firmware's shared C64 emulator and sound driver (firmware/common/c64, firmware/common/sound)"
	rm -f c64.wasm

CRAZY = $(SCOPE)/../crazy
LUA = $(SCOPE)/../lua
CRAZY_SRC = $(addprefix $(CRAZY)/,crazy.c script.c acts.c sounds.c figures.c) $(wildcard $(LUA)/*.c) $(SCOPE)/../bubble/ember.c ../tools/mario-kart/smkdrivers.c ../tools/mario-world/smwhero.c
../js/scope-wasm.js: scope-glue.c $(CRAZY_SRC) $(wildcard $(CRAZY)/*.h $(LUA)/*.h) $(wildcard $(SCOPE)/*.c) $(SCOPE)/scope.h $(SCOPE)/game.h $(SOUND)/trailer_cues.h pack.cjs
	$(EMCC) -I$(SCOPE) -I$(CRAZY) -I$(SCOPE)/../bubble -I../tools/mario-kart -I../tools/mario-world scope-glue.c $(CRAZY_SRC) $(SCOPE)/*.c -o scope.wasm \
		-sSUPPORT_LONGJMP=wasm -sINITIAL_MEMORY=786432 -sSTACK_SIZE=65536   # 256 KB of it: a comics pack; Lua's errors are longjmps
	node pack.cjs scope.wasm $@ SCOPE_WASM "the firmware's picture code (firmware/common/scope)"
	rm -f scope.wasm

# Needs the VICE submodule, for the game's picture (git submodule update --init vice)
GIANA_SRC = $(GIANA)/giana_boot.c $(GIANA)/giana_game.c $(VICE)/video/scopegame.c $(C64)/c64.c $(C64)/d64.c $(SCOPE)/dlist.c
../js/giana-wasm.js: giana-glue.c $(GIANA_SRC) $(wildcard $(GIANA)/*.h) $(VICE)/scopegame.h $(VICE)/video/scopegame-atlas.h $(C64)/c64.h $(C64)/cpu6502.c $(C64)/cpu6502.h $(SCOPE)/scope.h pack.cjs
	$(EMCC) -DC64_RAW_SID -DC64_GAME -DC64_GAME_BOOT -I$(GIANA) -I$(VICE) -I$(C64) -I$(SCOPE) giana-glue.c $(GIANA_SRC) -o giana.wasm \
		-sINITIAL_MEMORY=655360 -sSTACK_SIZE=65536
	node pack.cjs giana.wasm $@ GIANA_WASM "GIANA SISTERS without the game: the C64 emulator, its start from a disk image, its picture (firmware/common/giana, VICE's video/scopegame.c, GPL 2 or later)"
	rm -f giana.wasm

BUBBLE_SRC = $(BUBBLE)/bubble_boot.c $(BUBBLE)/bubble_game.c $(BUBBLE)/ember.c $(C64)/c64.c $(C64)/d64.c $(SCOPE)/dlist.c $(SCOPE)/sprite.c
../js/bubble-wasm.js: bubble-glue.c $(BUBBLE_SRC) $(wildcard $(BUBBLE)/*.h) $(C64)/c64.h $(C64)/d64.h $(C64)/cpu6502.c $(C64)/cpu6502.h $(SCOPE)/scope.h pack.cjs
	$(EMCC) -DC64_RAW_SID -DC64_GAME -DC64_GAME_BOOT -I$(BUBBLE) -I$(C64) -I$(SCOPE) bubble-glue.c $(BUBBLE_SRC) -o bubble.wasm \
		-sINITIAL_MEMORY=655360 -sSTACK_SIZE=65536
	node pack.cjs bubble.wasm $@ BUBBLE_WASM "BUBBLE BOBBLE without the game: the C64 emulator, its start from a disk image, the clock's picture of level 1 (firmware/common/bubble)"
	rm -f bubble.wasm

# Needs the DSP-1's emulation in ../../build/snes/dsp1 (make get in ../tools/mario-kart)
SNES = ../../firmware/common/snes
KART = ../../firmware/kart/src
SMK = ../tools/mario-kart
DSP1 = ../../build/snes/dsp1
KART_FLAGS = -DSMK_LINES=300 -DSMK_VERTS=1800 -DSMK_TEXT_LIST=picture_list -DSCOPE_DL_MAX=1100 -Ikart -I$(KART) -I$(SNES) -I$(SNES)/test -I$(SMK) -I$(SCOPE)
KART_SRC = kart-glue.c $(KART)/picture.c $(KART)/scene.c $(KART)/sound.c $(SNES)/console.c $(SNES)/w65.c $(SNES)/spc.c $(SNES)/sdsp.c $(SMK)/smklines.c $(SMK)/smkmenus.c $(SMK)/smkdrivers.c $(SMK)/smksid.c $(SCOPE)/dlist.c
../js/kart-wasm.js: $(KART_SRC) $(SMK)/dsp1.cpp $(wildcard kart/*.h $(KART)/*.h $(SNES)/*.h $(SNES)/test/*.h $(SMK)/*.h) $(SCOPE)/scope.h pack.cjs
	em++ -O2 -w -std=c++11 -fno-exceptions -fno-rtti -I$(DSP1) -I$(SMK) -c $(SMK)/dsp1.cpp -o dsp1.o
	$(EMCC) $(KART_FLAGS) $(KART_SRC) dsp1.o -o kart.wasm -sINITIAL_MEMORY=2097152 -sSTACK_SIZE=131072
	node pack.cjs kart.wasm $@ KART_WASM "Super Mario Kart without the game: our SNES, the strokes, the SID's writes (firmware/kart, GPL-3.0: with bsnes' DSP-1)"
	rm -f kart.wasm dsp1.o

# The SIDKick as the SNES' sound chip, for pico.html: its own firmware's code
SIDKICK = ../../firmware/sidkick/src
SIDKICK_SRC = sidkick-glue.c $(SIDKICK)/player.c $(SNES)/slink.c $(SNES)/schip.c
../js/sidkick-wasm.js: $(SIDKICK_SRC) $(SIDKICK)/player.h $(SIDKICK)/bus.h $(SNES)/slink.h $(SNES)/schip.h pack.cjs
	$(EMCC) -I$(SIDKICK) -I$(SNES) $(SIDKICK_SRC) -o sidkick.wasm -sINITIAL_MEMORY=262144 -sSTACK_SIZE=16384
	node pack.cjs sidkick.wasm $@ SIDKICK_WASM "the SIDKick pico's firmware as the SNES' sound chip, without its bus and DAC (firmware/sidkick, firmware/common/snes)"
	rm -f sidkick.wasm

clean:
	rm -f *.wasm *.o ../js/c64-wasm.js ../js/scope-wasm.js ../js/giana-wasm.js ../js/bubble-wasm.js ../js/kart-wasm.js ../js/sidkick-wasm.js

.PHONY: all clean
