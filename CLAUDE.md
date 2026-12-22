# Arcade Scope Clock: notes for Claude

A clock drawn on an oscilloscope (XY mode) or a DG7-32 CRT by an analog circle generator, with vector arcade games played on a Bluetooth gamepad. The owner decides and builds the hardware; Claude does most of the design, scripts, firmware and docs. Start with [README.md](README.md) and [scope-clock-design.md](scope-clock-design.md); each folder has its own README with the exact commands. Don't duplicate those here: keep them up to date instead.

## Where things are

| Path | What | Details |
| --- | --- | --- |
| `hardware/<board>/` | KiCad 10 boards, generated from `tools/design.py` (circuit) and `tools/placement.py` | [hardware/README.md](hardware/README.md): pipeline, board options |
| `hardware/tools/` | shared generators (schematic, PCB, routing, fab, renders, system GLB) | run from the repo root; `pcbnew` needs KiCad's Python (`KPY`) |
| `case/` | OpenSCAD case (`arcade_scope_clock_case.scad`), Blender renders, laser exports | [case/README.md](case/README.md), [case/ORDERING.md](case/ORDERING.md) |
| `firmware/controller/` | Pico 2 W clock firmware (plain Pico SDK, C): output to the circle generator, NTP time, the gamepad over BLE, the games, GIANA SISTERS (the C64 game on our emulator; `make giana` loads it from the owner's disk image, game data never in the repo), VECTREX (`make vectrex` loads the owner's ROMs), GAME BOY (`make gameboy`, the same), SID TUNES, VIDEO (TV from the Mac over Wi-Fi, sent by `tools/play.js`; `simulator/video.html` shows it on the Mac), VICE's SID over USB, the menu, status LED | `make build`, `make flash` (they source `env.sh`), `make tunes`, `make ard`; `make check` (host test); [README](firmware/controller/README.md) |
| `firmware/vice/` | builds and starts our VICE (submodule `vice/`) with the clock: its sound on the SID board, its picture or a game's shapes in VIDEO; disk images in `d64/` (not in git) | `make vice`, `make vice-run`, `make vice-scope`, `make vice-game`; [README](firmware/vice/README.md) |
| `firmware/dosbox/` | builds our DOSBox (submodule `dosbox/`) with Homebrew's libraries and starts GTA 1 in it, its city on the clock while you play and its menus as a picture (the camera from the game's memory, gtacity.c's copy in the fork); the game in `build/gta` (not in git) | `make dosbox`, `make gta`; [README](firmware/dosbox/README.md) |
| `firmware/common/c64/` | C64 emulator (6502, PSID/RSID), shared by the controller and the simulator's WASM | `make test` there |
| `firmware/common/sound/` | The clock's sound driver (effects, chimes, BEAM RUNNER's theme as SID writes) and an envelope model for the Sound scene, shared by the simulator's WASM and the controller | `make check` there |
| `firmware/common/giana/` | GIANA SISTERS: from a D64 to its title on our C64 emulator (no VICE), a frame of the game, its demo player and picture; shared by the controller and the simulator's WASM (`js/giana-wasm.js`). Game data never in the repo | `make check D64=...` there |
| `firmware/common/bubble/` | BUBBLE BOBBLE, level 1: from a D64 to the level on our C64 emulator; Ember is the hand-drawn player (`ember.c`), monsters and fruit are traced at runtime (`scope/sprite.c`); shared by the controller (`make bubble`) and the simulator's WASM (`js/bubble-wasm.js`). Game data never in the repo | `make check D64=...` there |
| `firmware/common/vectrex/` | The Vectrex (6809, VIA, analog side, AY), ported from Vectrex_EMU: **GPL-3.0**, unlike the rest; the controller's VECTREX scene runs it, its analog side on core 1. Its speed-ups must keep the sound and PC exact (`LREF`). ROMs never in the repo (`build/vectrex/`, `make vectrex` in the controller) | `make check`, `make bench` there; [README](firmware/common/vectrex/README.md) |
| `firmware/common/gameboy/` | A Game Boy without sound (Peanut-GB, MIT, our changes marked `scope-clock:`) and its screen as lines for `vfill.c`; the controller's GAME BOY scene runs it. Not in the simulator. ROMs never in the repo (`build/gameboy/`, `make gameboy` in the controller) | `make check`, `make still ROM=...` there; [README](firmware/common/gameboy/README.md) |
| `firmware/common/store/` | The clock's files in the flash (tunes, ROMs, games, comics), each in one piece, read in place; the upload's protocol. The controller's `src/system/files.c` and `tools/store.py` use it (`make ls`, `make put FILE=...`, `make rm NAME=...`) | `make check` there (power cuts at random, and store.py against it); [README](firmware/common/store/README.md) |
| `firmware/common/vice/` | VICE's SID writes over USB, played at their time; used by the controller (`src/sound/vice.c`) | `make check` there |
| `firmware/common/scope/` | Picture code (display list, font, clock faces, Sound scene, the games), shared by the controller and the simulator's WASM | `make check` there |
| `firmware/sidkick-pico/` | submodule: the SIDKick pico's source (frntc/SIDKick-pico, tag `SKpico_v0.31b`), for reference only: its bus commands are in `Source/SKpico.c` | not built, not changed |
| `firmware/odroid-go-gamepad/` | the gamepad: ESP32, PlatformIO + Arduino | [README](firmware/odroid-go-gamepad/README.md) |
| `simulator/` | browser display simulator, games, SID player (WASM); `pico.html`: the controller's picture and sound over USB | plain scripts in `js/`, no build step; `node simulator/tools/sid-check.js`; `make viewer` in the controller |
| `simulator/tools/orbit-game/` | an original C64 game (Giana Sisters) played in VICE, drawn as lines and circles on the clock (`make vice-game` in `firmware/vice`); here its shapes offline: stills, film. The rules are in VICE's `src/video/scopegame.c` | [README](simulator/tools/orbit-game/README.md); game data and pictures stay in `build/orbit-game` |
| `simulator/tools/gta-city/` | GTA 1's city as lines: stills from the game's own map file (`.CMP`); the rules in `gtacity.c`, plain C for a patched DOSBox later; `flyover.js`: a flight over the city, on the clock or as a film. The game (DOS version) is the owner's, in `build/gta/cd`, never in the repo | [README](simulator/tools/gta-city/README.md); `node still.js`, `node flyover.js play` |
| `vice/` | submodule: our fork of the C64 emulator VICE, branch `sid-bridge` (its SID engine "SID bridge" for the clock's SID board, and its picture or a game's shapes to the clock's VIDEO scene) | built by `make vice` in `firmware/vice` from a copy; don't run its autogen/configure in the submodule |
| `dosbox/` | submodule: our fork of DOSBox Staging (BerndDA/dosbox-staging), branch `scope-clock` from its release v0.83.1: to run GTA 1 and send its city as shapes to the clock's VIDEO scene, with the rules of `simulator/tools/gta-city/gtacity.c` ([#13](https://github.com/BerndDA/arcade-scope-clock/issues/13)) | built and started by `make dosbox`, `make gta` in `firmware/dosbox`; [README](firmware/dosbox/README.md) |
| `docs/hm412/` | Hameg HM 412 front panel and setup pictures | [docs/hm412/README.md](docs/hm412/README.md) |

## Rules

- **To-dos go in GitHub issues, not in READMEs.** Open work lives in the repo's issues (`gh issue create -R BerndDA/arcade-scope-clock`), each added to the project "Arcade Scope Clock" (`gh project item-add 1 --owner BerndDA --url <issue>`) with its Board, Area and, for next-version hardware, Version set. READMEs keep the design and the reasons, and link to the issue where something is open. Close an issue with `Fixes #n` in the commit that finishes it.
- **Edit the source, not the output.** Schematics come from `design.py`, the case and laser files from the `.scad`, the GLBs and PNGs from the render scripts. After a change, regenerate what depends on it (fab files, exports, renders, the system model) and update the README that describes it.
- **The controller board is built.** Don't propose changes to it. Its J4 GPIOs GP20-22 and GP26-28 belong to the SID board.
- **The tube board may get wider** if HV clearance or routing needs it. Then update its stand-in in the case.
- **Scope settings as a picture.** When the owner has to set up the oscilloscope (a Hameg HM 412), add a setup in `docs/hm412/setups/`, render it with `node hm412.js` and show the picture, not only text.
- **C64 emulator** (`firmware/common/c64/`): one copy for the controller and the simulator. Keep it free of platform code. After a change, run its `make test` and rebuild `simulator/js/c64-wasm.js`, `giana-wasm.js` and `bubble-wasm.js` (`make` in `simulator/wasm`).
- **Sound driver** (`firmware/common/sound/`): the clock's own sounds in C; the simulator runs it from `simulator/js/c64-wasm.js`. Float only. After a change, rebuild the WASM and run `make check` there (compares with the former JS driver from git).
- **Picture code** (`firmware/common/scope/`): the clock's scenes are written in C there, not in the simulator's JS; the simulator runs them as WASM (`make` in `simulator/wasm`, files checked in). Float only, no double (`make check` enforces it). `simulator/tools/port-check.js` (run by `make check`) compares it with the former JS from git; for a deliberate change in behaviour the comparison will report it, say so in the README there.
- **Gamepad (ODROID-GO):** the display shows only the cards the clock sends at a scene change, drawn by their own low-priority task. No live picture, and no drawing from the Arduino loop: that made the BLE link sluggish and drop (the old button test is in the git stash). Keep the +9 dBm TX power.

## Tools on this Mac

KiCad 10, OpenSCAD, Blender, Java (Freerouting), `rsvg-convert`, `pdftoppm` and Node are installed. The Pico SDK lives on the external drive `/Volumes/mac-mini-external` (`firmware/controller/env.sh` fails with a message when it isn't mounted). PlatformIO isn't installed system-wide: use a venv (`python3 -m venv <dir> && <dir>/bin/pip install platformio`). The ODROID-GO shows up as `/dev/cu.usbserial-*`.

## Git

- Commit and push only when asked. Push to `main`, unless the owner says otherwise.
- Commit messages: `Area: what changed`, for example `Case: rubber bumper feet through the floor` or `ODROID-GO gamepad: max TX power, ask once for latency 0`. Body only when the reason isn't obvious.
- Several Claude sessions may work in this checkout. Check the current branch and `git status` before committing, and commit only your own files.
- `.pio/`, `build*/` and similar build folders stay out of the repo.
- **Commit times are always 00:00** of the day (author and committer): the owner doesn't want the history to show at what time work was done. A local `post-commit` hook (`.git/hooks/post-commit`, not in the repo) amends every new commit to 00:00. Without the hook (another clone), commit with `GIT_AUTHOR_DATE` and `GIT_COMMITTER_DATE` set to `<today>T00:00:00`. A rebase keeps the hook out of the way: afterwards check `git log --format='%ai %ci'` and fix any time that isn't 00:00.
