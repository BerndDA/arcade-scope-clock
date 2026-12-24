# The players of the Amiga's .mod files and of FastTracker 2's .xm, on the Mac.
#   make check             our own songs (test/song.py, test/xm_song.py): in any pieces, damaged files; and beside libxmp, if
#                          it is installed (brew install libxmp)
#   make against MOD=file.mod   another one beside libxmp (SHOW=1: where they differ)
#   make xm-against XM=folder   FastTracker's songs in it beside libxmp (default: server/mod)
#   make wav MOD=file      build-host/mod.wav: a .mod or .xm as the clock plays it, but with 16 bits
FLAGS = -std=gnu11 -O2 -g -Wall -Wextra -Wdouble-promotion -Wshadow -Werror -I. -I../scope
XMP = $(shell pkg-config --cflags --libs libxmp 2>/dev/null)
MOD ?= build-host/song.mod
XM ?= ../../../server/mod
B = build-host
CONVERT = python3 ../../controller/tools/xm.py

check: $(B)/mod_test $(B)/song.mod $(B)/song8.mod $(B)/xmc_test $(B)/song.xmc $(B)/amiga.xmc $(B)/four_test $(B)/song4.xmc $(if $(XMP),$(B)/against $(B)/xm_against)
	$(B)/mod_test $(B)/song.mod
	$(B)/mod_test $(B)/song8.mod
	$(B)/xmc_test $(B)/song.xmc
	$(B)/xmc_test $(B)/song4.xmc
	$(B)/four_test $(B)/song4.xmc $(B)/song48.xmc
	$(if $(XMP),$(B)/against $(B)/song.mod $(B)/song8.mod,@echo "without libxmp: not compared")
	$(if $(XMP),$(B)/xm_against $(B)/song.xmc $(B)/song.xm $(B)/amiga.xmc $(B)/amiga.xm)
against: $(B)/against $(B)/song.mod
	$(B)/against "$(MOD)"
xm-against: $(B)/xm_against
	find "$(XM)" -name '*.xm' -print0 | xargs -0 $(CONVERT) --out $(B)/xmc
	find "$(XM)" -name '*.xm' -print0 | xargs -0 -P6 -I{} sh -c '$(B)/xm_against "$(B)/xmc/$$(basename "$$1" .xm).xmc" "$$1"; true' _ {}
wav: $(B)/against $(B)/xm_against $(B)/song.mod
	case "$(MOD)" in *.xm) $(CONVERT) --out $(B)/xmc "$(MOD)" && WAV=$(B)/mod.wav $(B)/xm_against "$(B)/xmc/$$(basename "$(MOD)" .xm).xmc" "$(MOD)";; \
	*) WAV=$(B)/mod.wav $(B)/against "$(MOD)";; esac

$(B)/song.mod $(B)/song8.mod: test/song.py
	@mkdir -p $(B)
	python3 test/song.py $@ $(if $(findstring 8,$@),8,4)
$(B)/song.xmc $(B)/amiga.xmc: test/xm_song.py ../../controller/tools/xm.py
	@mkdir -p $(B)
	python3 test/xm_song.py $(basename $@).xm $@ $(if $(findstring amiga,$@),--amiga)
$(B)/song4.xmc: $(B)/song.xmc test/four_test.py
	python3 test/four_test.py $(B)/song.xm $@ $(B)/song48.xmc
$(B)/four_test: test/four_test.c xmc.c xmc.h
	@mkdir -p $(B)
	cc $(FLAGS) -fsanitize=address,undefined -fno-sanitize-recover -o $@ test/four_test.c xmc.c -lm
$(B)/mod_test: test/mod_test.c mod.c mod.h
	@mkdir -p $(B)
	cc $(FLAGS) -fsanitize=address,undefined -fno-sanitize-recover -o $@ test/mod_test.c mod.c -lm
$(B)/xmc_test: test/xmc_test.c song.c xmc.c mod.c $(wildcard *.h) ../scope/scope.h
	@mkdir -p $(B)
	cc $(FLAGS) -fsanitize=address,undefined -fno-sanitize-recover -o $@ test/xmc_test.c song.c xmc.c mod.c -lm
$(B)/against: test/against.c mod.c mod.h
	@mkdir -p $(B)
	cc $(FLAGS) -Wno-double-promotion -o $@ test/against.c mod.c $(XMP) -lm
$(B)/xm_against: test/xm_against.c xmc.c xmc.h
	@mkdir -p $(B)
	cc $(FLAGS) -Wno-double-promotion -o $@ test/xm_against.c xmc.c $(XMP) -lm
clean:
	rm -rf $(B)
.PHONY: check against xm-against wav clean
