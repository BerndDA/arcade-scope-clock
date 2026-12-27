/* CRAZY CLOCK as a mode: the acts of ../common/crazy, and further ones from the server (acts/, tools/serve.py). Its
 * Lua and the files lie in the shared RAM. Its list is looked at again every few minutes: a new act comes by itself */
#pragma once

#include "mode.h"

extern const struct mode crazy_mode;
