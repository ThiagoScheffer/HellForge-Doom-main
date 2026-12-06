/* Isolate Windows resource APIs from the Doom engine header macros. */
#include "storm_audio.h"
#include "../mod_audio.h"
#include <memory>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace doom3d { namespace storm_audio {
bool readResource(int number,Clip &clip) {
#ifdef _WIN32
    HMODULE module=GetModuleHandleA(nullptr);
    if(!module)return false;
    HRSRC found=FindResourceA(module,MAKEINTRESOURCEA(number),RT_RCDATA);
    if(!found)return false;
    DWORD bytes=SizeofResource(module,found);
    HGLOBAL handle=LoadResource(module,found);
    const void *data=handle?LockResource(handle):nullptr;
    if(!data||!bytes||bytes>64u*1024u*1024u)return false;
    try {
        const auto *begin=static_cast<const std::uint8_t*>(data);
        auto decoded=doommod::decodeAudio(std::vector<std::uint8_t>(begin,begin+bytes));
        SDL_AudioSpec source{SDL_AUDIO_F32,decoded.channels,decoded.rate};
        SDL_AudioSpec destination{SDL_AUDIO_S16LE,2,44100};
        Uint8 *converted=nullptr;int length=0;
        if(!SDL_ConvertAudioSamples(&source,reinterpret_cast<const Uint8*>(decoded.pcm.data()),
              int(decoded.pcm.size()*sizeof(float)),&destination,&converted,&length))return false;
        std::unique_ptr<Uint8,decltype(&SDL_free)> owned(converted,SDL_free);
        if(!converted||length<=0||length%4)return false;
        clip.pcm.assign(converted,converted+length);
        clip.spec=destination;
        return true;
    } catch(...) {return false;}
#else
    (void)number;(void)clip;return false;
#endif
}
}} // doom3d::storm_audio
