/* Original HELLFORGE conversion, shared by the startup loader and tests. */
#ifndef HF_LIVING_ACOUSTICS_PCM_H
#define HF_LIVING_ACOUSTICS_PCM_H
#include "../mod_audio.h"
#include "made_bank.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
static inline unsigned char *HF_LivingConvert(const doommod::Audio &a,int *length) {
    if(!length)return nullptr;
    *length=0;
    if(a.rate<4000||a.rate>192000||a.channels<1||a.channels>2||a.pcm.empty()||a.pcm.size()>16u*1024u*1024u||a.pcm.size()%a.channels)throw std::runtime_error("Invalid PCM layout");
    for(float v:a.pcm)if(!std::isfinite(v)||std::fabs(v)>1)throw std::runtime_error("Invalid PCM sample");
    double duration=double(a.frames())/a.rate;
    if(duration<1.25||duration>30)throw std::runtime_error("Expected 1.25 to 30 seconds");
    int n=int(duration*MADE_RATE),fade=MADE_RATE/4,loop=n-fade;
    std::vector<float> pcm(n);double ratio=double(a.rate)/MADE_RATE;
    auto mono=[&](int i){i=std::clamp(i,0,a.frames()-1);float v=0;for(int c=0;c<a.channels;++c)v+=a.pcm[size_t(i)*a.channels+c];return v/a.channels;};
    for(int i=0;i<n;++i){double pos=i*ratio;int j=int(pos);if(ratio>1){double end=pos+ratio,total=0;for(int k=j;k<end;++k)total+=mono(k)*(std::min(end,double(k+1))-std::max(pos,double(k)));pcm[i]=float(total/ratio);}else pcm[i]=mono(j)+(mono(j+1)-mono(j))*float(pos-j);}
    for(int i=0;i<fade;++i){float w=float(i)/fade;pcm[i]=pcm[i]*w+pcm[loop+i]*(1-w);}
    double mean=0;for(int i=0;i<loop;++i)mean+=pcm[i];mean/=loop;
    double energy=0;float peak=0;for(int i=0;i<loop;++i){pcm[i]-=float(mean);energy+=double(pcm[i])*pcm[i];peak=std::max(peak,std::fabs(pcm[i]));}
    float rms=float(std::sqrt(energy/loop));if(rms<.0001f)throw std::runtime_error("Silent OGG");
    float gain=std::min({.095f/rms,.8f/peak,4.f});
    auto *data=static_cast<unsigned char*>(std::malloc(loop));if(!data)return nullptr;
    for(int i=0;i<loop;++i)data[i]=static_cast<unsigned char>(std::clamp(int(std::lround(128+127*gain*pcm[i])),0,255));
    *length=loop;return data;
}
#endif
