# The shared C64 emulator (firmware/common/c64) as WebAssembly, packed into js/c64-wasm.js
# (base64), so the simulator stays plain files: no fetch, works from file://.
#   make          needs Emscripten (brew install emscripten)
SRC = ../../firmware/common/c64
OUT = ../js/c64-wasm.js

$(OUT): glue.c $(SRC)/c64.c $(SRC)/c64.h $(SRC)/cpu6502.c $(SRC)/cpu6502.h pack.cjs
	emcc -O2 -DC64_RAW_SID -DC64_SID_IN -I$(SRC) glue.c $(SRC)/c64.c -o c64.wasm \
		--no-entry -sSTANDALONE_WASM -sERROR_ON_UNDEFINED_SYMBOLS=0 -sINITIAL_MEMORY=262144 \
		-sSTACK_SIZE=16384 -sALLOW_MEMORY_GROWTH=0 -sFILESYSTEM=0
	node pack.cjs c64.wasm $(OUT)
	rm -f c64.wasm

clean:
	rm -f c64.wasm $(OUT)
