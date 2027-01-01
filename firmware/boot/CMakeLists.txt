cmake_minimum_required(VERSION 3.13)
# The boot loader with the partition table, and the Wi-Fi firmware for its partition: README.md. Pico SDK from ../controller/env.sh
include(pico_sdk_import.cmake)
project(scope_boot C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()
# The Wi-Fi driver without management frame protection, as the clock's
include(../common/cyw43/no_mfp.cmake)
set(CLOCK ${CMAKE_CURRENT_LIST_DIR}/../controller/src/system)
# With the clock's settings, for the Wi-Fi network and the server
# and its beam and loading picture. The shapes are drawn on the Mac (tools/pictures.c): no room for the code that draws
set(OUTPUT ${CLOCK}/../output)
set(SCENES ${CLOCK}/../scenes)
set(SCOPE ${CMAKE_CURRENT_LIST_DIR}/../common/scope)
set(SNES ${CMAKE_CURRENT_LIST_DIR}/../common/snes)
add_executable(scope_boot src/main.c src/load.c src/stick.c ${SNES}/sfile.c src/show.c ${CLOCK}/settings.c ${SCENES}/loading.c
    ${OUTPUT}/beam.c ${OUTPUT}/stream.c ${OUTPUT}/vfill.c ${OUTPUT}/calib.c ${OUTPUT}/spirals.c ${CMAKE_BINARY_DIR}/pictures.h)
pico_generate_pio_header(scope_boot ${OUTPUT}/beam.pio)
set(DRAW ${CMAKE_CURRENT_LIST_DIR}/tools/pictures.c ${SCENES}/loading.c ${SCOPE}/dlist.c)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/pictures.h DEPENDS ${DRAW} ${SCENES}/loading.h ${SCOPE}/scope.h
    COMMAND /usr/bin/cc -std=c11 -O1 -Wall -I${SCENES} -I${SCOPE} -o pictures ${DRAW} -lm
    COMMAND ./pictures pictures.h VERBATIM)
target_compile_definitions(scope_boot PRIVATE SCOPE_DL_MAX=256 VIDEO_CHUNK=4)
# It prints no fractions: their code is as large as that for the stick
target_compile_definitions(scope_boot PRIVATE PICO_PRINTF_SUPPORT_FLOAT=0 PICO_PRINTF_SUPPORT_EXPONENTIAL=0 PICO_PRINTF_SUPPORT_LONG_LONG=0 PICO_PRINTF_SUPPORT_PTRDIFF_T=0)
# The tube's gain, as the clock's build
set(TUBE "DG7-74A" CACHE STRING "The tube: DG7-74A or DG7-32")
if(TUBE STREQUAL "DG7-74A")
    target_compile_definitions(scope_boot PRIVATE SCOPE_TUBE_DG7_74A)
endif()
target_include_directories(scope_boot PRIVATE src ../common/boot ${SNES} ${CLOCK} ${OUTPUT} ${SCENES} ${SCOPE} ${CMAKE_BINARY_DIR})
target_compile_options(scope_boot PRIVATE -Wall -Wextra)
target_link_libraries(scope_boot pico_stdlib pico_multicore hardware_pio hardware_dma hardware_flash hardware_watchdog hardware_spi hardware_uart hardware_pwm pico_flash pico_sha256 pico_btstack_flash_bank_headers pico_cyw43_arch_lwip_poll)
target_link_options(scope_boot PRIVATE -Wl,--print-memory-usage)
pico_set_binary_type(scope_boot copy_to_ram)
pico_embed_pt_in_binary(scope_boot ${CMAKE_CURRENT_LIST_DIR}/partitions.json)
# The Wi-Fi firmware from its partition; the target scope_boot_wifi_firmware is the blob for that
pico_use_wifi_firmware_partition(scope_boot NO_EMBEDDED_PT)
# TALK=1: what load.c does, over USB
if(TALK)
    target_compile_definitions(scope_boot PRIVATE LOG=printf USBD_PRODUCT="Arcade Scope Boot")
    pico_enable_stdio_usb(scope_boot 1)
else()
    pico_enable_stdio_usb(scope_boot 0)
endif()
pico_enable_stdio_uart(scope_boot 0)
pico_add_extra_outputs(scope_boot)
