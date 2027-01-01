cmake_minimum_required(VERSION 3.13)

# Pico SDK from env.sh (PICO_SDK_PATH, PICO_BOARD=pico2_w)
include(pico_sdk_import.cmake)
project(scope_clock C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

# The Wi-Fi driver without management frame protection
include(../common/cyw43/no_mfp.cmake)

set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../common)
file(GLOB SCOPE_SRC CONFIGURE_DEPENDS ${COMMON}/scope/*.c)   # a new file there joins at the next build
# The C64 emulator: c64.c (it includes cpu6502.c), and THRUST's picture of its screen, always -O2: the hot path
set_source_files_properties(${COMMON}/c64/c64.c ${COMMON}/c64/c64pic.c PROPERTIES COMPILE_OPTIONS "-O2")
# (the picture from RAM: the two would push each other out of the flash's cache)
set_property(SOURCE ${COMMON}/c64/c64pic.c PROPERTY COMPILE_DEFINITIONS "C64PIC_RAM=__attribute__((section(\".time_critical.c64pic\")))")
# The Vectrex (VECTREX): its VIA, sound chip and analog side at -O2 and from RAM (VX_RAM), the 6809 at -O2 from the
# flash (20 KB: in RAM it was no faster), its small helpers in RAM (VX_RAM_SMALL). Section anchors: one base address
# for all of a file's state. VX_TICKS_ADDR: the M33's cycle counter, for the statistics; VX_WAKE_SEV: core 1's wake-up
set_source_files_properties(${COMMON}/vectrex/vectrex.c PROPERTIES COMPILE_OPTIONS "-O2;-fno-data-sections;-fsection-anchors"
    COMPILE_DEFINITIONS "VX_RAM=__attribute__((section(\".time_critical.vectrex\")));VX_TICKS_ADDR=0xE0001004u;VX_WAKE_SEV=1")
set_source_files_properties(${COMMON}/vectrex/e6809.c PROPERTIES COMPILE_OPTIONS "-O2;-fno-data-sections;-fsection-anchors"
    COMPILE_DEFINITIONS "VX_RAM_SMALL=__attribute__((section(\".time_critical.vectrex\")))")

# GAME BOY: Peanut-GB and the picture's lines at -O2
set_source_files_properties(${COMMON}/gameboy/gameboy.c ${COMMON}/gameboy/gbraster.c PROPERTIES COMPILE_OPTIONS "-O2")

# SNES TUNES: the sound processor and what is around it, the first two from the modes' shared RAM (link/modes.incl)
set_source_files_properties(${COMMON}/snes/spc.c ${COMMON}/snes/stune.c ${COMMON}/snes/sdsp.c ${COMMON}/snes/slink.c ${COMMON}/snes/svoices.c PROPERTIES COMPILE_OPTIONS "-O2"
    COMPILE_DEFINITIONS "SPC_DIRTY")

# MOD TUNES: the player
set_source_files_properties(${COMMON}/mod/mod.c ${COMMON}/mod/xmc.c PROPERTIES COMPILE_OPTIONS "-O2")
set_property(SOURCE ${COMMON}/mod/xmc.c PROPERTY COMPILE_DEFINITIONS "XMC_RAM=__attribute__((section(\".time_critical.xmc\")))")

# GIANA SISTERS' picture: VICE's own file, from the submodule
set(VICE_SRC ${CMAKE_CURRENT_LIST_DIR}/../../vice/vice/src)
if(NOT EXISTS ${VICE_SRC}/video/scopegame.c)
    message(FATAL_ERROR "vice/ is empty: git submodule update --init vice")
endif()
set_source_files_properties(${VICE_SRC}/video/scopegame.c PROPERTIES COMPILE_OPTIONS "-O2")
set_source_files_properties(${COMMON}/giana/giana_game.c ${VICE_SRC}/video/scopegame.c PROPERTIES INCLUDE_DIRECTORIES ${VICE_SRC})

# CRAZY CLOCK's acts: Lua, somebody else's code, and what calls it, at -O2
file(GLOB LUA_SRC ${COMMON}/lua/*.c)
set_source_files_properties(${LUA_SRC} PROPERTIES COMPILE_OPTIONS "-O2;-Wno-double-promotion;-Wno-unused-parameter")
set_source_files_properties(${COMMON}/crazy/script.c PROPERTIES COMPILE_OPTIONS "-O2")

add_executable(scope_clock
    src/system/main.c src/system/mode.c src/system/cards.c src/system/console.c src/system/settings.c src/system/timesync.c src/system/pad.c src/system/encoder.c src/system/led.c src/system/viewer.c
    src/output/beam.c src/output/lines.c src/output/stream.c src/output/vfill.c src/output/selfcheck.c src/output/calib.c src/output/brightness.c src/output/letters.c src/output/strokes.c src/output/tilted.c src/output/spirals.c
    src/sound/sound.c src/sound/sid_bus.c src/sound/sidtest.c src/sound/sidkick.c src/sound/stick.c ${COMMON}/snes/sfile.c src/sound/digi_play.c src/sound/tunes.c src/sound/radio.c src/sound/stations.c src/sound/vice.c ${COMMON}/vice/vice_link.c
    src/scenes/menu.c src/scenes/volume.c src/scenes/help.c src/scenes/clock_menu.c src/scenes/dac_menu.c src/scenes/loading.c src/scenes/sidkick_card.c src/scenes/fill_card.c src/system/fill.c src/scenes/games.c src/scenes/comics.c src/scenes/weather_scene.c src/scenes/video.c
    src/scenes/giana.c ${COMMON}/giana/giana_game.c ${VICE_SRC}/video/scopegame.c
    src/scenes/bubble.c ${COMMON}/bubble/bubble_game.c ${COMMON}/bubble/ember.c
    src/scenes/frogger.c ${COMMON}/frogger/frogger_game.c
    src/scenes/boulder.c ${COMMON}/boulder/boulder_game.c
    src/scenes/thrust.c ${COMMON}/thrust/thrust_game.c ${COMMON}/c64/c64pic.c
    src/scenes/vectrex_scene.c ${COMMON}/vectrex/vectrex.c ${COMMON}/vectrex/e6809.c ${COMMON}/vectrex/ay2sid.c
    src/scenes/snes_tunes.c ${COMMON}/snes/stune.c ${COMMON}/snes/spc.c ${COMMON}/snes/sdsp.c ${COMMON}/snes/slink.c ${COMMON}/snes/svoices.c
    src/scenes/mod_tunes.c ${COMMON}/mod/mod.c ${COMMON}/mod/xmc.c ${COMMON}/mod/song.c ${COMMON}/mod/told.c
    src/system/crc32.c src/system/fetch.c src/system/files.c ${COMMON}/pad/padlink.c src/system/remote.c src/system/roms.c src/system/shelf.c src/scenes/c64load.c src/system/keep.c src/system/notes.c src/system/times.c src/system/install.c
    src/scenes/gameboy_scene.c ${COMMON}/gameboy/gameboy.c ${COMMON}/gameboy/gb2sid.c ${COMMON}/gameboy/gbraster.c ${COMMON}/marioland/marioland.c
    ${COMMON}/c64/c64.c ${COMMON}/sound/sid_env.c ${COMMON}/sound/sid_driver.c ${COMMON}/sound/digi.c ${COMMON}/sound/digi_levels.c
    src/scenes/crazy_scene.c ${COMMON}/crazy/crazy.c ${COMMON}/crazy/sounds.c ${COMMON}/crazy/script.c ${COMMON}/crazy/acts.c ${LUA_SRC} ${COMMON}/crazy/figures.c ${COMMON}/../../simulator/tools/mario-kart/smkdrivers.c ${COMMON}/../../simulator/tools/mario-world/smwhero.c   # the crazy clock and its visitors
    ${SCOPE_SRC})
# The gamepad's files (src/system/files.c): the key the two share, made at the first build
execute_process(COMMAND python3 ${COMMON}/pad/key.py COMMAND_ERROR_IS_FATAL ANY)
target_compile_definitions(scope_clock PRIVATE PAD_FILES)
# @digi's test clip, in the flash as it is (tools/make_clip.py makes it): 474 KB, so only with
# make build CLIP=1 (kept in the build folder; CLIP=0 goes back)
option(CLIP "@digi's test clip in the firmware" OFF)
if(CLIP)
    set(DIGI_CLIP ${CMAKE_CURRENT_LIST_DIR}/digi/clip.raw)
    target_sources(scope_clock PRIVATE src/sound/digi_clip.S)
    set_source_files_properties(src/sound/digi_clip.S PROPERTIES COMPILE_DEFINITIONS "DIGI_CLIP=\"${DIGI_CLIP}\"" OBJECT_DEPENDS ${DIGI_CLIP})
    target_compile_definitions(scope_clock PRIVATE WITH_CLIP)
endif()
message(STATUS "@digi's clip: ${CLIP}")
pico_generate_pio_header(scope_clock ${CMAKE_CURRENT_LIST_DIR}/src/output/beam.pio)
# src/: the output to the circle generator, the sound, the scenes, the system (main loop, settings,
# Wi-Fi, the pad); each folder searched for headers, so an #include needs no folder
target_include_directories(scope_clock PRIVATE src/output src/sound src/scenes src/system ${COMMON}/scope ${COMMON}/c64 ${COMMON}/giana ${COMMON}/bubble ${COMMON}/crazy ${COMMON}/../../simulator/tools/mario-kart ${COMMON}/../../simulator/tools/mario-world ${COMMON}/frogger ${COMMON}/boulder ${COMMON}/thrust ${COMMON}/vectrex ${COMMON}/gameboy ${COMMON}/marioland ${COMMON}/snes ${COMMON}/mod ${COMMON}/sound ${COMMON}/vice ${COMMON}/boot ${COMMON}/pad ${CMAKE_CURRENT_LIST_DIR}/../../build/pad third_party/minimp3)
# minimp3 is compiled inside radio.c; its own code isn't written for -Wextra
set_source_files_properties(src/sound/radio.c PROPERTIES COMPILE_OPTIONS "-O2")
# The shared picture code is float only (the RP2350's FPU has no double)
target_compile_options(scope_clock PRIVATE -Wall -Wextra -Wdouble-promotion)
target_link_libraries(scope_clock pico_stdlib pico_rand pico_multicore hardware_pio hardware_dma hardware_flash
    hardware_i2c hardware_spi hardware_pwm hardware_uart hardware_watchdog
    pico_cyw43_arch_lwip_threadsafe_background pico_lwip_sntp
    pico_btstack_ble pico_btstack_cyw43)
# The clock's GATT database (clock_gatt.h) for BTstack's ATT server
pico_btstack_make_gatt_header(scope_clock PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src/system/clock_gatt.gatt)
# The modes' shared RAM (src/system/mode.h): link/modes.incl puts their variables at the same addresses
pico_add_linker_script_override_path(scope_clock ${CMAKE_CURRENT_LIST_DIR}/link GLOB_FILES)
# Flash and RAM in use, printed at every link
target_link_options(scope_clock PRIVATE -Wl,--print-memory-usage)
pico_enable_stdio_usb(scope_clock 1)
# The Mac viewer (src/system/viewer.c) sends a frame of several KB: room for it in the USB transmit buffer,
# and transfers of up to 4 KB at a time (the SDK's 64 bytes, one per millisecond, make only 64 KB/s)
target_compile_definitions(scope_clock PRIVATE CFG_TUD_CDC_TX_BUFSIZE=16384 CFG_TUD_CDC_EP_BUFSIZE=4096
    USBD_PRODUCT="Arcade Scope Clock"   # VICE finds the port by this name
    CFG_TUD_CDC_RX_BUFSIZE=4096)   # the receive side arms a transfer only with room for a whole one
# GIANA SISTERS, BUBBLE BOBBLE, FROGGER, BOULDER DASH, THRUST: the C64 emulator with the VIC-II's part of a game
target_compile_definitions(scope_clock PRIVATE C64_GAME)
# The tube (DG7-74A, option C, unless make build TUBE=DG7-32; kept in the build folder until changed): its screen's edge and gain
set(TUBE "DG7-74A" CACHE STRING "The tube: DG7-74A or DG7-32")
set_property(CACHE TUBE PROPERTY STRINGS DG7-32 DG7-74A)
if(TUBE STREQUAL "DG7-74A")
    target_compile_definitions(scope_clock PRIVATE SCOPE_TUBE_DG7_74A)
elseif(NOT TUBE STREQUAL "DG7-32")
    message(FATAL_ERROR "TUBE must be DG7-32 or DG7-74A, not ${TUBE}")
endif()
message(STATUS "Tube: ${TUBE}")
# The SID's bus (kept in the build folder): BOARD, the SID board's 595s on J4; SIDKICK, the same
# with a SIDKick pico in the board's socket; PARALLEL (make sidkick), a SIDKick pico wired straight
# to a bare Pico 2 W (src/sound/sid_bus.c). SID_KICK: the SIDKick's own features
set(SID_BUS "BOARD" CACHE STRING "The SID's bus: BOARD, SIDKICK or PARALLEL")
set_property(CACHE SID_BUS PROPERTY STRINGS BOARD SIDKICK PARALLEL)
if(SID_BUS STREQUAL "PARALLEL")
    target_compile_definitions(scope_clock PRIVATE SID_BUS_PARALLEL SID_KICK C64_OUT_CLOCK_HZ=986842u)
elseif(SID_BUS STREQUAL "SIDKICK")
    target_compile_definitions(scope_clock PRIVATE SID_KICK SID_KICK_SOCKET C64_OUT_CLOCK_HZ=986842u)
elseif(NOT SID_BUS STREQUAL "BOARD")
    message(FATAL_ERROR "SID_BUS must be BOARD, SIDKICK or PARALLEL, not ${SID_BUS}")
endif()
message(STATUS "SID bus: ${SID_BUS}")
# The Wi-Fi firmware from its partition, shared with Kart (../boot); a bare Pico (PARALLEL) has it in the program
if(NOT SID_BUS STREQUAL "PARALLEL")
    pico_use_wifi_firmware_partition(scope_clock NO_EMBEDDED_PT)
endif()
# Lines lit only near their middle, where the beam is fastest (scope_dl_window, @strokes): make build
# WINDOW=5 (the window's steps each side, 1 to 16; kept in the build folder), WINDOW=0 (the default) off
set(WINDOW "0" CACHE STRING "Lines lit only near their middle: the window's steps, 0 off")
if(NOT WINDOW MATCHES "^([0-9]|1[0-6])$")
    message(FATAL_ERROR "WINDOW must be 0 to 16, not ${WINDOW}")
endif()
target_compile_definitions(scope_clock PRIVATE SCOPE_WINDOW=${WINDOW})
# The windowed text's brightness (text_bright): make build WINDOW_BRIGHT=1.5 (kept), 1 the default
set(WINDOW_BRIGHT "1" CACHE STRING "The windowed text's brightness, times")
if(NOT WINDOW_BRIGHT MATCHES "^[0-9]+(\\.[0-9]+)?$")
    message(FATAL_ERROR "WINDOW_BRIGHT must be a number like 1.5, not ${WINDOW_BRIGHT}")
endif()
target_compile_definitions(scope_clock PRIVATE "SCOPE_WINDOW_BRIGHT=((float)(${WINDOW_BRIGHT}))")
message(STATUS "Window: ${WINDOW}, brightness x${WINDOW_BRIGHT}")
pico_enable_stdio_uart(scope_clock 0)
pico_add_extra_outputs(scope_clock)
