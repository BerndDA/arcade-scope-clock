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
void app_stick(const char *args); /* @stick: a file from the USB stick on the SIDKick */
void app_fill(void);             /* @fill: the USB stick from the server */
void app_sidkick(void);          /* @sidkick: the SIDKick's updater */
void app_sidkick_server(void);   /* @sidkick server: new firmware for it from there */
void app_game(const char *name); /* restart into this program (shelf.h) */
