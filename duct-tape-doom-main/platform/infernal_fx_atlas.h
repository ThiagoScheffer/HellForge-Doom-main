#ifndef DOOM_INFERNAL_FX_ATLAS_H
#define DOOM_INFERNAL_FX_ATLAS_H
#include "infernal_fx.h"
namespace doom_infernal_fx {
inline float noise(float x,float y,uint32_t seed){
    int a=int(std::floor(x)),b=int(std::floor(y));float u=smooth(x-a),v=smooth(y-b);
    auto cell=[&](int i,int j){return float(hash(uint32_t(i)*73856093u^uint32_t(j)*19349663u^seed)>>8)/16777216.f;};
    return mix(mix(cell(a,b),cell(a+1,b),u),mix(cell(a,b+1),cell(a+1,b+1),u),v);
}
inline float fbm(float x,float y,uint32_t seed){float n=0,weight=.57f;for(int i=0;i<4;++i){n+=weight*noise(x,y,seed+uint32_t(i)*101u);x=x*2.03f+3.1f;y=y*2.01f-2.7f;weight*=.48f;}return n;}
inline std::vector<uint8_t> atlas(){
    std::vector<uint8_t> data(atlasSize*atlasSize*2,0);
    for(int frame=0;frame<16;++frame){bool smoke=frame>=8;float phase=(frame%8)*.785398163f;
        float cx=std::cos(phase)*.55f,cy=std::sin(phase)*.55f;
        uint32_t seed=smoke?0x82f35d8u:0xa7b84c19u;
        for(int y=2;y<tileSize-2;++y)for(int x=2;x<tileSize-2;++x){
            float u=(x+.5f)/64.f-1.f,v=(y+.5f)/64.f-1.f;
            float wx=u+(fbm(u*2.8f+cx,v*2.8f+cy,seed)-.5f)*.52f;
            float wy=v+(fbm(u*3.1f-cy,v*2.7f+cx,seed+37)-.5f)*.52f;
            float radius=std::sqrt(wx*wx+wy*wy);
            float n=fbm(wx*3.6f+cx,wy*3.6f+cy,seed+81);
            float envelope=1-smooth((std::hypot(u,v)-.42f)/.54f);
            float body=unit((1-radius)*1.8f+(n-.48f)*1.8f);
            float density=envelope*smooth(body)*(smoke?(.48f+.52f*n):(.30f+.70f*smooth(n*1.35f)));
            if(!smoke)density*=.66f+.34f*noise(wx*13.f,wy*13.f,seed+9);
            int i=((frame/4*tileSize+y)*atlasSize+frame%4*tileSize+x)*2;
            data[i+1]=uint8_t(std::round(unit(density)*255));
        }
    }return data;
}
inline int frameIndex(bool smoke,int phase){return (smoke?8:0)+((phase%8+8)%8);}
} // namespace
#endif
