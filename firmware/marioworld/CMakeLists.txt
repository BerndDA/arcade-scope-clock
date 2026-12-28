cmake_minimum_required(VERSION 3.13)
# Super Mario World on the clock's Pico 2 W: README.md. As ../fzero, with some of ../kart's files. Pico SDK from ../controller/env.sh
include(pico_sdk_import.cmake)
project(scope_mworld C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 11)
pico_sdk_init()
set(SNES ${CMAKE_CURRENT_LIST_DIR}/../common/snes)
set(TOOL ${CMAKE_CURRENT_LIST_DIR}/../../simulator/tools/mario-world)
set(KART ${CMAKE_CURRENT_LIST_DIR}/../kart/src)
set(HOST ${CMAKE_CURRENT_LIST_DIR}/build-host)
# The console for this game: its cartridge, the slow ROM, its often used instructions; SPC_DIRTY: for sound_snes.c
add_compile_definitions(CON_LOROM W65_FETCH=8 W65_HOT_H="${HOST}/smw65hot.h" SPC_HOT_H="${HOST}/smwspchot.h" SPC_DIRTY)
# The processors' often used instructions in the RAM, all of them once more in the flash
add_library(step OBJECT ${SNES}/w65.c ${SNES}/spc.c)
target_compile_definitions(step PRIVATE W65_STEP SPC_STEP)
target_compile_options(step PRIVATE -O2 -mcpu=cortex-m33 -mthumb)
set(CONSOLE src/rom.S ${SNES}/console.c ${SNES}/w65.c ${SNES}/spc.c $<TARGET_OBJECTS:step>)
set_source_files_properties(${SNES}/w65.c ${SNES}/spc.c PROPERTIES OBJECT_DEPENDS "${HOST}/smw65hot.h;${HOST}/smwspchot.h")
set_source_files_properties(src/rom.S src/far.S PROPERTIES COMPILE_OPTIONS "-I${HOST}" OBJECT_DEPENDS "${HOST}/far.bin;${HOST}/ipl.bin")
# The game: with its strokes (simulator/tools/mario-world) and the clock's own output, pad, settings (firmware/controller)
set(CLOCK ${CMAKE_CURRENT_LIST_DIR}/../controller/src)
set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../common)
set(DOOM ${CMAKE_CURRENT_LIST_DIR}/../doom/src)
set(CLOCKS ${CLOCK}/output/beam.c ${CLOCK}/output/stream.c ${CLOCK}/output/vfill.c ${CLOCK}/output/calib.c ${CLOCK}/output/spirals.c
    ${CLOCK}/system/settings.c ${CLOCK}/system/pad.c ${CLOCK}/sound/sid_bus.c)
add_executable(scope_mworld src/main.c src/scene.c ${KART}/picture.c ${COMMON}/boot/saves.c ${KART}/sound_snes.c ${SNES}/slink.c ${SNES}/schip.c src/far.S ${DOOM}/usbview.c
    ${CLOCKS} ${CONSOLE} ${TOOL}/smwlines.c ${TOOL}/smwdraw.c ${TOOL}/smwhero.c ${TOOL}/smwmenus.c ${COMMON}/scope/dlist.c)
# The clock, its server and the boot loader know it by the target's name (../common/boot/programs.h), people by this
pico_set_program_description(scope_mworld "MARIO WORLD")
pico_generate_pio_header(scope_mworld ${CLOCK}/output/beam.pio)
pico_btstack_make_gatt_header(scope_mworld PRIVATE ${CLOCK}/system/clock_gatt.gatt)
target_include_directories(scope_mworld PRIVATE src test ${KART} ${CMAKE_CURRENT_BINARY_DIR} ${SNES} ${SNES}/test ${TOOL} ${DOOM} ${CLOCK}/output ${CLOCK}/system ${CLOCK}/sound ${COMMON}/scope ${COMMON}/boot)
target_compile_definitions(scope_mworld PRIVATE W65_HOT SPC_HOT STACK_KB=8 PIECES=6 SMW_SHAPES=600 SMW_FAR_FILE_ONLY SMW_LATER=later SMW_ROWS=72 SMW_TEXT_LIST=picture_list PIC_DIM_SHORT PIC_ORBITS=590 "SMW_HOT=__attribute__((section(\".time_critical.smw\")))"
    PICO_USE_STACK_GUARDS=0 USBD_PRODUCT="Arcade Scope MWorld" SCOPE_DL_MAX=800 VIDEO_CHUNK=4 PIC_SHAPES=1 QSIZE=2048 SID_KICK SID_KICK_SOCKET CFG_TUD_CDC_TX_BUFSIZE=1024
    KART_SNES SID_BUS_SNES=true USBVIEW_SNES)
# The clock's hardware, as it is built: see ../controller/CMakeLists.txt
set(TUBE "DG7-74A" CACHE STRING "The tube: DG7-74A or DG7-32")
if(TUBE STREQUAL "DG7-74A")
    target_compile_definitions(scope_mworld PRIVATE SCOPE_TUBE_DG7_74A)
endif()
target_compile_options(scope_mworld PRIVATE -O2)
target_link_libraries(scope_mworld pico_stdlib pico_multicore hardware_pio hardware_dma hardware_flash hardware_spi hardware_pwm hardware_uart hardware_watchdog
    pico_cyw43_arch_none pico_btstack_ble pico_btstack_cyw43)
# The Wi-Fi firmware from its partition, shared with the clock (../boot)
pico_use_wifi_firmware_partition(scope_mworld NO_EMBEDDED_PT)
# The ROM and the backgrounds always at the same place, so a changed program is flashed quickly
target_link_options(scope_mworld PRIVATE -Wl,--print-memory-usage,--section-start=.smw_rom=0x10100000,--section-start=.smw_far=0x10190000)
pico_enable_stdio_usb(scope_mworld 1)
pico_enable_stdio_uart(scope_mworld 0)
pico_add_extra_outputs(scope_mworld)
