/* What main.c lets the console (console.c) see and do */
#pragma once

#include <stdbool.h>

#include "menu.h"

enum scene app_scene(void);
void app_set_scene(enum scene s, bool attract);
void app_save_later(void);       /* settings changed: saved a while after the last change */
bool app_cal(void);              /* @cal's picture is up */
void app_cal_enter(void);
void app_cal_reset(void);        /* its values back to the start's, and stored */
void app_cal_apply(void);        /* the settings' calibration to the output */
bool app_letters(void);          /* @letters' picture is up */
void app_letters_enter(void);
bool app_strokes(void);          /* @strokes' picture is up */
void app_strokes_enter(void);
bool app_tilted(void);           /* @tilt's picture is up */
void app_tilted_enter(void);
bool app_spirals(void);          /* @spiral's picture is up */
void app_spirals_enter(void);
void app_game(unsigned game);    /* restart into BOOT_KART, BOOT_FZERO, BOOT_MWORLD, BOOT_WOLF or BOOT_JACK (menu.h: app_game_there) */
void app_doom(void);             /* the same into the boot loader, for Doom */
