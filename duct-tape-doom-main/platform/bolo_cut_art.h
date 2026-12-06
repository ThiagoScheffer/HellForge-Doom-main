#ifndef DOOM_BOLO_CUT_ART_H
#define DOOM_BOLO_CUT_ART_H
#include <array>
namespace doom_bolo_cut {
// Small procedural pixel-art incision. Coordinates are artwork texels, not
// physical dimensions. Opaque sprite coverage is checked by the caller.
enum Pixel { Empty, Recess, Edge, Lip, Stain };
constexpr int halfWidth=8, halfHeight=4;
constexpr int width=2*halfWidth+1, height=2*halfHeight+1;
constexpr int absInt(int v){return v<0?-v:v;}
constexpr Pixel sample(int x,int y){
    if(absInt(x)>halfWidth || absInt(y)>halfHeight)return Empty;
    const int center=(x+8)/5-1+((x==0||x==1)?1:0);
    const int d=y-center;
    if(absInt(x)<=6 && d==0)return Recess;
    if(absInt(x)<=5 && d==1)return Edge;
    if(absInt(x)<=6 && d==-1 && (x+8)%3!=0)return Lip;
    if(absInt(x)<=7 && absInt(d)<=1)return Edge;
    if(absInt(x)<=7 && absInt(d)==2 && (x+8)%3==1)return Stain;
    return Empty;
}
constexpr unsigned char alpha(Pixel p){
    return p==Recess?245:p==Edge?172:p==Lip?104:p==Stain?56:0;
}
constexpr auto makeAlpha(){
    std::array<unsigned char,width*height> out{};
    for(int y=-halfHeight;y<=halfHeight;++y)
        for(int x=-halfWidth;x<=halfWidth;++x)
            out[(y+halfHeight)*width+x+halfWidth]=alpha(sample(x,y));
    return out;
}
inline constexpr auto wallAlpha=makeAlpha();
}
#endif
