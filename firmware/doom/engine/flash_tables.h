/* info.c's two large tables stay in the flash (40 KB): included before it. Nightmare writes to them (G_InitNew) */
#include "info.h"
#define states __attribute__((section(".flashdata.states"))) states
#define mobjinfo __attribute__((section(".flashdata.mobjinfo"))) mobjinfo
