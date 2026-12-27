# Lua

[Lua](https://www.lua.org/) 5.4.9 (MIT licence, at the end of [lua.h](lua.h)), the language of the crazy clock's acts ([../crazy](../crazy/README.md)). Only its core: the compiler and the virtual machine, without `lauxlib`, the standard library and the command line. What an act may call is in [../crazy/script.c](../crazy/script.c).

Changed, in [luaconf.h](luaconf.h) and marked `scope-clock:`: 32-bit integers and float (the Pico's FPU has no double), no locale, a fixed seed so that an act runs the same each time, and fewer nested C calls, for a small stack.
