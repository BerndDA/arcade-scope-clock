/*
 * Before each of the engine's files (-include): what they shall find instead. GPL-2.0, as Intenseflow.
 */
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unordered_map>

/* The keys that are down (id_in.h: a std::unordered_map by SDL's names): a table, SDL3/SDL.h's names are below 256 */
namespace std {
template<class K, class V> class lean_keys {
    V down[256];
public:
    V &operator[](K k) { return down[(unsigned)k & 255]; }
    void clear() { memset(down, 0, sizeof down); }
};
}
#define unordered_map lean_keys

/* What the engine took from its files lies in the flash */
extern "C" void lean_free(void *p);
extern "C" void lean_exit(int code) __attribute__((noreturn));
#define free lean_free
#define exit lean_exit
