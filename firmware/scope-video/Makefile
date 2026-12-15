# Scope video: a separate firmware for the controller that shows video from the Mac as filled rings.
#   make build        compile: build/scope_video.uf2 (Pico SDK from ../controller/env.sh)
#   make flash        compile and load (make flash in ../controller brings the clock back)
#   make ard          Das Erste live, on the scope and in a window on the Mac with sound
#   make zdf          ZDF live, the same
#   make play V=clip.mp4    a video on the scope only (anything ffmpeg reads, or a stream's URL);
#                     V=life: Conway's game of life, V=test: ffmpeg's test card,
#                     V=grid: a grid, to set --phase
#
# ARGS= adds options, to ard, zdf and play (all of them: tools/play.js):
#   make play V=clip.mp4 ARGS=--mac             on the Mac too, with sound
#   make play V=clip.mp4 ARGS="--mac --loop"    over and over
#   make ard ARGS=--wifi              over Wi-Fi instead of USB (with --lines too: ARGS="--wifi --lines")
#   make ard ARGS="--wifi --ip 192.168.178.140"      the Pico's address, if it isn't found
#   make ard ARGS=--lines             lines to and fro instead of rings: a square picture
#   make ard ARGS="--lines --wide"    the whole 16:9 picture
#   make play V=grid ARGS=--lines     a double image? left/right arrow keys until it's gone, then use
#   make ard ARGS="--lines --phase -3.0"             the value it printed (default -3.4, set on the scope)
#   make ard ARGS="--rings 192"       less flicker, less detail (default 256; 128: the least flicker)
#   make ard ARGS="--steps 256"       coarser steps along the rings, for a slow Z input (default 512)
#   make ard ARGS="--gamma 1.2"       dark greys brighter; 2.0: darker, more contrast (default 1.6)
#   make ard ARGS="--fps 25"          25 pictures a second (default 50)
#   make ard ARGS=--bw                black and white, no greys
#   make ard ARGS=--invert            dark and light swapped
#   make ard ARGS=--tube              the DG7-74A tube instead of a scope
#   make ard ARGS="--r 0.8"           a smaller picture (default 0.95, the tube 1.25)
#   make ard ARGS="--port /dev/cu.usbmodem312301"    the Pico's port, if the first one isn't it
#   make ard ARGS="--rings 192 --gamma 1.2"          several together
ENV = . ../controller/env.sh

build:
	$(ENV) && { [ -f build/build.ninja ] || cmake -B build; } && ninja -C build

flash: build
	$(ENV) && picotool load -x build/scope_video.uf2 -f

V ?= life
ARGS ?=
play:
	node tools/play.js $(V) $(ARGS)

ard zdf:
	node tools/play.js $@ --mac $(ARGS)

clean:
	rm -rf build

.PHONY: build flash play ard zdf clean
