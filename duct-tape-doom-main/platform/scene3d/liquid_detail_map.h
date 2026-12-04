#pragma once
// Small deterministic periodic material maps. Generated once, not embedded
// art; four scalar channels: height, roughness, wet/coverage, fine sediment.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace doom3d::liquid_detail {
constexpr int size=256,levels=9;
inline float hash(int x,int y,unsigned seed) {
    uint32_t h=uint32_t(x)*0x9e3779b9u^uint32_t(y)*0x85ebca6bu^seed;
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
    return float(h&65535u)/65535.f;
}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float noise(float u,float v,int n,unsigned seed) {
    float x=u*n,y=v*n;int ix=int(std::floor(x)),iy=int(std::floor(y));
    float fx=x-ix,fy=y-iy;fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);
    auto at=[&](int a,int b){return hash((a%n+n)%n,(b%n+n)%n,seed);};
    return mix(mix(at(ix,iy),at(ix+1,iy),fx),mix(at(ix,iy+1),at(ix+1,iy+1),fx),fy);
}
inline std::vector<uint8_t> build(unsigned kind) {
    const unsigned seed=0x22db48b7u*kind;
    std::vector<uint8_t> data(size*size*4);
    auto encode=[](float a){return uint8_t(std::lround(std::clamp(a,0.f,1.f)*255.f));};
    for(int y=0;y<size;++y)for(int x=0;x<size;++x) {
        float u=(x+.5f)/size,v=(y+.5f)/size;
        // Periodic domain warp: keep wrap continuity while breaking grid-like relief.
        float wu=u+.115f*(noise(u,v,7,seed+101)-.5f);
        float wv=v+.115f*(noise(u,v,7,seed+131)-.5f);
        float broad=noise(wu,wv,5,seed),mid=noise(wu,wv,13,seed+11);
        float small=noise(wu,wv,37,seed+37),grain=noise(u,v,91,seed+71);
        if(kind==5)small=.55f*small+.45f*(1.f-std::abs(2.f*noise(wu,wv,57,seed+51)-1.f));
        float relief=.46f*broad+.28f*mid+.17f*small+.09f*grain;
        if(kind==5||kind==6)relief=.18f*broad+.34f*mid+.30f*small+.18f*grain;
        float rough=std::clamp(.25f+.55f*mid+.20f*small,0.f,1.f);
        auto i=(y*size+x)*4;
        data[i]=encode(relief);data[i+1]=encode(rough);
        data[i+2]=encode(.65f*broad+.35f*mid);data[i+3]=encode(.55f*small+.45f*grain);
    }
    // Box-filtered periodic mips: all material data is linear, not sRGB.
    std::size_t from=0;
    for(int n=size;n>1;n/=2){int m=n/2;std::size_t to=data.size();data.resize(to+m*m*4);
        for(int y=0;y<m;++y)for(int x=0;x<m;++x)for(int c=0;c<4;++c){
            unsigned total=0;for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx)
                total+=data[from+((y*2+dy)*n+x*2+dx)*4+c];
            data[to+(y*m+x)*4+c]=uint8_t((total+2)/4);
        }from=to;
    }return data;
}
}
