#pragma once
#include <array>
#include <algorithm>
namespace doom_visor_layout {
struct Piece {float x,y,w,h,u0,v0,u1,v1;};
// Atlas: 1537x528. Height-based scale preserves top and corner proportions;
// only the low middle sill stretches. All pieces meet on the same baseline.
inline std::array<Piece,8> pieces(float x,float y,float w,float h){
    std::array<Piece,8> result{};const float scale=std::min(h/959.f,w/1537.f*1.35f);
    const float topW=1004*scale,side=300*scale,bottom=149*scale;
    for(int layer=0;layer<2;++layer){float off=layer*264.f;int i=layer*4;
        result[i]={x+(w-topW)*.5f,y,topW,105*scale,266.f/1537,off/528,1270.f/1537,(off+105)/528};
        result[i+1]={x,y+h-bottom,side,bottom,0,(off+112)/528,300.f/1537,(off+261)/528};
        result[i+2]={x+side,y+h-bottom,std::max(0.f,w-2*side),bottom,300.f/1537,(off+112)/528,1237.f/1537,(off+261)/528};
        result[i+3]={x+w-side,y+h-bottom,side,bottom,1237.f/1537,(off+112)/528,1,(off+261)/528};
    }return result;
}
}
