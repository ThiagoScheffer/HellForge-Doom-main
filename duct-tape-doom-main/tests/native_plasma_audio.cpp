#include "../platform/native_sounds.h"
extern "C" {
#include "../platform/audio/resample.h"
#include "../platform/audio/made_bank.h"
int MadeBank_ReplaceImpact(int,int,unsigned char*,int,int) { return 0; }
}
#include <cmath>
#include <cstdio>
#include <stdexcept>
static void check(bool value,const char *message) { if(!value)throw std::runtime_error(message); }
int main() {
    try {
        Resample_Init();
        float constant[3]={.25f,.25f,.25f};
        for(int mode:{RESAMPLE_ORIGINAL,RESAMPLE_SMOOTH,RESAMPLE_CLEAN})
            for(int i=0;i<300;++i)check(std::abs(Resample_FloatLoop(constant,3,1,0,i/100.,mode)-.25f)<.00001f,"loop zero padded or wrong gain");
        check(std::abs(Resample_Float(constant,3,1,0,2.5,RESAMPLE_CLEAN)-.25f)>.001f,"one-shot interpolation unexpectedly wrapped");
        float stereo[4]={.2f,-.4f,.2f,-.4f};
        check(std::abs(Resample_FloatLoop(stereo,2,2,1,1.9,RESAMPLE_CLEAN)+.4f)<.00001f,"stereo loop crosses channels");
        NativeSounds_Init();
        hf_sound_view loop{},firing{},same{};
        hf_sound_view idle{};
        check(NativeSounds_Get(HF_SOUND_PLASMA_IDLE,&idle)&&idle.frames>32&&idle.rate>0&&idle.channels>=1&&idle.channels<=2,"invalid embedded idle loop");
        check(NativeSounds_Get(HF_SOUND_PLASMA_LOOP,&loop)&&loop.rate==44100&&loop.channels==1&&loop.frames>32,"invalid embedded loop");
        check(NativeSounds_Get(HF_SOUND_PLASMA_FIRING,&firing)&&firing.rate==44100&&firing.channels==2&&firing.frames>32,"invalid embedded firing");
        for(int id=HF_SOUND_PROTON_READY;id<=HF_SOUND_PROTON_ARMING;++id) {
            hf_sound_view trap{};
            check(NativeSounds_Get(id,&trap)&&trap.frames>32&&trap.rate>0&&trap.channels>=1&&trap.channels<=2,"invalid embedded Proton Trap audio");
        }
        NativeSounds_Init();
        check(NativeSounds_Get(HF_SOUND_PLASMA_LOOP,&same)&&same.pcm==loop.pcm,"duplicate initialization rebuilt cache");
        check(std::abs(loop.pcm[0]-loop.pcm[loop.frames-1])<.005f,"prepared loop boundary is discontinuous");
        double pos=0; const double step=1.137;
        for(int i=0;i<loop.frames*3;++i){
            check(std::isfinite(Resample_FloatLoop(loop.pcm,loop.frames,1,0,pos,RESAMPLE_CLEAN)),"invalid loop output");
            pos+=step;if(pos>=loop.frames)pos=std::fmod(pos,loop.frames);
        }
        NativeSounds_Clear();
        check(!NativeSounds_Get(HF_SOUND_PLASMA_LOOP,&same)&&!same.pcm,"cache did not clear");
        NativeSounds_Init();check(NativeSounds_Get(HF_SOUND_PLASMA_FIRING,&firing),"cache reload failed");
        NativeSounds_Clear();
        std::puts("Native plasma audio tests passed");return 0;
    } catch(const std::exception &e) { std::fprintf(stderr,"%s\n",e.what());return 1; }
}
