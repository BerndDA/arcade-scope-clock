cmake_minimum_required(VERSION 3.13)

# Pico SDK from ../controller/env.sh (PICO_SDK_PATH, PICO_BOARD=pico2_w)
include(${CMAKE_CURRENT_LIST_DIR}/../controller/pico_sdk_import.cmake)
project(scope_video C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(scope_video src/main.c src/vbeam.c src/wifi.c)
# The controller's PIO programs: "orbit" (here at 8 MHz) and "dac_spi"
pico_generate_pio_header(scope_video ${CMAKE_CURRENT_LIST_DIR}/../controller/src/beam.pio)
target_include_directories(scope_video PRIVATE src)
target_compile_options(scope_video PRIVATE -Wall -Wextra -Wdouble-promotion)
target_link_libraries(scope_video pico_stdlib pico_multicore hardware_pio hardware_dma
    pico_cyw43_arch_lwip_poll)
target_link_options(scope_video PRIVATE -Wl,--print-memory-usage)
pico_enable_stdio_usb(scope_video 1)
pico_enable_stdio_uart(scope_video 0)
# The frames come in at 100-200 KB/s: a receive buffer for several transfers
target_compile_definitions(scope_video PRIVATE CFG_TUD_CDC_RX_BUFSIZE=8192 CFG_TUD_CDC_EP_BUFSIZE=4096)
pico_add_extra_outputs(scope_video)
