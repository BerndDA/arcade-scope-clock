cmake_minimum_required(VERSION 3.13)
# Doom on the clock's Pico 2 W, a firmware of its own (README.md). Pico SDK from ../controller/env.sh
include(pico_sdk_import.cmake)
project(scope_doom C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

# Doom's source, unchanged, from make get in simulator/tools/doom; engine.txt: the files we take, engine/ has the rest
set(DOOM ${CMAKE_CURRENT_LIST_DIR}/../../build/doom/doomgeneric/doomgeneric)
if(NOT EXISTS ${DOOM}/d_main.c)
    message(FATAL_ERROR "Doom's source is missing: make get in simulator/tools/doom")
endif()
file(STRINGS engine.txt NAMES)
string(REGEX REPLACE "[ ;]+" ";" NAMES "${NAMES}")
list(TRANSFORM NAMES PREPEND ${DOOM}/)
list(TRANSFORM NAMES APPEND .c)
file(GLOB LITE CONFIGURE_DEPENDS engine/*.c)
set_source_files_properties(${NAMES} PROPERTIES COMPILE_OPTIONS "-O2;-w;-std=gnu99")
# r_main.c without its tables: engine/lite_render.c
set(DROP R_DrawMasked=R_DrawNothing)
foreach(n R_Init R_ExecuteSetViewSize viewangletox xtoviewangle scalelight zlight)
    list(APPEND DROP ${n}=dropped_${n})
endforeach()
set_property(SOURCE ${DOOM}/r_main.c APPEND PROPERTY COMPILE_DEFINITIONS ${DROP})
set_property(SOURCE ${DOOM}/d_iwad.c APPEND PROPERTY COMPILE_DEFINITIONS M_FileExists=lite_file_exists)
set_property(SOURCE ${DOOM}/f_finale.c APPEND PROPERTY COMPILE_DEFINITIONS F_Drawer=dropped_F_Drawer)
set_property(SOURCE ${DOOM}/st_stuff.c APPEND PROPERTY COMPILE_DEFINITIONS Z_Malloc=lite_no_malloc)
set_property(SOURCE ${DOOM}/p_setup.c APPEND PROPERTY COMPILE_DEFINITIONS "Z_Malloc=lite_level_malloc;P_SetupLevel=dropped_P_SetupLevel")
set_property(SOURCE ${DOOM}/info.c APPEND PROPERTY COMPILE_OPTIONS -include ${CMAKE_CURRENT_LIST_DIR}/engine/flash_tables.h)
set(ANGLES ${CMAKE_CURRENT_BINARY_DIR}/angles.h)
add_custom_command(OUTPUT ${ANGLES} COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/tools/angles.py ${DOOM}/tables.c ${ANGLES} DEPENDS tools/angles.py)

# The strokes (simulator/tools/doom), the clock's own output, pad, settings, SID bus (firmware/controller)
set(SIM ${CMAKE_CURRENT_LIST_DIR}/../../simulator/tools/doom)
set(CLOCK ${CMAKE_CURRENT_LIST_DIR}/../controller/src)
set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../common)
set(OURS src/main.c src/measure.c src/picture.c src/keys.c src/usbview.c ${LITE} ${SIM}/doomlines.c ${SIM}/doomscreen.c ${SIM}/doomtext.c)
set(CLOCKS ${CLOCK}/output/beam.c ${CLOCK}/output/stream.c ${CLOCK}/output/vfill.c ${CLOCK}/output/calib.c ${CLOCK}/output/spirals.c
    ${CLOCK}/system/settings.c ${CLOCK}/system/pad.c ${COMMON}/pad/padlink.c ${CLOCK}/sound/sid_bus.c)
list(REMOVE_ITEM NAMES ${DOOM}/am_map.c)     # doommap.c includes it
add_executable(scope_doom ${OURS} ${CLOCKS} ${SIM}/doommap.c ${NAMES} ${ANGLES})
# The clock, its server and the boot loader know it by the target's name (../common/boot/programs.h), people by this
pico_set_program_description(scope_doom "DOOM")
pico_generate_pio_header(scope_doom ${CLOCK}/output/beam.pio)
pico_btstack_make_gatt_header(scope_doom PRIVATE ${CLOCK}/system/clock_gatt.gatt)
target_include_directories(scope_doom PRIVATE engine src ${CMAKE_CURRENT_BINARY_DIR} ${SIM} ${CLOCK}/output ${CLOCK}/system ${CLOCK}/sound ${COMMON}/scope ${COMMON}/snes ${COMMON}/boot ${COMMON}/pad ${CMAKE_CURRENT_LIST_DIR}/../../build/pad)
target_include_directories(scope_doom SYSTEM PRIVATE ${DOOM})
# WAD_OFFSET: where the WAD lies in the flash, below the clock's settings, which stay. The lists: a frame has at most
# about 900 orbits. No video, no picture on the pad: their buffers small
target_compile_definitions(scope_doom PRIVATE NORMALUNIX _DEFAULT_SOURCE WAD_OFFSET=${WAD_OFFSET} ZONE_KB=${ZONE_KB} STACK_KB=6 LITE_POOL=146048
    PICO_USE_STACK_GUARDS=0 USBD_PRODUCT="Arcade Scope Doom" DOOMLINES_DIRECT
    SCOPE_DL_MAX=1100 VIDEO_CHUNK=4 PIC_SHAPES=1 QSIZE=512 CFG_TUD_CDC_TX_BUFSIZE=1024)
# The clock's hardware, as it is built: see ../controller/CMakeLists.txt
set(TUBE "DG7-74A" CACHE STRING "The tube: DG7-74A or DG7-32")
if(TUBE STREQUAL "DG7-74A")
    target_compile_definitions(scope_doom PRIVATE SCOPE_TUBE_DG7_74A)
endif()
target_compile_definitions(scope_doom PRIVATE SID_KICK SID_KICK_SOCKET)
# The way back's files from the gamepad: the key it shares with the clock, made at the first build
execute_process(COMMAND python3 ${COMMON}/pad/key.py COMMAND_ERROR_IS_FATAL ANY)
target_compile_definitions(scope_doom PRIVATE PAD_FILES)
set_source_files_properties(${OURS} PROPERTIES COMPILE_OPTIONS "-O2;-Wall;-Wextra;-Wno-unused-parameter;-Wdouble-promotion")
set_source_files_properties(${SIM}/doommap.c PROPERTIES COMPILE_OPTIONS "-O2;-w" COMPILE_DEFINITIONS AM_Drawer=dropped_AM_Drawer)
set_source_files_properties(engine/lite_render.c PROPERTIES OBJECT_DEPENDS ${ANGLES})
# The radio for the pad only: Bluetooth without Wi-Fi's network
target_link_libraries(scope_doom pico_stdlib pico_rand pico_multicore hardware_pio hardware_dma hardware_flash hardware_spi hardware_pwm hardware_uart hardware_watchdog
    pico_cyw43_arch_none pico_btstack_ble pico_btstack_cyw43)
# The Wi-Fi firmware from its partition (../boot). The SDK wants 4 KB for a moment to find it: Doom's zone, still unused
pico_use_wifi_firmware_partition(scope_doom NO_EMBEDDED_PT)
set_source_files_properties(${PICO_SDK_PATH}/src/rp2_common/pico_cyw43_driver/cyw43_driver.c PROPERTIES COMPILE_DEFINITIONS "malloc=doom_early_malloc;free=doom_early_free")
# The libraries are built for size (CMAKE_BUILD_TYPE in the Makefile); what draws, for speed as in the clock
set_source_files_properties(${CLOCKS} PROPERTIES COMPILE_OPTIONS "-O3")
target_link_options(scope_doom PRIVATE -Wl,--print-memory-usage)
pico_enable_stdio_usb(scope_doom 1)
pico_enable_stdio_uart(scope_doom 0)
pico_add_extra_outputs(scope_doom)
