/*
 * COMICS: where make comics puts the pack (tools/pack_comics.js, the format in
 * firmware/common/scope/comic.c, which plays it): the 256 KB below the tunes
 * at 2 MB. So the firmware itself must stay below 1.75 MB (make build checks).
 */
#pragma once

#define COMICS_OFFSET (0x1C0000u)
#define COMICS_SIZE (0x40000u)
