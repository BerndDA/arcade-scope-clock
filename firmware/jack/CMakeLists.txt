cmake_minimum_required(VERSION 3.13)
# Jack in the Dark on the clock's Pico 2 W, a firmware of its own (README.md). Pico SDK from ../controller/env.sh
include(pico_sdk_import.cmake)
project(scope_jack C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
pico_sdk_init()

# The engine's files without what we cut out of them, and its data: both by the Makefile, in build-host
set(HOST ${CMAKE_CURRENT_LIST_DIR}/build-host)
file(STRINGS engine.txt LINES REGEX "^[A-Za-z0-9]+[.]cpp")
foreach(l ${LINES})
    string(REGEX REPLACE "[ \t].*" "" n "${l}")
    list(APPEND ENGINE ${HOST}/engine/${n})
endforeach()

# The strokes (simulator/tools/jack), the clock's own output, pad, settings, SID bus (firmware/controller)
set(SIM ${CMAKE_CURRENT_LIST_DIR}/../../simulator/tools/jack)
set(DOOMSIM ${CMAKE_CURRENT_LIST_DIR}/../../simulator/tools/doom)
set(CLOCK ${CMAKE_CURRENT_LIST_DIR}/../controller/src)
set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../common)
set(DOOM ${CMAKE_CURRENT_LIST_DIR}/../doom/src)
file(GLOB LEAN CONFIGURE_DEPENDS engine/*.cpp)
list(APPEND LEAN ${CMAKE_CURRENT_LIST_DIR}/../wolfenstein/engine/adlib.cpp)      # the song's chip
set(STROKES ${SIM}/jackseen.cpp ${SIM}/jacklines.cpp ${SIM}/jackfly.cpp ${SIM}/jackdemo.cpp)
set(OURS src/main.c src/picture.c ${COMMON}/boot/saves.c ${LEAN} ${STROKES} ${DOOMSIM}/doomtext.c)
set(CLOCKS ${CLOCK}/output/beam.c ${CLOCK}/output/stream.c ${CLOCK}/output/vfill.c ${CLOCK}/output/calib.c ${CLOCK}/output/spirals.c
    ${CLOCK}/system/settings.c ${CLOCK}/system/pad.c ${CLOCK}/sound/sid_bus.c ${CLOCK}/sound/samples.c ${COMMON}/snes/sfile.c)
add_executable(scope_jack ${OURS} src/data.S ${DOOM}/usbview.c ${CLOCKS} ${ENGINE})
# The clock, its server and the boot loader know it by the target's name (../common/boot/programs.h), people by this
pico_set_program_description(scope_jack "JACK IN THE DARK")
pico_generate_pio_header(scope_jack ${CLOCK}/output/beam.pio)
pico_btstack_make_gatt_header(scope_jack PRIVATE ${CLOCK}/system/clock_gatt.gatt)
target_include_directories(scope_jack PRIVATE src engine ${CMAKE_CURRENT_BINARY_DIR} ${SIM} ${DOOMSIM} ${DOOM} ${CLOCK}/output ${CLOCK}/system ${CLOCK}/sound ${COMMON}/scope ${COMMON}/snes ${COMMON}/boot)
target_include_directories(scope_jack SYSTEM PRIVATE ${HOST}/engine ${SIM}/stub)
# No video, no picture on the pad: their buffers small
target_compile_definitions(scope_jack PRIVATE STACK_KB=16 PICO_USE_STACK_GUARDS=0 USBD_PRODUCT="Arcade Scope Jack" DOOMLINES_DIRECT
    SCOPE_DL_MAX=1100 VIDEO_CHUNK=4 PIC_SHAPES=1 QSIZE=512 CFG_TUD_CDC_TX_BUFSIZE=1024 SID_KICK SID_KICK_SOCKET SID_BUS_SNES=true
    JACK_LEAN JACK_FINE=1 JACK_RAM NDEBUG)
# The clock's hardware, as it is built: see ../controller/CMakeLists.txt
set(TUBE "DG7-74A" CACHE STRING "The tube: DG7-74A or DG7-32")
if(TUBE STREQUAL "DG7-74A")
    target_compile_definitions(scope_jack PRIVATE SCOPE_TUBE_DG7_74A)
endif()
# The engine for size, what draws and mixes for speed
set(LEAN_H "-include;${CMAKE_CURRENT_LIST_DIR}/engine/config.h;-std=gnu++20")
set_source_files_properties(${ENGINE} PROPERTIES COMPILE_OPTIONS "-Os;-w;${LEAN_H}")
set_source_files_properties(${HOST}/engine/renderer.cpp PROPERTIES COMPILE_OPTIONS "-O2;-w;${LEAN_H}")
set_source_files_properties(${LEAN} ${STROKES} PROPERTIES COMPILE_OPTIONS "-O2;-Wall;-Wextra;-Wno-unused-parameter;-Wno-missing-field-initializers;-Wdouble-promotion;${LEAN_H}")
set_source_files_properties(src/main.c src/picture.c ${DOOMSIM}/doomtext.c PROPERTIES COMPILE_OPTIONS "-O2;-Wall;-Wextra;-Wno-unused-parameter;-Wdouble-promotion")
set_source_files_properties(${CLOCKS} PROPERTIES COMPILE_OPTIONS "-O3")
set_source_files_properties(src/data.S PROPERTIES COMPILE_OPTIONS "-I${HOST}" OBJECT_DEPENDS ${HOST}/data.bin)
# The radio for the pad only: Bluetooth without Wi-Fi's network
target_link_libraries(scope_jack pico_stdlib pico_rand pico_multicore hardware_pio hardware_dma hardware_flash hardware_spi hardware_pwm hardware_uart hardware_watchdog
    pico_cyw43_arch_none pico_btstack_ble pico_btstack_cyw43)
# The Wi-Fi firmware from its partition, shared with the clock (../boot)
pico_use_wifi_firmware_partition(scope_jack NO_EMBEDDED_PT)
# The data always at the same place, so a changed program is flashed quickly
target_link_options(scope_jack PRIVATE -Wl,--print-memory-usage,--section-start=.jack_data=0x10100000)
pico_enable_stdio_usb(scope_jack 1)
pico_enable_stdio_uart(scope_jack 0)
pico_add_extra_outputs(scope_jack)
