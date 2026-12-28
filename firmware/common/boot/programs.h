/* The programs the boot loader starts (boot.h); by itself, without the Pico's headers: the clock's menu runs on the Mac, too */
#pragma once

enum { BOOT_CLOCK = 0, BOOT_KART = 1, BOOT_DOOM = 2, BOOT_FZERO = 3, BOOT_MWORLD = 4, BOOT_WOLF = 5, BOOT_JACK = 6, BOOT_NONE = 0xFF };
