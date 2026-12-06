#ifndef HF_GLASS_AUDIO_PCM_H
#define HF_GLASS_AUDIO_PCM_H
#include "../mod_audio.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdlib>
namespace hfglass {
// Startup-only one-shot conversion. No loop seam, no playback allocations.
inline unsigned char *convert(const doommod::Audio&a,int *length){
    if(!length)return nullptr;*length=0;
    constexpr int rate=22050;
    if(a.channels<1||a.channels>2||a.rate<4000||a.rate>192000||a.pcm.size()%a.channels)return nullptr;
    const int frames=a.frames();if(frames<a.rate/100||frames>10*a.rate)return nullptr;
    for(float v:a.pcm)if(!std::isfinite(v))return nullptr;
    const int n=(int)std::lround(double(frames)*rate/a.rate);if(n<220||n>rate*10)return nullptr;
    auto mono=[&](int i){i=std::clamp(i,0,frames-1);float v=0;for(int c=0;c<a.channels;++c)v+=std::clamp(a.pcm[size_t(i)*a.channels+c],-1.f,1.f);return v/a.channels;};
    std::vector<float> pcm(n);float peak=0;const double scale=double(a.rate)/rate;
    for(int i=0;i<n;++i){double x=i*scale;float v=0;
        if(scale>1){double end=std::min(double(frames),x+scale),weight=0;for(int j=int(x);j<end;++j){double w=std::min(end,double(j+1))-std::max(x,double(j));v+=float(w)*mono(j);weight+=w;}if(weight>0)v/=float(weight);}
        else{int j=int(x);float f=float(x-j);v=mono(j)*(1-f)+mono(j+1)*f;}
        pcm[i]=v;peak=std::max(peak,std::abs(v));
    }
    if(peak<.0001f)return nullptr;
    float gain=std::min(2.f,.85f/peak);auto*out=(unsigned char*)std::malloc((size_t)n);if(!out)return nullptr;
    for(int i=0;i<n;++i){float fade=std::min(1.f,float(n-1-i)/110.f);out[i]=(unsigned char)std::clamp((int)std::lround(128+127*pcm[i]*gain*fade),0,255);}
    *length=n;return out;
}
}
#endif
