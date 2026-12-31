/*
 * The game's data in the flash, made by tools/pack.cpp from its files: unpacked, the bodies and animations laid out as
 * the engine's structs (vars.h, anim.h), the pictures as strokes. Its first word tells which game this is
 * (../../common/boot/boot.h). GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <stdint.h>

#define DATA_MAGIC 0x314b434a                   /* "JCK1" */
/* A file in a .PAK (its name without that, its number), or one by itself (number -1). Those of a name follow each other */
struct data_entry { char name[12]; int32_t index; uint32_t at, size; };
struct data_t { uint32_t magic, size, n; data_entry e[]; };

/* LISTBODY's: where its parts are, from this struct on, and how many. Its faces as bytes in a row, read much faster than
   the engine's structs: first the largest ball's size (two bytes), then for each: type << 5 | corners, color, material, each
   corner's vertex, a ball's size (two bytes) */
struct data_part { uint32_t at, n; };
struct data_body { uint16_t flags; int16_t zv[6]; uint8_t scratch[12]; uint16_t none; data_part vertices, order, groups, primitives; };
/* LISTANIM's */
struct data_anim { uint16_t frames, groups; data_part frame; };
