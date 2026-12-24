# The player of the Amiga's .mod files, on the Mac.
#   make check             our own song (test/song.py): to its end, in any pieces, damaged files; and beside libxmp, if it is
#                          installed (brew install libxmp)
#   make against MOD=file.mod   another one beside libxmp (SHOW=1: where they differ)
#   make wav MOD=file.mod  build-host/mod.wav: as the clock plays it, but with 16 bits
FLAGS = -std=gnu11 -O2 -g -Wall -Wextra -Wdouble-promotion -Wshadow -Werror -I.
XMP = $(shell pkg-config --cflags --libs libxmp 2>/dev/null)
MOD ?= build-host/song.mod
B = build-host

check: $(B)/mod_test $(B)/song.mod $(B)/song8.mod $(if $(XMP),$(B)/against)
	$(B)/mod_test $(B)/song.mod
	$(B)/mod_test $(B)/song8.mod
	$(if $(XMP),$(B)/against $(B)/song.mod $(B)/song8.mod,@echo "without libxmp: not compared")
against: $(B)/against $(B)/song.mod
	$(B)/against "$(MOD)"
wav: $(B)/against $(B)/song.mod
	WAV=$(B)/mod.wav $(B)/against "$(MOD)"

$(B)/song.mod $(B)/song8.mod: test/song.py
	@mkdir -p $(B)
	python3 test/song.py $@ $(if $(findstring 8,$@),8,4)
$(B)/mod_test: test/mod_test.c mod.c mod.h
	@mkdir -p $(B)
	cc $(FLAGS) -fsanitize=address,undefined -fno-sanitize-recover -o $@ test/mod_test.c mod.c -lm
$(B)/against: test/against.c mod.c mod.h
	@mkdir -p $(B)
	cc $(FLAGS) -Wno-double-promotion -o $@ test/against.c mod.c $(XMP) -lm
clean:
	rm -rf $(B)
.PHONY: check against wav clean
