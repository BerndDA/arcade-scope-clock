cmake_minimum_required(VERSION 3.20.0)

list(APPEND DTS_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sid_player)

# The C64 emulator, shared with the controller and the simulator
set(C64_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../common/c64)

target_sources(app PRIVATE
  src/main.c
  src/player.c
  src/sid_bus.c
  src/usb.c
  ${C64_DIR}/c64.c
)
target_include_directories(app PRIVATE ${C64_DIR})

# The emulator (c64.c includes cpu6502.c) is the hot path: optimise for speed
set_source_files_properties(${C64_DIR}/c64.c PROPERTIES COMPILE_OPTIONS "-O2")
