#ifndef HELLFORGE_PIXEL_SURFACE_FX_H
#define HELLFORGE_PIXEL_SURFACE_FX_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace doom_pixel_fx {
struct Crown { int x=0,y=0; bool valid=false; };

inline bool covered(const std::uint8_t *pixels,int width,int height,int x,int y) {
    return pixels&&x>=0&&x<width&&y>=0&&y<height&&
        pixels[(std::size_t(y)*width+x)*2+1]>=128;
}

inline Crown findCrown(const std::uint8_t *pixels,int width,int height) {
    for(int y=0;y<height;++y) {
        int best=-1, distance=width+1;
        for(int x=0;x<width;++x) {
            if(!covered(pixels,width,height,x,y))continue;
            bool connected=false;
            for(int dx=-1;dx<=1;++dx)
                connected|=covered(pixels,width,height,x+dx,y+1);
            connected|=covered(pixels,width,height,x-1,y)||
                       covered(pixels,width,height,x+1,y);
            const int fromCenter=std::abs(2*x-(width-1));
            if(connected&&fromCenter<distance) {best=x;distance=fromCenter;}
        }
        if(best>=0)return {best,y,true};
    }
    return {};
}

inline float smooth(float t) {
    t=std::clamp(t,0.f,1.f);
    return t*t*(3.f-2.f*t);
}

inline float random01(std::uint32_t x) {
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; x^=x>>16;
    return float(x&0xffffffu)/16777216.f;
}

enum class FireStage : std::uint8_t { Ignition,Burning,Smouldering,Cooling,Expired };
struct FireVisual {
    FireStage stage=FireStage::Expired;
    float flame=0.f,ember=0.f,smoke=0.f;
    unsigned frame=0;
};

inline FireVisual fireVisual(int age,int rate) {
    if(age<0||rate<=0||float(age)/rate>=24.f)return {};
    const float seconds=float(age)/rate;
    const unsigned frame=unsigned(seconds*5.f)&3u;
    if(seconds<3.f) {
        const float t=smooth(seconds/3.f);
        return {FireStage::Ignition,.70f*t,.85f,.15f+.25f*t,frame};
    }
    if(seconds<15.f)return {FireStage::Burning,1.f,.85f,.55f,frame};
    if(seconds<21.f) {
        const float t=smooth((seconds-15.f)/6.f);
        return {FireStage::Smouldering,.20f*(1.f-t),1.f-.45f*t,.75f-.30f*t,frame};
    }
    const float t=1.f-smooth((seconds-21.f)/3.f);
    return {FireStage::Cooling,0.f,.50f*t,.20f*t,0};
}

// Thermal plasma is a short actor burn, not the 24-second wood effect.
inline FireVisual thermalFireVisual(int age,int duration,int rate) {
    if(age<0||duration<=0||rate<=0||age>=duration)return {};
    const float t=float(age)/duration;
    const unsigned frame=(unsigned(age)*12u/unsigned(rate))%6u;
    if(t<.10f) {
        const float a=smooth(t/.10f);
        return {FireStage::Ignition,.25f+.75f*a,.50f+.35f*a,.05f+.15f*a,frame};
    }
    if(t<.70f)return {FireStage::Burning,1.f,.85f,.20f+.30f*(t-.10f)/.60f,frame};
    if(t<.90f) {
        const float a=smooth((t-.70f)/.20f);
        return {FireStage::Smouldering,1.f-.90f*a,.85f-.35f*a,.50f+.15f*a,frame};
    }
    const float a=1.f-smooth((t-.90f)/.10f);
    return {FireStage::Cooling,.10f*a,.50f*a,.65f*a,frame};
}

// Top-to-bottom 9x11 masks: 0 transparent, 1 red, 2 orange,
// 3 yellow-orange, 4 hot core. Fixed masks, no per-frame allocation.
inline constexpr int thermalFlameWidth=9,thermalFlameHeight=11;
inline constexpr const char *thermalFlameMasks[6][thermalFlameHeight]={
    {"000100000","000110000","001110010","001221010","011232110","012333210","012343210","123444321","123443321","012333210","001222100"},
    {"000001000","000011000","001012000","001122000","001232100","011233110","012343210","123444321","123444321","012333210","001221100"},
    {"010000000","011000000","012000100","012101100","012222100","012332210","123343210","123444321","123443210","012332100","001221000"},
    {"000010000","000010000","000121000","001121000","001232010","011233110","012343210","123444321","123443321","012333210","001222100"},
    {"000000100","000001100","000012100","010122100","011232100","012333210","012343210","123444321","123444321","012333210","001222100"},
    {"000100000","001100000","001210010","001210110","011222110","012333210","012343210","123444321","123444321","012333210","001222100"}
};
// Merge neighboring pixels with identical color into a single horizontal run.
template<class Emit> inline void thermalFlameRuns(unsigned frame,bool mirrored,Emit emit) {
    const auto &mask=thermalFlameMasks[frame%6u];
    for(int row=0;row<thermalFlameHeight;++row) {
        const auto at=[&](int x){return mask[row][mirrored?thermalFlameWidth-1-x:x];};
        for(int x=0;x<thermalFlameWidth;) {
            const char color=at(x);int end=x+1;
            while(end<thermalFlameWidth&&at(end)==color)++end;
            if(color!='0')emit(x,end,row,unsigned(color-'0'));
            x=end;
        }
    }
}

enum class SurfaceMark : std::uint8_t { Original,Scorch,Warm,Ember,HotEmber };
inline SurfaceMark burningWoodTexel(int x,int y,int width,int height,
                                    unsigned stage,unsigned frame,std::uint32_t seed) {
    if(width<=0||height<=0||stage>=4)return SurfaceMark::Original;
    const float u=(x+.5f)/width,v=(y+.5f)/height;
    const float trunk=1.f-std::abs(2.f*u-1.f);
    const auto cellSeed=seed^(std::uint32_t(x/2)*0x9e3779b9u)^
        (std::uint32_t(y/3)*0x85ebca6bu);
    const float cell=random01(cellSeed);
    const float crack=random01(seed^(std::uint32_t(x)*0x27d4eb2du)^
        (std::uint32_t(y/4)*0x165667b1u));
    const float flicker=random01(cellSeed^(frame*0x7f4a7c15u));
    const float heat=.28f+.72f*trunk;
    if(stage==0&&v>.30f+.25f*cell)return SurfaceMark::Original;
    if(stage==3)return cell>.15f?SurfaceMark::Scorch:SurfaceMark::Original;
    if(crack>.91f&&cell<heat) {
        if(flicker>.80f&&stage<2)return SurfaceMark::HotEmber;
        if(flicker>.35f)return SurfaceMark::Ember;
    }
    if(stage<2&&cell<.16f*heat&&flicker>.50f)return SurfaceMark::Warm;
    const float scorch=stage==0?.30f:stage==1?.52f:.76f;
    return cell<scorch?SurfaceMark::Scorch:SurfaceMark::Original;
}
} // namespace doom_pixel_fx
#endif
