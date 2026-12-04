#ifndef WCF_PRESENTATION_H
#define WCF_PRESENTATION_H
#include "weapon_definition.h"
#include <algorithm>
#include <vector>
namespace wcf {
inline constexpr unsigned frameLimit=64;
inline const char*frameName(const wcf_definition_t&d,unsigned i){
    if(i==0)return d.idle;
    if(i>=1&&i<=3)return d.fire[i-1];
    if(i==4)return d.pickup;
    if(i==5)return d.recovery;
    return i-6<d.poseCount&&d.poses?d.poses[i-6].sprite:nullptr;
}
// An authored region on an imported sprite, not a scene color classifier.
// Only hot flash pixels may emit; hands, idle and pickup art stay unlit.
inline std::vector<uint8_t> flashMask(const wcf_definition_t&d,int frame,int w,int h,
                                     const uint8_t*pixels,const uint8_t*palette){
    if(frame<0||frame>=3||w<=0||h<=0||!pixels||!palette)return {};
    const auto&r=d.flashRect[frame];if(r[2]<=r[0]||r[3]<=r[1])return {};
    std::vector<uint8_t> mask(size_t(w)*h);bool any=false;
    for(int y=std::max(0,int(r[1]));y<std::min(h,int(r[3]));++y)
        for(int x=std::max(0,int(r[0]));x<std::min(w,int(r[2]));++x){
            size_t i=size_t(y)*w+x;const uint8_t*c=palette+3*pixels[2*i];
            bool hot=c[0]>=180&&((c[0]>=c[1]+30&&c[0]>=c[2]+40)||(c[0]>=235&&c[1]>=215&&c[2]>=190));
            if(hot&&pixels[2*i+1]){mask[i]=pixels[2*i+1];any=true;}
        }
    return any?mask:std::vector<uint8_t>{};
}
}
#endif
