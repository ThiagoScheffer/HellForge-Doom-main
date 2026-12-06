#include "audio/living_acoustics_pcm.h"
#include <cassert>
#include <cstdio>
#include <limits>
int main(){
 for(int rate:{8000,11025,44100,48000,192000})for(int channels:{1,2}){
  doommod::Audio a;a.rate=rate;a.channels=channels;a.pcm.resize(rate*2*channels);
  for(int i=0;i<rate*2;++i)for(int c=0;c<channels;++c)a.pcm[i*channels+c]=.3f*std::sin(6.2831853*211.3*i/rate)+.1f;
  int n=0;auto *p=HF_LivingConvert(a,&n);assert(p&&n==2*MADE_RATE-MADE_RATE/4);double e=0,mean=0;for(int i=0;i<n;++i){float v=(p[i]-128)/127.f;mean+=v;e+=v*v;assert(std::fabs(v)<.81f);}assert(std::abs(mean/n)<.002);assert(std::abs(std::sqrt(e/n)-.095)<.002);assert(std::abs(int(p[n-1])-int(p[0]))<8);std::free(p);
 }
 doommod::Audio a;a.rate=11025;a.channels=1;a.pcm.resize(22050);int n=99;try{HF_LivingConvert(a,&n);assert(false);}catch(const std::runtime_error&){assert(n==0);}
 a.pcm[0]=std::numeric_limits<float>::quiet_NaN();try{HF_LivingConvert(a,&n);assert(false);}catch(const std::runtime_error&){assert(n==0);}
 a.pcm.assign(100,.4f);try{HF_LivingConvert(a,&n);assert(false);}catch(const std::runtime_error&){assert(n==0);}
 puts("Living Acoustics PCM conversion checks passed");
}
