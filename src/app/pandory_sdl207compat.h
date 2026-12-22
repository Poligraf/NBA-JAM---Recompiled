// Pandory DX: the device's SDL is 2.0.7. A few controller names and one type arrived later (2.0.14); the names are only
// used to label buttons and these buttons do not exist in 2.0.7, so the values never come up.
#pragma once
#include <SDL.h>
#ifndef SDL_CONTROLLER_BUTTON_MISC1
#define SDL_CONTROLLER_BUTTON_MISC1 21
#define SDL_CONTROLLER_BUTTON_PADDLE1 22
#define SDL_CONTROLLER_BUTTON_PADDLE2 23
#define SDL_CONTROLLER_BUTTON_PADDLE3 24
#define SDL_CONTROLLER_BUTTON_PADDLE4 25
#define SDL_CONTROLLER_BUTTON_TOUCHPAD 26
struct SDL_Locale { const char *language; const char *country; };
#endif
