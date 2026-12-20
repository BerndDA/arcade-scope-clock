# DOSBox Staging (our fork, the submodule ../../dosbox), for GTA 1 on the clock: README.md
#   make dosbox   build it, in build-dosbox/ (out of the source tree)
#   make gta      start GTA 1 in it: the game's own menu (K.EXE), then the game. GTA=... another copy of the game
#                 Ctrl+F10 (Cmd+F10 on a Mac): the emulated PC's memory to build/gta/mem/mem-NNN.bin;
#                 MEMDUMP=1000: that every 1000 ms of emulated time (16 MB each)
#                 the city as shapes to the clock's VIDEO scene, found on the network (CLOCK=<its address> if not)
#                 RECORD=1: all of it, start to end, as videos (build/gta/capture/videoNNNN.avi) and what the clock was sent (scope-<time>.bin)
#   make side     the last recording and the clock's picture side by side: build/gta/capture/side-<time>.mp4
#                 ZOOM=2: the city drawn again twice as wide, the game's screen a dim box in it (side-<time>-zoom2.mp4)

# CMake with Homebrew's libraries instead of vcpkg's (meson's files are stale in this release).
# Needs from Homebrew: cmake ninja pkgconf sdl2 sdl2_image opusfile speexdsp libpng fluid-synth iir1 mt32emu zlib-ng
# Homebrew's SDL2 (sdl2-compat) lacks the patch DOSBox makes to its own: its include folder isn't passed on, and the
# hint for the Mac's colour space is unknown (set, it does nothing: the colours stay sRGB)
BREW ?= /opt/homebrew
FLAGS = -I$(BREW)/include/SDL2 -DSDL_HINT_MAC_COLOR_SPACE=\"SDL_MAC_COLOR_SPACE\"
# gtacity.c, the city as lines, is the simulator's (simulator/tools/gta-city); DOSBox builds a copy of it
CITY = ../../simulator/tools/gta-city
SCOPE = ../../dosbox/src/scopeclock
dosbox:
	@[ -f ../../dosbox/CMakeLists.txt ] || { echo "DOSBox is missing: git submodule update --init dosbox"; exit 1; }
	@cmp -s $(CITY)/gtacity.c $(SCOPE)/gtacity.c && cmp -s $(CITY)/gtacity.h $(SCOPE)/gtacity.h || \
		{ echo "gtacity.c/.h differ from DOSBox's copy: cp $(CITY)/gtacity.[ch] $(SCOPE)/ (and commit it in the fork)"; exit 1; }
	[ -f build-dosbox/build.ninja ] || cmake -S ../../dosbox -B build-dosbox -G "Ninja Multi-Config" \
		-DIS_PRESET_USED=TRUE -DUSE_SYSTEM_LIBS=ON -DOPT_TESTS=OFF \
		-DCMAKE_FIND_PACKAGE_PREFER_CONFIG=ON -DCMAKE_PREFIX_PATH=$(BREW) \
		-DCMAKE_C_FLAGS='$(FLAGS)' -DCMAKE_CXX_FLAGS='$(FLAGS)' \
		-DCMAKE_EXE_LINKER_FLAGS="-L$(BREW)/lib -framework AudioToolbox -framework AudioUnit -framework IOKit"
	cmake --build build-dosbox --config Release

# The game is yours to bring (build/gta: cd/ the CD's files, iso/GTA1.iso the CD), never in the repo
GTA ?= $(abspath ../../build/gta)
MEMDUMP ?= 0
CLOCK ?=
RECORD ?=
ZOOM ?=
gta: $(GTA)/iso/GTA1.cue
	@[ -x build-dosbox/Release/dosbox ] || { echo "make dosbox first"; exit 1; }
	@[ -f "$(GTA)/cd/GTA.BAT" ] || { echo "GTA 1 not found in $(GTA)/cd"; exit 1; }
	mkdir -p "$(GTA)/mem" "$(GTA)/capture"
	DOSBOX_SCOPE_GTA="$(GTA)/cd/GTADATA" DOSBOX_SCOPE_CLOCK=$(CLOCK) DOSBOX_SCOPE_RECORD=$(if $(RECORD),"$(GTA)/capture") DOSBOX_MEMDUMP_DIR="$(GTA)/mem" DOSBOX_MEMDUMP_EVERY_MS=$(MEMDUMP) build-dosbox/Release/dosbox --noprimaryconf --nolocalconf -conf gta.conf --set capture_dir="$(GTA)/capture" \
		-c 'mount c "$(GTA)/cd"' -c 'imgmount d "$(GTA)/iso/GTA1.cue" -t iso' -c 'c:' -c 'gta.bat' -c 'exit'

# The game wants the CD's audio tracks (its radio stations), which the ISO, a copy of the data track, hasn't got,
# and it plays only with as many as the CD had: 10 (MusicBrainz, the European PC CD). A cue sheet with the ISO as
# track 1 and 10 silent tracks of the original lengths in ms (ffmpeg)
TRACKS = 139026 447026 583026 579026 453026 661026 193026 527026 63026 72026
$(GTA)/iso/GTA1.cue: $(GTA)/iso/GTA1.iso
	printf 'FILE "GTA1.iso" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n' > $@.tmp
	n=2; for ms in $(TRACKS); do f=$$(printf 'track%02d.flac' $$n); \
		ffmpeg -loglevel error -y -f lavfi -i anullsrc=r=44100:cl=stereo -t $$((ms / 1000)).$$(printf %03d $$((ms % 1000))) \
			-c:a flac "$(GTA)/iso/$$f" || exit 1; \
		printf 'FILE "%s" WAVE\n  TRACK %02d AUDIO\n    INDEX 01 00:00:00\n' $$f $$n >> $@.tmp; n=$$((n + 1)); done
	mv $@.tmp $@

.PHONY: dosbox gta side

side:
	node side.js $(if $(ZOOM),--zoom=$(ZOOM))
