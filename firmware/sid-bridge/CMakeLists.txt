cmake_minimum_required(VERSION 3.13)

# Pico SDK from the controller's env.sh (PICO_SDK_PATH, PICO_BOARD=pico2_w)
include(pico_sdk_import.cmake)
project(sid_bridge C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../common)
set(CONTROLLER ${CMAKE_CURRENT_LIST_DIR}/../controller)
# The controller's sid_bus.c with its SIDKick wiring (SID_BUS_PARALLEL), so both drive it alike
add_executable(sid_bridge src/sid_bridge.c src/midi_bt.c ${COMMON}/vice/vice_link.c
    ${COMMON}/midi/midi_sid.c ${COMMON}/midi/midi_ble.c ${CONTROLLER}/src/sid_bus.c)
pico_generate_pio_header(sid_bridge ${CMAKE_CURRENT_LIST_DIR}/src/sr595.pio)
target_include_directories(sid_bridge PRIVATE src ${CONTROLLER}/src ${COMMON}/midi ${COMMON}/vice)
pico_btstack_make_gatt_header(sid_bridge PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src/midi_gatt.gatt)
target_compile_definitions(sid_bridge PRIVATE SID_BUS_PARALLEL SID_KICK
    USBD_PRODUCT="SID bridge"                # VICE finds the port by this name
    CFG_TUD_CDC_RX_BUFSIZE=4096 CFG_TUD_CDC_TX_BUFSIZE=1024 CFG_TUD_CDC_EP_BUFSIZE=512
    PICO_STDIO_USB_STDOUT_TIMEOUT_US=2000)   # a log nobody reads doesn't hold up the writes
target_compile_options(sid_bridge PRIVATE -Wall -Wextra)
target_link_libraries(sid_bridge pico_stdlib pico_multicore pico_flash hardware_pio hardware_spi hardware_pwm
    pico_cyw43_arch_none pico_btstack_ble pico_btstack_cyw43)
pico_enable_stdio_usb(sid_bridge 1)
pico_enable_stdio_uart(sid_bridge 0)
pico_add_extra_outputs(sid_bridge)
