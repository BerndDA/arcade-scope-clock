# MIDI on the SID (midi_sid.h): host test, and a .mid as it will sound.
#   make check
#   make wav MID=song.mid [OUT=song.wav]   on a reSID (from the VICE build: make vice in ../../sid-bridge)
CFLAGS = -std=c11 -O2 -g -Wall -Wextra -Wdouble-promotion -Werror

check:
	mkdir -p build-host
	cc $(CFLAGS) -fsanitize=address,undefined midi_test.c midi_sid.c midi_ble.c smf.c -lm -o build-host/midi_test
	build-host/midi_test

RESID = ../../sid-bridge/build-vice/src/resid
OUT ?= $(basename $(notdir $(MID))).wav
wav: build-host/midi_wav
	build-host/midi_wav "$(MID)" "$(OUT)"

build-host/midi_wav: midi_wav.cpp midi_sid.c midi_sid.h smf.c smf.h
	mkdir -p build-host
	cc $(CFLAGS) -c midi_sid.c -o build-host/midi_sid.o
	cc -std=c11 -O2 -Wall -Wextra -c smf.c -o build-host/smf.o
	c++ -O2 -I$(RESID) midi_wav.cpp build-host/midi_sid.o build-host/smf.o $(RESID)/libresid.a -o build-host/midi_wav

.PHONY: check wav
