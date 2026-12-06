// Full-view HUD drawn into the existing transparent overlay. No world renderer changes.
#ifndef DOOM_MODERN_HUD_H
#define DOOM_MODERN_HUD_H
#include <string_view>
#include "../hud_screen_position.h"
#include "../equipment_hud_policy.h"
#include "../../linuxdoom-1.10/p_ammunition.h"
#include "../../linuxdoom-1.10/p_special_items.h"
extern "C" {
#include "../../linuxdoom-1.10/d_deh.h"
#include "../../linuxdoom-1.10/hu_stuff.h"
int ST_FaceIndex(void); int Arcade_MenuOpen(void); extern int arcade_active;
}
extern "C" { const unsigned char *ST_HelmetFace(int index); }
namespace doom3d {
inline const char *hudGlyph(char c){
    static constexpr char alphabet[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-/:.,%+!?'()[]=\"_*&#;<>\\@";
    static constexpr const char* glyphs[]={"111101101101111","010110010010111","111001111100111","111001111001111","101101111001001","111100111001111","111100111101111","111001010010010","111101111101111","111101111001111",
        "010101111101101","110101110101110","111100100100111","110101101101110","111100110100111","111100110100100","111100101101111","101101111101101","111010010010111","001001001101111","101101110101101","100100100100111","101111111101101","110101101101101","111101101101111","111101111100100","111101101111001","110101110101101","111100111001111","111010010010010","101101101101111","101101101101010","101101111111101","101101010101101","101101010010010","111001010100111","000000111000000","001001010100100","000010000010000","000000000000010","000000000010100","101001010100101","000010111010000",
        "010010010000010","110001010000010","010010000000000","010100100100010","010001001001010","110100100100110","011001001001011","000111000111000","101101000000000","000000000000111","101010111010101","010101010101011","101111101111101","000010000010100","001010100010001","100010001010100","100100010001001","111101111100111"};
    static_assert(sizeof(glyphs)/sizeof(*glyphs)==sizeof(alphabet)-1);
    const char *found=c?strchr(alphabet,c):nullptr;
    return found?glyphs[found-alphabet]:nullptr;
}
inline void classicPlasmaHud(unsigned *out) {
    if (settings.hudStyle || speedrunOnlyHud(settings) || viewheight>=SCREENHEIGHT || !p_fluid_plasma_hud || !worldPending || menuactive || automapactive || Arcade_MenuOpen()) return;
    fp_presentation_t plasma{};
    const auto &player=players[displayplayer];
    if (!P_FluidPlasmaPresentation(&player,&plasma)) return;
    const unsigned color=plasma.activeProfile==FP_ION?0xff81baff:0xfff38d4a;
    const bool charging=plasma.phase==FP_CHARGING || plasma.phase==FP_RELEASE_PENDING;
    const int width=40, x=6, y=192;
    auto pixel=[&](int xx,int yy,unsigned value) {
        if (xx>=0&&xx<SCREENWIDTH&&yy>=0&&yy<SCREENHEIGHT) out[yy*SCREENWIDTH+xx]=value;
    };
    char label[24];
    const char *profile=plasma.activeProfile==FP_ION?"ION":"THERMAL";
    if (charging) std::snprintf(label,sizeof(label),"%s %d",profile,plasma.cellCost);
    else std::snprintf(label,sizeof(label),"%s",profile);
    const int labelWidth=int(std::strlen(label))*4;
    const int left=x+(width-labelWidth)/2;
    for (int row=y-2;row<y+7;++row)
        for (int col=left-3;col<left+labelWidth+2;++col) pixel(col,row,0xd0141010u);
    for (int i=0;label[i];++i) if (const char *glyph=hudGlyph(label[i]))
        for (int row=0;row<5;++row) for (int col=0;col<3;++col)
            if (glyph[row*3+col]=='1') pixel(left+i*4+col,y+row,color);
    if (charging) {
        const int progress=width*plasma.age/plasma.maximumAge;
        const int limit=width*plasma.affordableMaximum/plasma.maximumAge;
        for (int i=0;i<width;++i) {
            const unsigned fill=i<progress?color:i<limit?0xff545765u:0xff23242bu;
            pixel(x+i,y-3,fill);pixel(x+i,y-2,fill);
        }
        if (limit>0) pixel(x+limit-1,y-4,0xfff2e8d9u);
    }
}
inline unsigned hudBackdrop(unsigned color,float percent){
    return (color&0x00ffffffu)|((unsigned)std::lround(std::clamp(percent,0.f,100.f)*2.55f)<<24);
}
inline std::array<int,3> hudMapCounts() {
    std::array<int,3> counts{};
    for(int i=0;i<MAXPLAYERS;++i)if(playeringame[i]) {
        counts[0]+=players[i].killcount;counts[1]+=players[i].secretcount;counts[2]+=players[i].itemcount;
    }
    return counts;
}
// Measure and place the ammunition panel in final HUD pixels, not in the
// source atlas. A 3x5 glyph never becomes smaller than one pixel per cell.
struct ModernAmmoLayout {
    int x,y,width,height,pad=2;
    int titleY,reserveY,maximumX,maximumY,detailY,barY,reserveSize;
    bool splitMaximum;
};
inline int modernAmmoTextWidth(std::string_view text,int size=1) {
    return text.empty()?0:(int(text.size())*4-1)*size;
}

struct HudCanvas {
    unsigned *pixels;

    void rect(int x,int y,int w,int h,unsigned color) const {
        for(int yy=std::max(0,y);yy<std::min(SCREENHEIGHT,y+h);++yy)
            for(int xx=std::max(0,x);xx<std::min(SCREENWIDTH,x+w);++xx)
                pixels[yy*SCREENWIDTH+xx]=color;
    }

    void text(std::string_view label,int x,int y,unsigned color) const {
        for(unsigned char c:label) {
            if(c!=' ') {
                const char *bits=hudGlyph(c>='a'&&c<='z'?char(c-'a'+'A'):char(c));
                if(!bits)bits=hudGlyph('?');
                for(int row=0;row<5;++row)for(int col=0;col<3;++col)
                    if(bits[row*3+col]=='1')rect(x+col,y+row,1,1,color);
            }
            x+=4;
        }
    }

    void centered(std::string_view label,int x,int y,unsigned color) const {
        text(label,x-modernAmmoTextWidth(label)/2,y,color);
    }

    void message(std::string_view label,int y,unsigned color,unsigned background,
                 size_t columns) const {
        while(!label.empty()) {
            size_t end=std::min(columns,label.size());
            if(end<label.size()) {
                const auto wordBreak=label.rfind(' ',end);
                if(wordBreak!=std::string_view::npos&&wordBreak>0&&label.size()-wordBreak-1<=columns)
                    end=wordBreak;
            }
            const auto line=label.substr(0,end);
            const int width=modernAmmoTextWidth(line);
            rect((SCREENWIDTH-width)/2-3,y-1,width+6,7,background);
            text(line,(SCREENWIDTH-width)/2,y,color);
            label.remove_prefix(end);
            while(!label.empty()&&label.front()==' ')label.remove_prefix(1);
            y+=7;
        }
    }
};

constexpr size_t visorPickupColumns=44;
constexpr int visorWarningY=24;
constexpr int visorCombatY=34;

inline void visorHeader(unsigned *out) {
    const HudCanvas hud{out};
    if(const char *message=HU_CurrentMessage())
        hud.message(message,2,0xffedf3f3u,0xd0141820u,visorPickupColumns);

    const auto &p=players[displayplayer];
    hazard_kind_t kind=HAZARD_NONE;
    bool hazard=false;
    if(p.mo&&p.mo->subsector&&p.mo->subsector->sector) {
        const auto *sector=p.mo->subsector->sector;
        hazard=P_HazardFloorContact(p.mo,sector)&&P_HazardSectorDamage(sector)>0;
        if(hazard)kind=P_HazardSectorInfo(sector).kind;
    }
    if(!hazard&&p.health>25)return;
    const char *warning="LOW HEALTH";
    if(hazard) {
        if(p.powers[pw_ironfeet])warning="HAZARD / SUIT";
        else if(kind==HAZARD_LAVA)warning="LAVA CONTACT";
        else if(kind==HAZARD_ACID)warning="TOXIC CONTACT";
        else warning="HAZARD FLOOR";
    }
    hud.message(warning,visorWarningY,hazard&&p.powers[pw_ironfeet]?0xffefdc94u:0xffff686du,0xd019151au,44);
}
inline ModernAmmoLayout modernAmmoLayout(float scale,int dock,
        const std::string &title,const std::string &reserve,const std::string &maximum,
        const std::string &detail,bool charging,bool melee=false) {
    constexpr int maxWidth=64,gap=2;
    ModernAmmoLayout l{}; l.pad=2;
    const int available=maxWidth-2*l.pad;
    l.reserveSize=melee?1:std::max(1,int(std::round(2*scale)));
    const int maxText=modernAmmoTextWidth(maximum);
    auto numberWidth=[&](){return modernAmmoTextWidth(reserve,l.reserveSize);};
    auto rowWidth=[&](){return numberWidth()+(maximum.empty()?0:gap+maxText);};
    if(rowWidth()>available)l.reserveSize=1;
    l.splitMaximum=!maximum.empty()&&rowWidth()>available;
    const int valuesWidth=l.splitMaximum?std::max(numberWidth(),maxText):rowWidth();
    const int keyWidth=2*int(std::round(18*scale))+std::max(1,int(std::round(14*scale)));
    l.width=std::min(maxWidth,std::max({int(std::round(60*scale)),
        2*l.pad+std::max({modernAmmoTextWidth(title),valuesWidth,
            modernAmmoTextWidth(detail),keyWidth})}));
    const int right=dock==1?242:312;
    l.x=right-l.width;
    int cursor=l.pad;
    l.titleY=cursor;cursor+=5+gap;
    l.reserveY=cursor;cursor+=5*l.reserveSize;
    if(l.splitMaximum){cursor+=gap;l.maximumY=cursor;l.maximumX=l.pad;cursor+=5;}
    else {l.maximumY=l.reserveY+5*(l.reserveSize-1);l.maximumX=l.pad+numberWidth()+gap;}
    l.detailY=-1;l.barY=-1;
    if(!detail.empty()){cursor+=gap;l.detailY=cursor;cursor+=5;}
    if(charging){cursor+=gap;l.barY=cursor;cursor+=2;}
    l.height=std::max(cursor+l.pad,int(std::round(31*scale)));
    // Top docking preserves space for both key rows and the fixed statistics.
    // Bottom docking grows upward instead of clipping the final text row.
    l.y=dock==2?int(std::round(38+24*scale)):195-l.height;
    return l;
}
// One live instrument layout for both clear-screen and physical visor modes.
// Coordinates are the existing 320x200 HUD atlas. Side groups are edge-docked
// by frame.cpp; the center group remains centered at every aspect ratio.
inline void modernHud(unsigned *out,bool unified,bool visor) {
    if(speedrunOnlyHud(settings)||!worldPending||menuactive||automapactive||Arcade_MenuOpen())return;
    const auto &p=players[displayplayer];
    const HudCanvas hud{out};
    const auto rect=[&](int x,int y,int w,int h,unsigned color){hud.rect(x,y,w,h,color);};
    const auto right=[&](std::string_view s,int x,int y,unsigned color){
        hud.text(s,x-modernAmmoTextWidth(s),y,color);
    };
    const unsigned white=0xffedf3f3u,cyan=0xff68e6e9u,muted=0xffa4b8bdu,red=0xffff686du;
    if(!unified){ // Preserve classic mode's existing corner map statistics.
        const auto counts=hudMapCounts();const int totals[]={totalkills,totalsecret,totalitems};
        const char *names[]={"KILLS","SECRETS","ITEMS"};
        rect(222,1,93,24,hudBackdrop(0x10141a,settings.hudBackgroundOpacity));
        for(int i=0;i<3;++i)right(std::string(names[i])+" "+std::to_string(counts[i])+"/"+std::to_string(totals[i]),312,4+i*7,totals[i]>0&&counts[i]>=totals[i]?0xff83edb0u:white);
        return;
    }
    const auto *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    enum class IconTone { Original, Bright, Silhouette };
    const auto color=[&](int index,IconTone tone) {
        if(tone==IconTone::Silhouette)return 0xffdbe5e6u;
        const auto *rgb=palette+3*index;
        const auto channel=[&](byte value) {
            const unsigned corrected=gammatable[usegamma][value];
            return tone==IconTone::Bright?corrected+(255-corrected)*2/7:corrected;
        };
        return 0xff000000u|channel(rgb[0])<<16|channel(rgb[1])<<8|channel(rgb[2]);
    };
    const auto art=[&](const char *name,int x,int y,int maxW,int maxH,
                       IconTone tone=IconTone::Original,bool alignRight=false,const Image *moduleImage=nullptr){
        int lump=moduleImage?-1:W_CheckNumForName((char*)name);if(!moduleImage&&lump<0)return false;
        const auto &img=moduleImage?*moduleImage:lumpImage(lump,false);if(img.width<=0||img.height<=0)return false;
        const float s=std::min(float(maxW)/img.width,float(maxH)/img.height);
        const int w=std::max(1,int(std::round(img.width*s))),h=std::max(1,int(std::round(img.height*s)));
        const int left=x+(alignRight?maxW-w:(maxW-w)/2),top=y+(maxH-h)/2;
        for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){
            const int sx=(2*xx+1)*img.width/(2*w),sy=(2*yy+1)*img.height/(2*h);
            const size_t at=(sy*img.width+sx)*2;if(at+1>=img.pixels.size()||!img.pixels[at+1])continue;
            rect(left+xx,top+yy,1,1,color(img.pixels[at],tone));
        }
        return true;
    };
    const auto patchArt=[&](const unsigned char *patch,int x,int y,int maxW,int maxH,IconTone tone=IconTone::Original){
        const int width=patch[0]|patch[1]<<8,height=patch[2]|patch[3]<<8;
        if(width<=0||height<=0)return;
        const float scale=std::min(float(maxW)/width,float(maxH)/height);
        const int w=std::max(1,int(std::round(width*scale))),h=std::max(1,int(std::round(height*scale)));
        const int left=x+(maxW-w)/2,top=y+(maxH-h)/2;
        for(int xx=0;xx<w;++xx) {
            const int sx=(2*xx+1)*width/(2*w);
            const auto *off=patch+8+sx*4;
            const auto *post=patch+(unsigned(off[0])|unsigned(off[1])<<8|unsigned(off[2])<<16|unsigned(off[3])<<24);
            for(;post[0]!=255;post+=post[1]+4)for(int yy=0;yy<h;++yy) {
                const int sy=(2*yy+1)*height/(2*h);
                if(sy>=post[0]&&sy<post[0]+post[1])
                    rect(left+xx,top+yy,1,1,color(post[3+sy-post[0]],tone));
            }
        }
    };
    if(!visor){const unsigned bg=hudBackdrop(0x10191e,settings.hudBackgroundOpacity);rect(1,177,75,23,bg);rect(136,185,66,15,bg);rect(245,177,74,23,bg);}
    const unsigned health=p.health<=25?red:cyan;
    // Live WAD face or optional helmet face, scaled to the approved corner.
    if(settings.hudFace){
        const int face=std::clamp(ST_FaceIndex(),0,41),pain=face/8,variant=face%8;char name[9];
        if(face==40)snprintf(name,sizeof(name),"STFGOD0");else if(face==41)snprintf(name,sizeof(name),"STFDEAD0");
        else if(variant<3)snprintf(name,sizeof(name),"STFST%d%d",pain,variant);
        else if(variant<5)snprintf(name,sizeof(name),variant==3?"STFTR%d0":"STFTL%d0",pain);
        else snprintf(name,sizeof(name),variant==5?"STFOUCH%d":variant==6?"STFEVL%d":"STFKILL%d",pain);
        const int x=visor?3:2,y=visor?178:183;
        const int width=visor?21:13,height=visor?20:15;
        if(const unsigned char *patch=ST_HelmetFace(face))patchArt(patch,x,y,width,height);
        else art(name,x,y,width,height);
    }
    if(visor) {
        constexpr unsigned green=0xff83edb0u,blue=0xff78b2f5u,orange=0xffffb15au;
        unsigned armorColor=white;
        if(p.armorpoints>0&&p.armortype!=0) {
            if(p.armortype==deh_blue_armor_class)armorColor=blue;
            else if(p.armortype==deh_green_armor_class)armorColor=green;
        }
        const unsigned healthColor=p.health<30?red:p.health<50?orange:p.health>100?blue:white;
        hud.text("AR "+std::to_string(std::max(0,p.armorpoints)),27,188,armorColor);
        hud.text("HP "+std::to_string(std::max(0,p.health)),27,194,healthColor);
    }else {
        constexpr int cx=26,cy=190;
        const float fill=std::clamp(p.health,0,100)/100.f;
        for(int y=-8;y<=8;++y)for(int x=-8;x<=8;++x){
            const float r=std::sqrt(float(x*x+y*y));if(r<6.5f||r>8.4f)continue;
            float turn=std::atan2(float(x),float(-y))/6.2831853f;if(turn<0)turn+=1;
            if(r<7.5f&&std::fmod(turn*12.f,1.f)>.83f)continue;
            rect(cx+x,cy+y,1,1,turn<fill?health:0xff34484du);
        }
        const int hp=std::clamp(p.health,0,999);
        hud.centered(std::to_string(hp)+(hp<100?"%":""),cx,cy-2,health);
        constexpr int armorX=36,armorY=194;
        hud.text("AR",armorX,armorY-6,muted);
        right(std::to_string(std::clamp(p.armorpoints,0,999)),armorX+22,armorY-6,white);
        rect(armorX,armorY,22,2,0xff314047u);
        rect(armorX,armorY,std::clamp(p.armorpoints,0,100)*22/100,2,cyan);
        if(p.armorpoints>100)rect(armorX,armorY+3,std::min(p.armorpoints-100,100)*22/100,1,cyan);
    }
    // Center: active powerups and keys are separate fixed slots, no fake inventory.
    const char *powers[]={"PINVA0","PSTRA0","PINSA0","SUITA0","PMAPA0","PVISA0"};
    const char *keys[]={"BKEYA0","YKEYA0","RKEYA0","BSKUA0","YSKUA0","RSKUA0"};
    if(visor) {
        int itemX=112;
        if(p.powers[pw_ironfeet]) {
            art("SUITA0",itemX,188,8,11,IconTone::Bright);
            itemX+=10;
        }
        for(int i=0;i<6;++i)if(i!=pw_ironfeet&&p.powers[i]) {
            art(powers[i],itemX,190,7,9,IconTone::Bright);
            itemX+=8;
        }
        int keyX=211;
        for(int k=NUMCARDS-1;k>=0;--k)if(p.cards[k]) {
            keyX-=8;
            if(!art(keys[k],keyX,190,6,8,IconTone::Bright)) {
                char name[9];snprintf(name,sizeof(name),"STKEYS%d",k);
                art(name,keyX,190,6,8,IconTone::Bright);
            }
        }
    }else {
        for(int i=0;i<6;++i)if(p.powers[i])art(powers[i],136+i*5,193,5,6);
        for(int k=0;k<NUMCARDS;++k)if(p.cards[k]) {
            char name[9];snprintf(name,sizeof(name),"STKEYS%d",k);
            art(name,171+k*5,193,5,6);
        }
    }
    if(P_SpecialEnabled()&&P_SpecialCount(&p,SPECIAL_PROTON)>0){
        const auto count=P_SpecialCount(&p,SPECIAL_PROTON);
        art("CELLA0",visor?91:119,visor?188:190,9,9,IconTone::Original);
        rect(visor?97:125,visor?191:193,2,1,0xffff4128u);
        hud.text(std::to_string(count),visor?102:130,visor?192:194,0xffff9855u);
    }
    // Weapon data from the live readyweapon; retain all fluid-ammunition telemetry.
    const char *weaponNames[]={"FIST","PISTOL","SHOTGUN","CHAINGUN","ROCKET","PLASMA","BFG9000","CHAINSAW","SUPER SG"};
    const char *visorWeaponNames[]={"FIST","PISTOL","SHOTGUN","CHAINGUN","ROCKET LAUNCHER","PLASMA RIFLE","BFG 9000","CHAINSAW","SUPER SHOTGUN"};
    const char *weaponArt[]={"PUNGA0","PISGA0","SHOTA0","MGUNA0","LAUNA0","PLASA0","BFUGA0","CSAWA0","SGN2A0"};
    const char *weaponViewArt[]={"PUNGA0","PISGA0","SHTGA0","CHGGA0","MISGA0","PLSGA0","BFGGA0","SAWGA0","SHT2A0"};
    const int w=int(p.readyweapon);const bool valid=w>=0&&w<NUMWEAPONS;
    const unsigned variant=P_WcfActive(&p);const auto*module=P_WcfDefinition(variant);
    const Image *moduleIcon=module?wcfImage(variant,module->pickup):nullptr;
    const int ammo=valid?weaponinfo[w].ammo:am_noammo;std::string title="MELEE",value="--";unsigned ac=white;
    if(ammo>=0&&ammo<NUMAMMO){const char *types[]={"BULLETS",visor?"BUCKSHOT":"SHELLS","CELLS","ROCKETS"};title=types[ammo];value=std::to_string(p.ammo[ammo])+"/"+std::to_string(p.maxammo[ammo]);}
    fa_hud_t ah{};fp_presentation_t ph{};bool charge=false;
    std::string alternate;
    if(P_FluidAmmoGetHud(&p,&ah)) {
        title=P_FluidAmmoName(ah.selected);
        value=std::to_string(ah.reserve)+"/"+std::to_string(ah.maximum);
        alternate="+"+std::to_string(ah.alternateReserve);
        if(!visor&&modernAmmoTextWidth(alternate+" "+value)<=52)value=alternate+" "+value;
        if(p_fluid_ammo_hud)ac=ah.selected==FA_BOLO?0xffb64158u:ah.selected==FA_HELLFIRE?0xffef7950u:ah.selected==FA_SLUG?0xff78b2f5u:white;
    }
    else if(p_fluid_plasma_hud&&P_FluidPlasmaPresentation(&p,&ph)){title=ph.activeProfile==FP_ION?"ION":"THERMAL";ac=ph.activeProfile==FP_ION?0xff81baffu:0xfff38d4au;charge=ph.phase==FP_CHARGING||ph.phase==FP_RELEASE_PENDING;}
    if(charge)title+=" "+std::to_string(ph.cellCost);
    const int nullCharge=P_WcfEnergyCharge(&p);
    if(variant==8){ac=0xffc68bf6u;title=nullCharge?"NULL "+std::to_string(nullCharge)+"%":"CELLS";}
    if(variant==7)ac=0xfff59b54u;
    if(visor) {
        constexpr int edge=316,iconY=178,iconW=44,iconH=9,nameY=188,counterY=194;
        if(valid) {
            if(!art(weaponArt[w],edge-iconW,iconY,iconW,iconH,IconTone::Bright,true,moduleIcon))
                art(weaponViewArt[w],edge-iconW,iconY,iconW,iconH,IconTone::Bright,true);
            const std::string_view name=module?module->name:visorWeaponNames[w];
            right(name,edge,nameY,white);
            if(ah.alternateReserve>0)
                right(alternate,edge-modernAmmoTextWidth(name)-6,nameY,muted);
        }
        const std::string counter=ammo==am_noammo?title:value+" "+title;
        right(counter,edge,counterY,ac);
        if(ah.selected==FA_BOLO&&p_bolo_artwork&&p_fluid_ammo_artwork){
            const int iconX=edge-modernAmmoTextWidth(counter)-12;
            if(iconX>=245)if(auto *icon=wcfImage(variant,"BOLOA0"))art("BOLOA0",iconX,counterY,10,5,IconTone::Original,false,icon);
        }
    }else {
        right(title,318,177,ac);right(value,318,183,white);
        if(ah.selected==FA_BOLO&&p_bolo_artwork&&p_fluid_ammo_artwork){
            const int iconX=318-modernAmmoTextWidth(title)-12;
            if(iconX>=245)if(auto *icon=wcfImage(variant,"BOLOA0"))art("BOLOA0",iconX,177,10,5,IconTone::Original,false,icon);
        }
        if(valid){art(weaponArt[w],278,189,39,5,IconTone::Silhouette,false,moduleIcon);right(variant==9?"SRSG":module?module->name:weaponNames[w],318,194,white);}
    }
    if(nullCharge){const int x=visor?266:267,y=visor?187:188;rect(x,y,50,1,0xff344047u);rect(x,y,nullCharge/2,1,ac);}
    if(charge&&ph.maximumAge>0) {
        const int x=visor?266:267,y=visor?187:188,w=50;
        const int limit=int(int64_t(w)*std::clamp(ph.affordableMaximum,0,ph.maximumAge)/ph.maximumAge);
        const int progress=int(int64_t(w)*std::clamp(ph.age,0,ph.maximumAge)/ph.maximumAge);
        rect(x,y,w,1,0xff344047u);rect(x,y,limit,1,0xff545765u);rect(x,y,progress,1,ac);
    }
}
// Geometry in the fixed HUD viewport: a movable row must never span the
// independently docked modern-HUD atlas sections in widescreen.
enum SpeedrunMetric {
    SpeedrunMapMetric,SpeedrunAttemptsMetric,SpeedrunDeathsMetric,SpeedrunStreakMetric,
    SpeedrunAttemptTimeMetric,SpeedrunRuntimeMetric,SpeedrunDealtMetric,SpeedrunTakenMetric,
    SpeedrunSecretsMetric,SpeedrunItemsMetric,SpeedrunHealthMetric,SpeedrunArmorMetric,
    SpeedrunAmmoMetric,SpeedrunKeysMetric,SpeedrunMetricCount
};
constexpr int SpeedrunPlayerStart=SpeedrunHealthMetric;

// Speedrun HUD 2.0: semantic colors, using the existing ARGB atlas.
constexpr unsigned speedrunNeutral=0xfff3e8deu;
constexpr unsigned speedrunGreen=0xff83edb0u;
constexpr unsigned speedrunBlue=0xff70b5ffu;
constexpr unsigned speedrunYellow=0xffffd75au;
constexpr unsigned speedrunRed=0xffff7766u;
constexpr unsigned speedrunOrange=0xffffb15au;
constexpr unsigned speedrunGray=0xff999999u;

inline unsigned speedrunTint(unsigned target,float intensity) {
    const float t=std::clamp(intensity,50.f,100.f)/100.f;
    unsigned result=0xff000000u;
    for(int shift=0;shift<=16;shift+=8) {
        const int a=int((speedrunNeutral>>shift)&255u);
        const int b=int((target>>shift)&255u);
        result|=unsigned(std::lround(a+(b-a)*t))<<shift;
    }
    return result;
}

inline unsigned speedrunMetricColor(int line,const player_t &p,
                                    bool secretsDone,bool itemsDone) {
    const int mode=settings.speedrunColorMode;
    if(line==SpeedrunMapMetric)return speedrunOrange;
    fa_hud_t ammoHud{};
    const bool fluidAmmo=line==SpeedrunAmmoMetric&&P_FluidAmmoGetHud(&p,&ammoHud);
    const bool blueSlug=fluidAmmo&&ammoHud.selected==FA_SLUG&&p_fluid_ammo_hud;
    const bool redHellfire=fluidAmmo&&ammoHud.selected==FA_HELLFIRE&&p_fluid_ammo_hud;
    const bool redBolo=fluidAmmo&&ammoHud.selected==FA_BOLO&&p_fluid_ammo_hud;
    if(redBolo&&mode!=2)return 0xffb64158u;
    if(redHellfire&&mode!=2)return 0xffef7950u;
    if(blueSlug&&mode!=2)return 0xff78b2f5u;
    fp_presentation_t plasma{};
    const bool plasmaAmmo=line==SpeedrunAmmoMetric&&p_fluid_plasma_hud&&P_FluidPlasmaPresentation(&p,&plasma);
    const unsigned plasmaColor=plasma.activeProfile==FP_ION?0xff81baffu:0xfff38d4au;
    if(plasmaAmmo&&mode!=2)return plasmaColor;
    // Preserve the original low-health warning in Classic mode.
    if(mode!=1&&mode!=2)return line==SpeedrunHealthMetric&&p.health<=25?speedrunRed:speedrunNeutral;
    const bool dynamic=mode==2;
    unsigned color=speedrunNeutral;
    switch(line) {
        case SpeedrunDeathsMetric: color=speedrunRed;break;
        case SpeedrunStreakMetric: color=0xffb78affu;break;
        case SpeedrunDealtMetric: color=speedrunGreen;break;
        case SpeedrunTakenMetric: color=speedrunRed;break;
        case SpeedrunSecretsMetric: if(dynamic&&secretsDone)color=speedrunGreen;break;
        case SpeedrunItemsMetric: if(dynamic&&itemsDone)color=speedrunGreen;break;
        case SpeedrunHealthMetric:
            color=!dynamic?speedrunRed:p.health<=25?0xffff5555u:
                  p.health<=50?speedrunOrange:p.health>100?0xff77dfffu:speedrunGreen;
            break;
        case SpeedrunArmorMetric:
            color=dynamic&&p.armorpoints<=0?speedrunGray:
                  p.armortype==2?speedrunBlue:speedrunGreen;
            break;
        case SpeedrunAmmoMetric: {
            const int weapon=p.readyweapon;
            const int ammo=weapon>=0&&weapon<NUMWEAPONS?weaponinfo[weapon].ammo:am_noammo;
            if(ammo<0||ammo>=NUMAMMO)break; // melee: neutral
            color=plasmaAmmo?plasmaColor:redBolo?0xffb64158u:redHellfire?0xffef7950u:blueSlug?0xff78b2f5u:speedrunYellow;
            if(dynamic) {
                // Nominal stock shot cost; HUD warning only, never gameplay logic.
                const int cost=plasmaAmmo&&plasma.phase==FP_CHARGING?std::max(1,plasma.cellCost):weapon==wp_bfg?40:(weapon==wp_supershotgun||P_WcfActive(&p)==9)&&!(fluidAmmo&&ammoHud.selected==FA_BOLO)?2:1;
                const int rounds=std::max(0,fluidAmmo?ammoHud.reserve:p.ammo[ammo]);
                const int capacity=std::max(0,fluidAmmo?ammoHud.maximum:p.maxammo[ammo]);
                if(rounds<cost||rounds<=cost*2)color=0xffff5555u;
                else if(rounds<=cost*5||(capacity>0&&rounds<=capacity/10))color=speedrunOrange;
            }
            break;
        }
    }
    return speedrunTint(color,settings.speedrunColorIntensity);
}

inline void speedrunFormatKeys(char *dest,const player_t &p,bool detailed) {
    const int cards[]={it_bluecard,it_yellowcard,it_redcard};
    const int skulls[]={it_blueskull,it_yellowskull,it_redskull};
    const char letters[]="BYR";
    char c[4]={},s[4]={},combined[4]={};
    for(int i=0;i<3;++i) {
        c[i]=p.cards[cards[i]]?letters[i]:'-';
        s[i]=p.cards[skulls[i]]?letters[i]:'-';
        combined[i]=(p.cards[cards[i]]||p.cards[skulls[i]])?letters[i]:'-';
    }
    if(detailed)std::snprintf(dest,48,"KEYS C:%s S:%s",c,s);
    else std::snprintf(dest,48,"KEYS %c %c %c",combined[0],combined[1],combined[2]);
}

inline unsigned speedrunKeyColor(char ch) {
    if(settings.speedrunColorMode!=1&&settings.speedrunColorMode!=2)return speedrunNeutral;
    unsigned color=speedrunNeutral;
    switch(ch) {
        case 'B':color=speedrunBlue;break;
        case 'Y':color=speedrunYellow;break;
        case 'R':color=speedrunRed;break;
        case '-':color=speedrunGray;break;
    }
    return speedrunTint(color,settings.speedrunColorIntensity);
}


struct SpeedrunPanel {
    struct Cell {int line,x,y;};Cell cells[SpeedrunMetricCount]{};int count=0,x=0,y=0,width=115,height=0;
};
template<std::size_t N>
inline SpeedrunPanel speedrunPanel(const char (&lines)[N][48],const int *visible,int first=0,int last=N){
    SpeedrunPanel out;int row=0,cursor=0,extent=0;
    const bool horizontal=settings.speedrunLayout==1;
    for(int i=first;i<last;++i)if(visible[i]){
        int width=std::min((int)std::strlen(lines[i]),horizontal?47:27)*4;
        if(!horizontal){extent=std::max(extent,width);out.cells[out.count++]={i,0,row++*8};continue;}
        if(cursor&&cursor+width>SCREENWIDTH-6){cursor=0;++row;}
        out.cells[out.count++]={i,cursor,row*8};extent=std::max(extent,cursor+width);cursor+=width+8;
    }
    if(!out.count)return out;
    out.width=std::clamp(extent+6,12,SCREENWIDTH);
    out.height=(horizontal?(out.count>1?row+1:1):row)*8+6;
    if(settings.speedrunLayout==2) {
        bool player=first==SpeedrunPlayerStart;
        int anchor=player?(settings.speedrunPlayerAnchor|1):(settings.speedrunAnchor&~1);
        auto position=hudScreenPosition(SCREENWIDTH,SCREENHEIGHT,SCREENWIDTH,out.width,out.height,anchor,
            player?settings.speedrunPlayerX:settings.speedrunX,player?settings.speedrunPlayerY:settings.speedrunY,
            settings.hudLayout==2,true);
        out.x=3+(int)std::lround(position.x);out.y=3+(int)std::lround(position.y);
        return out;
    }
    int x=(settings.speedrunAnchor&1)?SCREENWIDTH-out.width:8;
    int y=settings.speedrunAnchor>=2?158-out.height:settings.hudLayout==2?98:56;
    y=std::min(y,168-out.height);
    x+=(int)std::lround(settings.speedrunX*SCREENWIDTH/100.f);
    y+=(int)std::lround(settings.speedrunY*SCREENHEIGHT/100.f);
    out.x=std::clamp(x,3,SCREENWIDTH-out.width+3);
    out.y=std::clamp(y,3,SCREENHEIGHT-out.height+3);return out;
}
inline void combatWidgets(unsigned *out,bool fixed=false,bool localPanel=false,bool visor=false){
    const bool ammoNotices=fixed&&((P_FluidAmmoEnabled()&&p_fluid_ammo_notices)||
        (P_FluidPlasmaEnabled()&&p_fluid_plasma_hud));
    if((!settings.speedrunHUD&&!settings.combatMessages&&!ammoNotices)||!worldPending||
        menuactive||automapactive||Arcade_MenuOpen()||(fixed&&speedrunOnlyHud(settings)))return;
    const unsigned background=fixed?0xd0141010u:hudBackdrop(0x141010,settings.speedrunBackgroundOpacity);
    auto box=[&](int x,int y,int w,int h){if(!(background>>24))return;for(int yy=std::max(0,y);yy<std::min(SCREENHEIGHT,y+h);++yy)for(int xx=std::max(0,x);xx<std::min(SCREENWIDTH,x+w);++xx)out[yy*SCREENWIDTH+xx]=background;};
    auto text=[&](const char *value,int x,int y,unsigned color){for(int n=0;value[n]&&n<76;++n,x+=4)if(const char *bits=hudGlyph(value[n]))for(int row=0;row<5;++row)for(int col=0;col<3;++col)if(bits[row*3+col]=='1'&&x+col>=0&&x+col<SCREENWIDTH&&y+row>=0&&y+row<SCREENHEIGHT)out[(y+row)*SCREENWIDTH+x+col]=color;};
    if(settings.speedrunHUD&&!fixed){
        static combat_stats_t previous{};static bool valid=false;static char lines[SpeedrunMetricCount][48]{},compact[SpeedrunMetricCount][48]{};
        const auto &stats=*P_SessionStats();
        if(!valid||std::memcmp(&stats,&previous,sizeof(stats))){
            previous=stats;valid=true;
            std::snprintf(lines[SpeedrunAttemptsMetric],48,"ATTEMPTS %llu",(unsigned long long)stats.attempts);
            std::snprintf(lines[SpeedrunDeathsMetric],48,"DEATHS %llu",(unsigned long long)stats.deaths);
            std::snprintf(lines[SpeedrunStreakMetric],48,"KILLSTREAK %llu",(unsigned long long)stats.streak);
            auto timer=[](char *dest,const char *title,uint64_t t){std::snprintf(dest,48,"%s %02llu:%02llu:%02llu.%02llu",title,(unsigned long long)(t/126000),(unsigned long long)(t/2100%60),(unsigned long long)(t/35%60),(unsigned long long)(t%35*100/35));};
            timer(lines[SpeedrunAttemptTimeMetric],"ATTEMPT",stats.attemptTics);timer(lines[SpeedrunRuntimeMetric],"RUNTIME",stats.runtimeTics);
            std::snprintf(lines[SpeedrunDealtMetric],48,"DMG DEALT %llu",(unsigned long long)stats.dealt);
            std::snprintf(lines[SpeedrunTakenMetric],48,"DMG TAKEN %llu",(unsigned long long)stats.taken);
            std::snprintf(compact[SpeedrunAttemptsMetric],48,"ATT %llu",(unsigned long long)stats.attempts);
            std::snprintf(compact[SpeedrunDeathsMetric],48,"DTH %llu",(unsigned long long)stats.deaths);
            std::snprintf(compact[SpeedrunStreakMetric],48,"KS %llu",(unsigned long long)stats.streak);
            auto t=stats.attemptTics;
            if(t>=126000)timer(compact[SpeedrunAttemptTimeMetric],"TIME",t);
            else std::snprintf(compact[SpeedrunAttemptTimeMetric],48,"TIME %02llu:%02llu.%02llu",(unsigned long long)(t/2100),(unsigned long long)(t/35%60),(unsigned long long)(t%35*100/35));
            t=stats.runtimeTics;std::snprintf(compact[SpeedrunRuntimeMetric],48,"RUN %02llu:%02llu:%02llu",(unsigned long long)(t/126000),(unsigned long long)(t/2100%60),(unsigned long long)(t/35%60));
            std::snprintf(compact[SpeedrunDealtMetric],48,"DEALT %llu",(unsigned long long)stats.dealt);
            std::snprintf(compact[SpeedrunTakenMetric],48,"TAKEN %llu",(unsigned long long)stats.taken);
        }
        if(gamemode==commercial)std::snprintf(compact[SpeedrunMapMetric],48,"MAP%02d",gamemap);
        else std::snprintf(compact[SpeedrunMapMetric],48,"E%dM%d",gameepisode,gamemap);
        std::snprintf(lines[SpeedrunMapMetric],48,"SPEEDRUN - %s",compact[SpeedrunMapMetric]);
        bool secretsDone=false,itemsDone=false;
        if(settings.speedrunSecrets||settings.speedrunItems) {
            const auto counts=hudMapCounts();
            secretsDone=totalsecret>0&&counts[1]>=totalsecret;
            itemsDone=totalitems>0&&counts[2]>=totalitems;
            std::snprintf(lines[SpeedrunSecretsMetric],48,"SECRETS %d/%d",counts[1],totalsecret);
            std::snprintf(lines[SpeedrunItemsMetric],48,"ITEMS %d/%d",counts[2],totalitems);
            std::snprintf(compact[SpeedrunSecretsMetric],48,"SEC %d/%d",counts[1],totalsecret);
            std::snprintf(compact[SpeedrunItemsMetric],48,"ITM %d/%d",counts[2],totalitems);
        }
        const auto &p=players[displayplayer];
        if(settings.speedrunHealth) {
            std::snprintf(lines[SpeedrunHealthMetric],48,"HEALTH %d",std::max(0,p.health));
            std::snprintf(compact[SpeedrunHealthMetric],48,"HP %d",std::max(0,p.health));
        }
        if(settings.speedrunArmor) {
            std::snprintf(lines[SpeedrunArmorMetric],48,"ARMOR %d",std::max(0,p.armorpoints));
            std::snprintf(compact[SpeedrunArmorMetric],48,"AR %d",std::max(0,p.armorpoints));
        }
        if(settings.speedrunAmmo) {
            int ammo=p.readyweapon>=0&&p.readyweapon<NUMWEAPONS?weaponinfo[p.readyweapon].ammo:am_noammo;
            fa_hud_t ammoHud{};
            if(P_FluidAmmoGetHud(&p,&ammoHud))
                std::snprintf(lines[SpeedrunAmmoMetric],48,"%s %d/%d",P_FluidAmmoName(ammoHud.selected),ammoHud.reserve,ammoHud.maximum);
            else if(fp_presentation_t plasma{};p_fluid_plasma_hud&&P_FluidPlasmaPresentation(&p,&plasma)) {
                const char *name=plasma.activeProfile==FP_ION?"ION":"THERMAL";
                if(plasma.phase==FP_CHARGING)
                    std::snprintf(lines[SpeedrunAmmoMetric],48,"%s %d/%d %dC %d%%",name,p.ammo[am_cell],p.maxammo[am_cell],plasma.cellCost,plasma.chargePercent);
                else std::snprintf(lines[SpeedrunAmmoMetric],48,"%s %d/%d",name,p.ammo[am_cell],p.maxammo[am_cell]);
            }
            else if(ammo>=0&&ammo<NUMAMMO)std::snprintf(lines[SpeedrunAmmoMetric],48,"AMMO %d/%d",p.ammo[ammo],p.maxammo[ammo]);
            else std::snprintf(lines[SpeedrunAmmoMetric],48,"AMMO -");
            std::snprintf(compact[SpeedrunAmmoMetric],48,"%s",lines[SpeedrunAmmoMetric]);
        }
        if(settings.speedrunKeys) {
            speedrunFormatKeys(lines[SpeedrunKeysMetric],p,settings.speedrunKeyDisplay==1);
            std::snprintf(compact[SpeedrunKeysMetric],48,"%s",lines[SpeedrunKeysMetric]);
        }
        bool session=P_WeakpointActive();
        int visible[]={settings.speedrunMapName,session&&settings.speedrunAttempts,session&&settings.speedrunDeaths,
            session&&settings.speedrunStreak,session&&settings.speedrunAttemptTime,session&&settings.speedrunRuntime,
            session&&settings.speedrunDealt,session&&settings.speedrunTaken,settings.speedrunSecrets,settings.speedrunItems,
            settings.speedrunHealth,settings.speedrunArmor,settings.speedrunAmmo,settings.speedrunKeys};
        static_assert(sizeof(visible)/sizeof(visible[0])==SpeedrunMetricCount,"Speedrun visibility count");
        const auto &values=settings.speedrunLayout==1?compact:lines;
        int atlasX=0;
        auto draw=[&](int slot,int first,int last) {
            auto panel=speedrunPanel(values,visible,first,last);
            if(!panel.count)return;
            if(localPanel) {
                speedrunAtlasPanels[slot]={atlasX,panel.width,panel.height};
                panel.x=atlasX+3;panel.y=3;atlasX+=panel.width;
            }
            box(panel.x-3,panel.y-3,panel.width,panel.height);
            for(int i=0;i<panel.count;++i) {
                const auto &cell=panel.cells[i];
                char clipped[48];
                std::snprintf(clipped,sizeof(clipped),"%.*s",settings.speedrunLayout==1?47:27,values[cell.line]);
                const int x=panel.x+cell.x,y=panel.y+cell.y;
                const unsigned color=speedrunMetricColor(cell.line,p,secretsDone,itemsDone);
                if(settings.speedrunTextShadow)text(clipped,x+1,y+1,0xe0101010u);
                if(cell.line==SpeedrunKeysMetric) {
                    // The first five characters are the neutral "KEYS " prefix.
                    // Draw per-glyph only on this row; retain identical measurement.
                    for(int n=0;clipped[n];++n) {
                        const char glyph[]={clipped[n],0};
                        text(glyph,x+n*4,y,n<5?speedrunNeutral:speedrunKeyColor(clipped[n]));
                    }
                } else text(clipped,x,y,color);
            }
        };
        if(settings.speedrunLayout==2) {
            draw(0,0,SpeedrunPlayerStart);
            draw(1,SpeedrunPlayerStart,SpeedrunMetricCount);
        } else draw(0,0,SpeedrunMetricCount);
    }
    if(fixed&&(settings.combatMessages||ammoNotices)){
        combat_notice_t notices[3];int count=P_HudNotices(notices);
        int y=doom_equipment::stackStart(visor);
        for(int i=0;i<count;++i) {
            const std::string_view label=notices[i].text;
            constexpr size_t columns=76;
            HudCanvas{out}.message(label,y,notices[i].color,background,columns);
            y+=doom_equipment::noticeAdvance(label.size());
        }
    }
}

}
#endif
