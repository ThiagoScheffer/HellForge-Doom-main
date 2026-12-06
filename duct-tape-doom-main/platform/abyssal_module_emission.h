#ifndef HF_ABYSSAL_MODULE_EMISSION_H
#define HF_ABYSSAL_MODULE_EMISSION_H
/* Original HELLFORGE render-only material profiles. The mask is derived once
 * from the isolated sprite's indexed pixels and active PLAYPAL; never paints
 * or modifies the source artwork, actor states or collision. */
#include "../linuxdoom-1.10/p_abyssal.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace hf_module_glow {
inline bool hasMask(int id,int frame){
    if(id==ABYSSAL_ABADDON)return frame<=5||frame>=32;
    if(id==ABYSSAL_AZAZEL)return frame<=10;
    if(id==ABYSSAL_BLOT)return frame==22;
    if(id==ABYSSAL_BLOOD_GHOST)return frame<=5;
    if(id==ABYSSAL_FLESHWIZARD)return frame<=5;
    return false;
}
inline uint32_t tint(int id){ // little-endian unorm RGB; zero means artwork hue
    switch(id){
    case ABYSSAL_BLOT:return 0x000510ffu;
    case ABYSSAL_AZAZEL:return 0x00152bffu;
    case ABYSSAL_BLOOD_GHOST:return 0x00100b8cu;
    case ABYSSAL_FLESHWIZARD:return 0x00c4c4c4u;
    default:return 0;
    }
}
inline bool aura(int id){return id==ABYSSAL_BLOOD_GHOST||id==ABYSSAL_FLESHWIZARD;}
inline unsigned weight(int id,int frame,unsigned rotation,float x,float y,unsigned r,unsigned g,unsigned b){
    const bool red=r>g+22&&r>b+22;
    const unsigned peak=std::max({r,g,b});
    switch(id){
    case ABYSSAL_BLOT: // red eyes only; dark body stays dark
        return frame==22&&red&&x>.28f&&x<.72f&&y>.27f&&y<.55f?std::min(255u,135u+r):0;
    case ABYSSAL_ABADDON:
        if(frame>=32)return peak>12?std::min(255u,70u+peak):0;
        if(frame>5||rotation==3||rotation==4||rotation==5)return 0;
        // Gold eye in the upper face; crimson mouth only during attack.
        if(y>.22f&&y<.62f&&x>.20f&&x<.80f&&r>70&&g>45&&r>=g&&g>b+20)return 255;
        if(frame>=1&&frame<=3&&red&&r>65&&y>.40f&&y<.82f&&x>.16f&&x<.84f)return std::min(255u,80u+r);
        return 0;
    case ABYSSAL_AZAZEL:
        // The wings occupy the upper outer portion of the registered living
        // frames. Their neutral bones also carry a restrained red edge glow.
        if(frame>10)return 0;
        if(y<.43f&&(x<.29f||x>.71f))return red?std::min(255u,90u+r):peak>28?std::min(155u,45u+peak/2):0;
        if(y<.55f&&red&&(x<.36f||x>.64f))return std::min(255u,85u+r);
        return 0;
    case ABYSSAL_BLOOD_GHOST:return frame<=5&&red?std::min(155u,25u+r/2):0;
    case ABYSSAL_FLESHWIZARD:return frame<=5&&peak>20?std::min(125u,24u+peak/3):0;
    default:return 0;
    }
}
inline std::vector<unsigned char> mask(int id,int frame,unsigned rotation,int w,int h,
    const unsigned char *pixels,const unsigned char *palette){
    if(!hasMask(id,frame)||w<=0||h<=0||w>512||h>512||!pixels||!palette)return {};
    std::vector<unsigned char> result(size_t(w)*h);bool any=false;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const size_t i=size_t(y)*w+x;
        if(!pixels[2*i+1])continue;
        const auto *rgb=palette+3*pixels[2*i];
        result[i]=static_cast<unsigned char>(weight(id,frame,rotation,(x+.5f)/w,(y+.5f)/h,rgb[0],rgb[1],rgb[2])*pixels[2*i+1]/255u);
        any|=result[i]!=0;
    }
    if(!any)result.clear();
    return result;
}
struct Light {float radius,strength,height;float r,g,b;};
inline Light light(int id,bool projectile){
    switch(id){
    case ABYSSAL_ABADDON:return projectile?Light{144,.85f,.5f,1.f,.16f,.10f}:Light{100,.40f,.72f,1.f,.57f,.15f};
    case ABYSSAL_AZAZEL:return {176,.62f,.85f,1.f,.08f,.10f};
    case ABYSSAL_BLOT:return {96,.78f,.65f,1.f,.025f,.035f};
    case ABYSSAL_BLOOD_GHOST:return {112,.36f,.55f,.62f,.035f,.055f};
    case ABYSSAL_FLESHWIZARD:return {144,.45f,.58f,.72f,.72f,.72f};
    default:return {};
    }
}
}
#endif
