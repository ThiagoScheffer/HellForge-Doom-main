#pragma once
#include <stdint.h>
using SDL_Time=int64_t;
#define SDL_MESSAGEBOX_INFORMATION 1
#define SDL_MESSAGEBOX_WARNING 2
uint64_t SDL_GetTicksNS(); bool SDL_GetCurrentTime(SDL_Time *); int SDL_GetVersion(); const char *SDL_GetPlatform(); bool SDL_OpenURL(const char*); bool SDL_ShowSimpleMessageBox(unsigned,const char*,const char*,void*);
