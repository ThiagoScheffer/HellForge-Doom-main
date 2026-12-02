#ifndef DOOM_ADAPTIVE_UAC_ART_H
#define DOOM_ADAPTIVE_UAC_ART_H
#include "emissive.h"
#include <cstddef>
#include <cstdint>

// UAC Ultra artwork confirmed by the developer. Exact composed indexed
// artwork + dimensions, not a general rule for numeric flat or door names.
// Actual emitted RGB still comes from the active PLAYPAL in upload().
namespace doom_adaptive_uac {
struct Fixture { const char *name; int w,h; uint64_t hash; doom_adaptive_kind kind; };
inline constexpr Fixture fixtures[]={
    {"UACLITE1",64,128,0xa8dffd8e99507325ull,DOOM_ADAPTIVE_FIXTURE},
    {"UACLITE2",64,128,0xdd5e258ad58bb325ull,DOOM_ADAPTIVE_FIXTURE},
    {"007F",64,64,0xc90e03b23737150aull,DOOM_ADAPTIVE_FLAT},
    {"008F",64,64,0x6e7dbbc97aa7f325ull,DOOM_ADAPTIVE_FLAT},
    {"010F",64,64,0x6765bcd0ddfa9325ull,DOOM_ADAPTIVE_FLAT},
    {"011F",64,64,0xe02588339f616b25ull,DOOM_ADAPTIVE_FLAT},
    {"UACDOOR1",128,128,0x4eed85ac144ae18dull,DOOM_ADAPTIVE_DOOR},
    {"UACDOOR2",128,128,0x2eb1f4503fe33b57ull,DOOM_ADAPTIVE_DOOR},
    {"UACDOOR3",128,128,0xd559320a47e42090ull,DOOM_ADAPTIVE_DOOR},
    {"UACDOOR4",128,128,0x0c20d74aa2f856c2ull,DOOM_ADAPTIVE_DOOR}
};
inline uint8_t doorPixel(int variant,int x,int y,uint8_t index) {
    // Two recessed white lamps common to all four doors. Only their cores,
    // not the painted pools of light on the door beneath them.
    if(((x>=16&&x<30)||(x>=98&&x<112))&&y>=35&&y<=36&&index>=88&&index<=103)
        return index<=94?255:160;
    // Only the four actual coloured strips per side, never the UAC logo,
    // caution stripes or the surrounding painted metal.
    if(variant<2||y<77||y>95||(y-77)%6||x<4||x>123)return 0;
    if(variant==2)return index==39?255:index==178?220:index==184?160:0;
    if(variant==3)return index==231?255:index==160?220:index==164?160:0;
    if(variant==4)return index==198?255:index==203?200:index==206?160:0;
    return 0;
}
inline uint8_t panelPixel(size_t id,uint8_t i) {
    switch(id) {
    case 0: return i==227?255:i==162?180:i==165?96:0;
    case 1: return i==208?255:i==85?200:i==98?80:0;
    case 2: return i>=80&&i<=95?255:i>=96&&i<=102?112:0;
    case 3: return i==85?255:i==98?96:0;
    case 4: return i==112?255:i==116?180:i==123?64:0;
    case 5: return i==37?255:i==171?180:i==173?112:0;
    default:return 0;
    }
}
// Returns NONE without writing the mask on mismatch. Caller preserves all
// established classifications and explicit overrides before calling this.
inline doom_adaptive_kind mask(const char *name,bool flat,int w,int h,
                               const uint8_t *pixels,uint8_t *out) {
    if(!name||!pixels||!out)return DOOM_ADAPTIVE_NONE;
    for(size_t id=0;id<sizeof(fixtures)/sizeof(fixtures[0]);++id) {
        const auto &f=fixtures[id];
        if(flat!=(f.kind==DOOM_ADAPTIVE_FLAT)||w!=f.w||h!=f.h||strcmp(name,f.name))continue;
        uint64_t hash=14695981039346656037ull;
        for(size_t i=0;i<size_t(w)*h*2;++i)hash=(hash^pixels[i])*1099511628211ull;
        if(hash!=f.hash)return DOOM_ADAPTIVE_NONE;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
            const size_t p=size_t(y)*w+x;
            out[p]=!pixels[2*p+1]?0:f.kind==DOOM_ADAPTIVE_DOOR?
                doorPixel(int(id)-5,x,y,pixels[2*p]):panelPixel(id,pixels[2*p]);
        }
        return f.kind;
    }
    return DOOM_ADAPTIVE_NONE;
}
}
#endif
