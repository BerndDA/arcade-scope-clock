/* In place of SDL, bgfx and Dear ImGui, which the engine's files name but, with jacksys.cpp, do not need. */
#pragma once
struct SDL_Window;
inline bool SDL_SetWindowTitle(SDL_Window *, const char *) { return true; }
