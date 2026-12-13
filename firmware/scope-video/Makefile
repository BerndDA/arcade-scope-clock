# Scope video: a separate firmware for the controller that shows video from the Mac as filled rings.
#   make build        compile: build/scope_video.uf2 (Pico SDK from ../controller/env.sh)
#   make flash        compile and load (make flash in ../controller brings the clock back)
#   make play V=clip.mp4    play a video (anything ffmpeg reads; V=life: Conway's game of life,
#                     V=test: ffmpeg's test card); ARGS="--rings 160 --bw ..." see tools/play.js
ENV = . ../controller/env.sh

build:
	$(ENV) && { [ -f build/build.ninja ] || cmake -B build; } && ninja -C build

flash: build
	$(ENV) && picotool load -x build/scope_video.uf2 -f

V ?= life
ARGS ?=
play:
	node tools/play.js $(V) $(ARGS)

clean:
	rm -rf build

.PHONY: build flash play clean
