# The firmware's shared C code as WebAssembly, each packed into a js/*-wasm.js
# file (base64), so the simulator stays plain files: no fetch, works from file://.
#   make          needs Emscripten (brew install emscripten)
C64 = ../../firmware/common/c64
SCOPE = ../../firmware/common/scope
EMCC = emcc -O2 --no-entry -sSTANDALONE_WASM -sALLOW_MEMORY_GROWTH=0 -sFILESYSTEM=0

all: ../js/c64-wasm.js ../js/scope-wasm.js

../js/c64-wasm.js: c64-glue.c $(C64)/c64.c $(C64)/c64.h $(C64)/cpu6502.c $(C64)/cpu6502.h pack.cjs
	$(EMCC) -DC64_RAW_SID -DC64_SID_IN -I$(C64) c64-glue.c $(C64)/c64.c -o c64.wasm \
		-sERROR_ON_UNDEFINED_SYMBOLS=0 -sINITIAL_MEMORY=262144 -sSTACK_SIZE=16384
	node pack.cjs c64.wasm $@ C64_WASM "the firmware's shared C64 emulator (firmware/common/c64)"
	rm -f c64.wasm

../js/scope-wasm.js: scope-glue.c $(wildcard $(SCOPE)/*.c) $(SCOPE)/scope.h pack.cjs
	$(EMCC) -I$(SCOPE) scope-glue.c $(SCOPE)/*.c -o scope.wasm \
		-sINITIAL_MEMORY=262144 -sSTACK_SIZE=65536
	node pack.cjs scope.wasm $@ SCOPE_WASM "the firmware's picture code (firmware/common/scope)"
	rm -f scope.wasm

clean:
	rm -f *.wasm ../js/c64-wasm.js ../js/scope-wasm.js

.PHONY: all clean
