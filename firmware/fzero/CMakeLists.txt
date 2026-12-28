cmake_minimum_required(VERSION 3.13)
# F-Zero on the clock's Pico 2 W (scope_fzero), and its processors alone, measured (fzero_measure): README.md. As ../kart, some of whose files it uses. Pico SDK from ../controller/env.sh
include(pico_sdk_import.cmake)
project(scope_fzero C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 11)
pico_sdk_init()
set(SNES ${CMAKE_CURRENT_LIST_DIR}/../common/snes)
set(TOOL ${CMAKE_CURRENT_LIST_DIR}/../../simulator/tools/f-zero)
set(KART ${CMAKE_CURRENT_LIST_DIR}/../kart/src)
set(HOST ${CMAKE_CURRENT_LIST_DIR}/build-host)
# The console for this game: its cartridge, the slow ROM, its often used instructions; SPC_DIRTY: for sound_snes.c
add_compile_definitions(CON_LOROM W65_FETCH=8 W65_HOT_H="${HOST}/fz65hot.h" SPC_HOT_H="${HOST}/fzspchot.h" SPC_DIRTY)
# The processors' often used instructions in the RAM, all of them once more in the flash
add_library(step OBJECT ${SNES}/w65.c ${SNES}/spc.c)
target_compile_definitions(step PRIVATE W65_STEP SPC_STEP)
target_compile_options(step PRIVATE -O2 -mcpu=cortex-m33 -mthumb)
set(CONSOLE src/rom.S ${SNES}/console.c ${SNES}/w65.c ${SNES}/spc.c $<TARGET_OBJECTS:step>)
set_source_files_properties(${SNES}/w65.c ${SNES}/spc.c PROPERTIES OBJECT_DEPENDS "${HOST}/fz65hot.h;${HOST}/fzspchot.h")
set_source_files_properties(src/rom.S src/tracks.S PROPERTIES COMPILE_OPTIONS "-I${HOST}" OBJECT_DEPENDS "${HOST}/tracks.bin;${HOST}/ipl.bin")
add_executable(fzero_measure ${KART}/measure.c ${CONSOLE})
target_include_directories(fzero_measure PRIVATE test ${SNES} ${SNES}/test)
target_compile_definitions(fzero_measure PRIVATE W65_HOT SPC_HOT kart_rom=fz_rom kart_ipl=fz_ipl PICO_BUILD USBD_PRODUCT="Arcade Scope F-Zero")
target_compile_options(fzero_measure PRIVATE -O2)
target_link_libraries(fzero_measure pico_stdlib)
target_link_options(fzero_measure PRIVATE -Wl,--print-memory-usage,--section-start=.fz_rom=0x10100000)
pico_enable_stdio_usb(fzero_measure 1)
pico_enable_stdio_uart(fzero_measure 0)
pico_add_extra_outputs(fzero_measure)

# The game: with its strokes (simulator/tools/f-zero) and the clock's own output, pad, settings (firmware/controller)
set(CLOCK ${CMAKE_CURRENT_LIST_DIR}/../controller/src)
set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../common)
set(DOOM ${CMAKE_CURRENT_LIST_DIR}/../doom/src)
set(CLOCKS ${CLOCK}/output/beam.c ${CLOCK}/output/stream.c ${CLOCK}/output/vfill.c ${CLOCK}/output/calib.c ${CLOCK}/output/spirals.c
    ${CLOCK}/system/settings.c ${CLOCK}/system/pad.c ${CLOCK}/sound/sid_bus.c)
add_executable(scope_fzero src/main.c src/scene.c ${KART}/picture.c ${COMMON}/boot/saves.c ${KART}/sound_snes.c ${SNES}/slink.c ${SNES}/schip.c src/tracks.S ${DOOM}/usbview.c
    ${CLOCKS} ${CONSOLE} ${TOOL}/fzlines.c ${TOOL}/fzmenus.c ${COMMON}/scope/dlist.c)
# The clock, its server and the boot loader know it by the target's name (../common/boot/programs.h), people by this
pico_set_program_description(scope_fzero "F-ZERO")
pico_generate_pio_header(scope_fzero ${CLOCK}/output/beam.pio)
pico_btstack_make_gatt_header(scope_fzero PRIVATE ${CLOCK}/system/clock_gatt.gatt)
target_include_directories(scope_fzero PRIVATE src test ${KART} ${CMAKE_CURRENT_BINARY_DIR} ${SNES} ${SNES}/test ${TOOL} ${DOOM} ${CLOCK}/output ${CLOCK}/system ${CLOCK}/sound ${COMMON}/scope ${COMMON}/boot)
target_compile_definitions(scope_fzero PRIVATE W65_HOT SPC_HOT STACK_KB=8 FZ_LINES=300 FZ_VERTS=1800 FZ_SHAPES=640 FZ_TEXT_LIST=picture_list
    PICO_USE_STACK_GUARDS=0 USBD_PRODUCT="Arcade Scope F-Zero" SCOPE_DL_MAX=1100 VIDEO_CHUNK=4 PIC_SHAPES=1 QSIZE=2048 SID_KICK SID_KICK_SOCKET CFG_TUD_CDC_TX_BUFSIZE=1024
    KART_SNES SID_BUS_SNES=true USBVIEW_SNES)
# The clock's hardware, as it is built: see ../controller/CMakeLists.txt
set(TUBE "DG7-74A" CACHE STRING "The tube: DG7-74A or DG7-32")
if(TUBE STREQUAL "DG7-74A")
    target_compile_definitions(scope_fzero PRIVATE SCOPE_TUBE_DG7_74A)
endif()
target_compile_options(scope_fzero PRIVATE -O2)
target_link_libraries(scope_fzero pico_stdlib pico_multicore hardware_pio hardware_dma hardware_flash hardware_spi hardware_pwm hardware_uart hardware_watchdog
    pico_cyw43_arch_none pico_btstack_ble pico_btstack_cyw43)
# The Wi-Fi firmware from its partition, shared with the clock (../boot)
pico_use_wifi_firmware_partition(scope_fzero NO_EMBEDDED_PT)
# The ROM and the courses always at the same place, so a changed program is flashed quickly
target_link_options(scope_fzero PRIVATE -Wl,--print-memory-usage,--section-start=.fz_rom=0x10100000,--section-start=.fz_tracks=0x10190000)
pico_enable_stdio_usb(scope_fzero 1)
pico_enable_stdio_uart(scope_fzero 0)
pico_add_extra_outputs(scope_fzero)
