#ifndef DOOM_EQUIPMENT_HUD_POLICY_H
#define DOOM_EQUIPMENT_HUD_POLICY_H
#include <cstddef>
#include <algorithm>
#include <cmath>
#include "gpu3d/visor_layout.h"
namespace doom_equipment {
inline constexpr int noticeAdvance(std::size_t length){return length>76?15:8;}
inline constexpr int stackStart(bool visor){return visor?34:28;}
// Screen coordinates are the shared 320x200 HUD atlas, not physical pixels.
// Reconstruct the viewport exactly as prepareFrame does, and use the actual
// middle visor sill geometry rather than a fixed offset from combat notices.
inline int scannerY(int viewX,int viewY,int viewW,int viewH,int renderW,int renderH,
                    bool widescreen,bool visor,int rows){
    if(renderW<=0||renderH<=0||viewW<=0||viewH<=0||rows<1||rows>2)return -1;
    const float uiW=std::min(float(renderW),renderH*4.f/3),uiH=uiW*.75f;
    const float uiX=(renderW-uiW)*.5f,uiY=widescreen?renderH-uiH:(renderH-uiH)*.5f;
    float x=uiX+uiW*viewX/320.f,y=uiY+uiH*viewY/200.f;
    float w=uiW*viewW/320.f,h=uiH*viewH/200.f;
    if(widescreen&&viewW==320){x=0;y=0;w=float(renderW);h=renderH-uiH*(1-viewH/200.f);}
    int limit=std::min(200,viewY+viewH);
    if(visor){
        const auto sill=doom_visor_layout::pieces(x,y,w,h)[2];
        limit=std::min(limit,int(std::floor((sill.y-uiY)*200.f/uiH)));
    }else if(limit>176)limit=176; // Keep clear of the bottom instruments without a visor.
    const int top=limit-4-9-(rows-1)*11;
    // Hide in unusually small views rather than move back into the aiming area.
    return top>=viewY+viewH/2+12&&top-1>=viewY?top:-1;
}
}
#endif
