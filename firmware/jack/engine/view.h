/*
 * What the engine keeps in std::vector, as arrays that lie in the flash, read in place. The game's data for the flash
 * (tools/pack.cpp) is built of the same. GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

/* An array elsewhere */
template <typename T> struct lean_view {
    const T *p;
    uint32_t n;
    size_t size() const { return n; }
    T &operator[](size_t i) const { return const_cast<T *>(p)[i]; }
};
/* An array some bytes behind this: the same wherever the data lies */
template <typename T> struct lean_near {
    int32_t off;
    uint32_t n;
    size_t size() const { return n; }
    T &operator[](size_t i) const { return reinterpret_cast<T *>(reinterpret_cast<intptr_t>(this) + off)[i]; }
    void set(const T *p, size_t count) { off = (int32_t)(reinterpret_cast<intptr_t>(p) - reinterpret_cast<intptr_t>(this)); n = (uint32_t)count; }
};
/* std::optional, its place known */
template <typename T> struct lean_maybe {
    T v;
    int16_t there;
    T &value() { return v; }
    void emplace() { there = 1; }
};
