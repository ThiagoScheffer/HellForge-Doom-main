#include "../platform/scene3d/storm_audio.h"
#include <algorithm>
#include <cstdio>

int main() {
    using namespace doom3d::storm_audio;
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy");
    if(!SDL_InitSubSystem(SDL_INIT_AUDIO))return 1;
    for(int id=22001;id<=22003;++id) {
        Clip clip;
        if(!readResource(id,clip)||clip.spec.format!=SDL_AUDIO_S16LE||
           clip.spec.channels!=2||clip.spec.freq!=44100||clip.pcm.size()<4||
           clip.pcm.size()%4||std::none_of(clip.pcm.begin(),clip.pcm.end(),[](Uint8 b){return b!=0;})) {
            std::fprintf(stderr,"Invalid thunder resource %d\n",id);return 2;
        }
    }
    Clip missing;
    if(readResource(22999,missing)||!prepare())return 3;
    for(auto kind:{doom_storm::Kind::Close,doom_storm::Kind::Medium,doom_storm::Kind::Distant}) {
        play(kind,1.f,15);
        if(SDL_GetAudioStreamQueued(player().stream)<=0)return 4;
        muteQueued();
    }
    stop();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    std::puts("Thunder resources decoded and played successfully");
    return 0;
}
