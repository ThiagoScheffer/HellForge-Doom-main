// HELLFORGE native weapon wheel adapter. Uses live game art and host selection.
#ifndef DOOM_WEAPON_WHEEL_H
#define DOOM_WEAPON_WHEEL_H
#include "../hellforge_weapon_wheel.h"
#include "modern_hud.h"
#include <string_view>
#include <utility>
namespace doom3d {
namespace hw=hellforge::wheel;
static_assert(NUMWEAPONS==hw::count&&SCREENWIDTH==hw::width&&SCREENHEIGHT==hw::height);
static hw::State wheelState;
static std::array<hw::Art,hw::count> wheelStockArt;
static bool wheelAllowed(){
    return worldPending&&gamestate==GS_LEVEL&&!menuactive&&!paused&&!demoplayback&&!demorecording&&(!netgame||lan_session)&&players[consoleplayer].health>0;
}
static bool wheelOwned(int slot){
    return hw::validSlot(slot)&&players[consoleplayer].weaponowned[slot]&&!(gamemode==shareware&&(slot==wp_plasma||slot==wp_bfg));
}
static constexpr const char *wheelNames[]={"FISTS","PISTOL","SHOTGUN","CHAINGUN","ROCKET","PLASMA","BFG","SAW","SSG"};
static constexpr const char *wheelPickups[]={"PUNGA0","PISGA0","SHOTA0","MGUNA0","LAUNA0","PLASA0","BFUGA0","CSAWA0","SGN2A0"};
static constexpr const char *wheelViews[]={"PUNGA0","PISGA0","SHTGA0","CHGGA0","MISGA0","PLSGA0","BFGGA0","SAWGA0","SHT2A0"};
static void wheelLoadStockArt(){
    for(int slot=0;slot<hw::count;++slot){
        wheelStockArt[slot]={};
        for(const char *name:{wheelPickups[slot],wheelViews[slot]}){
            const int lump=W_CheckNumForName((char*)name);if(lump<0)continue;
            const int size=W_LumpLength(lump);if(size<8)continue;
            auto art=hw::decodePatch((const byte*)W_CacheLumpNum(lump,PU_CACHE),size);
            if(art.w){wheelStockArt[slot]=std::move(art);break;}
        }
    }
}
static void wheelDraw(std::vector<unsigned>& out){
    if(!wheelState.active)return;
    if(!wheelState.check(wheelAllowed(),r_levelserial)||out.size()<hw::width*hw::height)return;
    const auto &player=players[consoleplayer];
    const int selected=wheelState.selected;
    const bool available=wheelOwned(selected);
    const auto &grid=hw::grid();
    for(size_t i=0;i<grid.size();++i)if(grid[i].kind)out[i]=hw::background(grid[i],selected,available);
    const HudCanvas hud{out.data()};
    const int palLump=W_CheckNumForName((char*)"PLAYPAL");
    const byte *pal=palLump>=0&&W_LumpLength(palLump)>=768?(const byte*)W_CacheLumpNum(palLump,PU_CACHE):nullptr;
    for(int slot=0;slot<hw::count;++slot){
        const auto p=hw::anchor(slot);const bool owned=wheelOwned(slot);
        const unsigned variant=P_WcfHostVariant(&player,slot);
        const auto *module=P_WcfDefinition(variant);
        const Image *image=module?wcfImage(variant,module->pickup):nullptr;
        auto plot=[&](int x,int y,unsigned index){
            if(x>=0&&x<hw::width&&y>=0&&y<hw::height&&grid[size_t(y)*hw::width+x].slot==slot)
                out[size_t(y)*hw::width+x]=hw::paletteColor(pal,index,owned);
        };
        const hw::Point iconCenter{p.x,p.y-4};
        bool painted=false;
        if(pal&&image)painted=hw::icon(image->width,image->height,image->pixels.data(),image->pixels.size(),iconCenter,40,22,plot,slot);
        if(pal&&!painted){const auto &art=wheelStockArt[slot];hw::icon(art.w,art.h,art.pixels.data(),art.pixels.size(),iconCenter,40,22,plot,slot);}
        std::string_view label=module?(module->wheelLabel?module->wheelLabel:module->name):wheelNames[slot];
        // Labels stay compact; the full module name appears in the central hub.
        label=label.substr(0,10);
        hud.centered(label,p.x,p.y+8,owned?0xffeee8dfu:0xff777272u);
    }
    const auto *module=P_WcfDefinition(P_WcfHostVariant(&player,selected));
    std::string_view name=available?(module?module->name:wheelNames[selected]):"UNAVAILABLE";
    // Original, tiny HELLFORGE H mark, no external emblem assets.
    hud.rect(156,82,2,8,0xffa7382cu);hud.rect(162,82,2,8,0xffa7382cu);hud.rect(158,85,4,2,0xffa7382cu);
    if(name.size()>15){
        size_t split=name.rfind(' ',15);if(split==std::string_view::npos||split==0)split=15;
        hud.centered(name.substr(0,split),160,94,0xffeee8dfu);
        name.remove_prefix(split);while(!name.empty()&&name.front()==' ')name.remove_prefix(1);
        hud.centered(name.substr(0,15),160,101,0xffeee8dfu);
    }else hud.centered(name,160,96,0xffeee8dfu);
    hud.centered("RELEASE Q",160,112,0xffb9aaa0u);
    hud.rect(int(160+wheelState.x)-1,int(100+wheelState.y)-1,3,3,0xffffbd78u);
}
}
#endif
