/* Where the game keeps things in the C64's memory */
#pragma once

#define TH_DEMO 0x63                   /* not 0: its title, playing by itself; keys but space aren't looked at */
#define TH_IRQ 0x8943                  /* its interrupt: it runs */
#define TH_KEYS 0x9dda                 /* its picture of the keyboard, a byte a column */
