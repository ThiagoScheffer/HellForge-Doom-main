// HELLFORGE radial selector: game-independent input and pixel layout.
#ifndef HELLFORGE_WEAPON_WHEEL_H
#define HELLFORGE_WEAPON_WHEEL_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace hellforge::wheel {
constexpr int width=320, height=200, count=9, centerX=160, centerY=100;
constexpr float pixelAspect=1.2f, outerRadius=88.f, hubRadius=35.f;
constexpr float maxCursor=76.f, deadzone=12.f, sensitivity=.35f;
constexpr double tau=6.283185307, halfPi=1.570796327;
constexpr bool validSlot(int slot) {return slot>=0 && slot<count;}
inline int sector(float x,float y) {
    // Top is slot zero; clockwise order is the native weapon enum order.
    const float angle=std::atan2(y*pixelAspect,x)+1.570796327f+3.141592654f/count;
    return int(std::floor(angle/(6.283185307f/count)+count))%count;
}
struct State {
    bool active=false;
    int selected=0;
    unsigned level=0;
    float x=0,y=0;
    void open(unsigned serial,int ready) {
        active=true; level=serial; selected=validSlot(ready)?ready:0; x=y=0;
    }
    void cancel() {active=false;}
    bool check(bool allowed,unsigned serial) {
        if(active&&(!allowed||level!=serial)) cancel();
        return active;
    }
    void move(float dx,float dy) {
        if(!active||!std::isfinite(dx)||!std::isfinite(dy))return;
        // Bound absurd input before arithmetic; SDL relative motion is much smaller.
        x+=std::clamp(dx,-1000000.f,1000000.f)*sensitivity;
        y+=std::clamp(dy,-1000000.f,1000000.f)*sensitivity;
        const float r=std::hypot(x,y*pixelAspect);
        if(r>maxCursor){x*=maxCursor/r;y*=maxCursor/r;}
        if(r>deadzone)selected=sector(x,y);
    }
    int release(bool confirm,bool allowed,unsigned serial,bool owned,int ready) {
        const int result=active&&confirm&&allowed&&level==serial&&owned&&validSlot(selected)&&selected!=ready?selected:-1;
        cancel(); return result;
    }
};
struct Point {int x,y;};
inline Point anchor(int slot) {
    const float a=float(slot*tau/count-halfPi);
    return {int(centerX+std::cos(a)*65),int(centerY+std::sin(a)*65/pixelAspect)};
}
// Static pixel grid: computed once, no floating-point geometry in the frame loop.
struct Cell {int8_t slot=-1; uint8_t kind=0;};
// kind 0 outside, 1 hub, 2 segment, 3 border, 4 divider.
using Grid=std::array<Cell,width*height>;
inline Grid makeGrid() {
    Grid g{};
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        const float dx=float(x-centerX),dy=float(y-centerY)*pixelAspect;
        const float r=std::hypot(dx,dy);
        auto &c=g[size_t(y)*width+x];
        if(r>outerRadius)continue;
        if(r<hubRadius-1){c.kind=1;continue;}
        c.slot=int8_t(sector(dx,float(y-centerY)));
        c.kind=(r>=outerRadius-2||r<hubRadius+1)?3:2;
    }
    for(int y=1;y<height-1;++y)for(int x=1;x<width-1;++x){
        auto &c=g[size_t(y)*width+x];if(c.kind!=2)continue;
        const auto &right=g[size_t(y)*width+x+1],&down=g[size_t(y+1)*width+x];
        if((right.slot>=0&&right.slot!=c.slot)||(down.slot>=0&&down.slot!=c.slot))c.kind=4;
    }
    return g;
}
inline const Grid &grid(){static const Grid g=makeGrid();return g;}
constexpr uint32_t fill=0xd51c1b1bu, hub=0xe6191717u, edge=0xff575455u, divider=0xff434143u;
constexpr uint32_t highlight=0xe0682523u, highlightEdge=0xffda4838u;
constexpr uint32_t locked=0xe0372828u, lockedEdge=0xff86504au;
inline uint32_t background(Cell c,int selected,bool available){
    if(c.kind==1)return hub;
    if(c.kind==0)return 0;
    const bool on=c.slot==selected;
    if(c.kind==3||c.kind==4)return on?(available?highlightEdge:lockedEdge):(c.kind==3?edge:divider);
    return on?(available?highlight:locked):fill;
}
inline uint32_t paletteColor(const uint8_t *palette,unsigned index,bool available){
    const auto *p=palette+3*index;const unsigned s=available?100:35;
    return 0xff000000u|((p[0]*s/100)<<16)|((p[1]*s/100)<<8)|(p[2]*s/100);
}
struct Art {int w=0,h=0;std::vector<uint8_t> pixels;};
// CPU-only Doom patch reader. Invalid/missing art fails locally; no GPU upload,
// no fatal engine error and no dependency on a bundled wheel icon sheet.
inline Art decodePatch(const uint8_t *data,size_t n){
    if(!data||n<8)return {};
    auto u16=[](const uint8_t*p){return unsigned(p[0])|(unsigned(p[1])<<8);};
    auto u32=[](const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
    const unsigned w=u16(data),h=u16(data+2);
    if(!w||!h||w>1024||h>1024||8+size_t(w)*4>n)return {};
    Art result{int(w),int(h),std::vector<uint8_t>(size_t(w)*h*2)};
    for(unsigned x=0;x<w;++x){
        size_t pos=u32(data+8+x*4);int previous=-1;
        if(pos<8+size_t(w)*4)return {};
        while(pos<n&&data[pos]!=255){
            if(n-pos<4||n-pos<4u+data[pos+1])return {};
            int top=data[pos];if(top<=previous)top+=previous;previous=top;
            // No visible pixels can follow a monotonically advancing post beyond h.
            if(top>int(h)+255)return {};
            for(unsigned y=0;y<data[pos+1];++y)if(top+int(y)<int(h)){
                size_t at=(size_t(top+y)*w+x)*2;result.pixels[at]=data[pos+3+y];result.pixels[at+1]=255;
            }
            pos+=4+data[pos+1];
        }
        if(pos>=n)return {};
    }
    return result;
}
// Crop transparent margins, preserve original aspect and sample nearest pixels.
// The callback receives only visible source texels within the requested box.
template<class Plot> bool icon(int w,int h,const uint8_t *pixels,size_t size,Point p,int maxW,int maxH,Plot plot,int slot=-1){
    if(!pixels||w<=0||h<=0||w>8192||h>8192||size<size_t(w)*h*2||maxW<=0||maxH<=0)return false;
    int l=w,r=-1,t=h,b=-1;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(pixels[(size_t(y)*w+x)*2+1]){
        l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);
    }
    if(r<l||b<t)return false;
    const int sw=r-l+1,sh=b-t+1;
    float scale=std::min(1.f,std::min(float(maxW)/sw,float(maxH)/sh));
    int dw=std::max(1,int(sw*scale)),dh=std::max(1,int(sh*scale));
    if(validSlot(slot)) {
        const auto &cells=grid();
        auto fits=[&](){
            const int left=p.x-dw/2,top=p.y-dh/2;
            if(left<0||top<0||left+dw>width||top+dh>height)return false;
            for(int y=top;y<top+dh;++y)for(int x=left;x<left+dw;++x){
                const auto c=cells[size_t(y)*width+x];if(c.slot!=slot||c.kind!=2)return false;
            }
            return true;
        };
        // Keep the entire sprite within its own sector, including near the hub.
        while(!fits()){
            if(dw==1&&dh==1)return false;
            scale*=.9f;dw=std::max(1,int(sw*scale));dh=std::max(1,int(sh*scale));
        }
    }
    for(int y=0;y<dh;++y)for(int x=0;x<dw;++x){
        const size_t at=(size_t(t+(2*y+1)*sh/(2*dh))*w+l+(2*x+1)*sw/(2*dw))*2;
        if(pixels[at+1])plot(p.x-dw/2+x,p.y-dh/2+y,pixels[at]);
    }
    return true;
}
}
#endif
