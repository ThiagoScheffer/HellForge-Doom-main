#pragma once
#include <stdint.h>
#include <strings.h>
#include <stddef.h>
typedef enum SDL_Scancode { SDL_SCANCODE_UNKNOWN,SDL_SCANCODE_ESCAPE,SDL_SCANCODE_Q,SDL_SCANCODE_F,SDL_SCANCODE_PAUSE,SDL_SCANCODE_F1,SDL_SCANCODE_F2,SDL_SCANCODE_F3,SDL_SCANCODE_F4,SDL_SCANCODE_F5,SDL_SCANCODE_F6,SDL_SCANCODE_F7,SDL_SCANCODE_F8,SDL_SCANCODE_F9,SDL_SCANCODE_F10,SDL_SCANCODE_F11,SDL_SCANCODE_F12,SDL_SCANCODE_R,SDL_SCANCODE_COUNT } SDL_Scancode;
extern const char *SDL_GetScancodeName(SDL_Scancode);
extern uint64_t SDL_GetTicksNS();
#define SDL_strcasecmp strcasecmp
extern uint64_t SDL_GetPerformanceCounter();
extern uint64_t SDL_GetPerformanceFrequency();
