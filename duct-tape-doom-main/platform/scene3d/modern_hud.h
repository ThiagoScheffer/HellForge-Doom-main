// Full-view HUD drawn into the existing transparent overlay. No world renderer changes.
#ifndef DOOM_MODERN_HUD_H
#define DOOM_MODERN_HUD_H
#include "../hud_screen_position.h"
#include "../../linuxdoom-1.10/p_ammunition.h"
extern "C" { int ST_FaceIndex(void); int Arcade_MenuOpen(void); extern int arcade_active; }
extern "C" { const unsigned char *ST_HelmetFace(int index); }
namespace doom3d {
inline const char *hudGlyph(char c){
    static constexpr const char* alphabet="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-/:.,%+";
    static constexpr const char* glyphs[]={"111101101101111","010110010010111","111001111100111","111001111001111","101101111001001","111100111001111","111100111101111","111001010010010","111101111101111","111101111001111",
        "010101111101101","110101110101110","111100100100111","110101101101110","111100110100111","111100110100100","111100101101111","101101111101101","111010010010111","001001001101111","101101110101101","100100100100111","101111111101101","110101101101101","111101101101111","111101111100100","111101101111001","110101110101101","111100111001111","111010010010010","101101101101111","101101101101010","101101111111101","101101010101101","101101010010010","111001010100111","000000111000000","001001010100100","000010000010000","000000000000010","000000000010100","101001010100101","000010111010000"};
    const char *found=strchr(alphabet,c);return found?glyphs[found-alphabet]:nullptr;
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
inline int modernAmmoTextWidth(const std::string &text,int size=1) {
    return text.empty()?0:(int(text.size())*4-1)*size;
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
    auto rect=[&](int x,int y,int w,int h,unsigned color){
        for(int yy=std::max(0,y);yy<std::min(SCREENHEIGHT,y+h);++yy)
            for(int xx=std::max(0,x);xx<std::min(SCREENWIDTH,x+w);++xx)out[yy*SCREENWIDTH+xx]=color;
    };
    auto text=[&](const std::string &s,int x,int y,unsigned color){
        for(char c:s){if(const char *bits=hudGlyph(c))for(int r=0;r<5;++r)for(int k=0;k<3;++k)
            if(bits[r*3+k]=='1')rect(x+k,y+r,1,1,color);x+=4;}
    };
    auto centered=[&](const std::string &s,int x,int y,unsigned color){text(s,x-modernAmmoTextWidth(s)/2,y,color);};
    auto right=[&](const std::string &s,int x,int y,unsigned color){text(s,x-modernAmmoTextWidth(s),y,color);};
    const unsigned white=0xffedf3f3u,cyan=0xff68e6e9u,muted=0xffa4b8bdu,red=0xffff686du;
    if(!unified){ // Preserve classic mode's existing corner map statistics.
        const auto counts=hudMapCounts();const int totals[]={totalkills,totalsecret,totalitems};
        const char *names[]={"KILLS","SECRETS","ITEMS"};
        rect(222,1,93,24,hudBackdrop(0x10141a,settings.hudBackgroundOpacity));
        for(int i=0;i<3;++i)right(std::string(names[i])+" "+std::to_string(counts[i])+"/"+std::to_string(totals[i]),312,4+i*7,totals[i]>0&&counts[i]>=totals[i]?0xff83edb0u:white);
        return;
    }
    auto art=[&](const char *name,int x,int y,int maxW,int maxH,bool silhouette=false){
        int lump=W_CheckNumForName((char*)name);if(lump<0)return;
        const auto &img=lumpImage(lump,false);if(img.width<=0||img.height<=0)return;
        const byte *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
        const float s=std::min(float(maxW)/img.width,float(maxH)/img.height);
        const int w=std::max(1,int(img.width*s)),h=std::max(1,int(img.height*s));
        for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){
            const int sx=std::min(img.width-1,int(xx/s)),sy=std::min(img.height-1,int(yy/s));
            const size_t at=(sy*img.width+sx)*2;if(at+1>=img.pixels.size()||!img.pixels[at+1])continue;
            const byte *rgb=pal+3*img.pixels[at];unsigned c=silhouette?0xffdbe5e6u:(0xff000000u|unsigned(gammatable[usegamma][rgb[0]])<<16|unsigned(gammatable[usegamma][rgb[1]])<<8|gammatable[usegamma][rgb[2]]);
            rect(x+(maxW-w)/2+xx,y+(maxH-h)/2+yy,1,1,c);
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
        if(const unsigned char *patch=ST_HelmetFace(face)){
            const int w=patch[0]|patch[1]<<8,h=patch[2]|patch[3]<<8;
            const byte *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
            if(w>0&&h>0)for(int xx=0;xx<13;++xx){const auto *off=patch+8+(xx*w/13)*4;
                const auto *post=patch+(unsigned(off[0])|unsigned(off[1])<<8|unsigned(off[2])<<16|unsigned(off[3])<<24);
                while(post[0]!=255){for(int yy=0;yy<15;++yy){int sy=yy*h/15;if(sy<post[0]||sy>=post[0]+post[1])continue;
                    const byte *rgb=pal+post[3+sy-post[0]]*3;rect(2+xx,183+yy,1,1,0xff000000u|unsigned(gammatable[usegamma][rgb[0]])<<16|unsigned(gammatable[usegamma][rgb[1]])<<8|gammatable[usegamma][rgb[2]]);}post+=post[1]+4;}
            }
        }else art(name,2,183,13,15);
    }
    // Circular health instrument: percentage is explicit, ring saturates at 100.
    const int cx=26,cy=190;
    for(int y=-8;y<=8;++y)for(int x=-8;x<=8;++x){
        const float r=std::sqrt(float(x*x+y*y));if(r<6.5f||r>8.4f)continue;
        float turn=std::atan2(float(x),float(-y))/6.2831853f;if(turn<0)turn+=1;
        if(r<7.5f&&std::fmod(turn*12.f,1.f)>.83f)continue;
        rect(cx+x,cy+y,1,1,turn<std::clamp(p.health,0,100)/100.f?health:0xff34484du);
    }
    centered(std::to_string(std::clamp(p.health,0,999))+(p.health<100?"%":""),cx,188,health);
    text("AR",36,188,muted);rect(36,194,22,2,0xff314047u);
    rect(36,194,std::clamp(p.armorpoints,0,100)*22/100,2,cyan);
    if(p.armorpoints>100)rect(36,197,std::min(p.armorpoints-100,100)*22/100,1,cyan);
    // Numeric armor remains readable even above 100.
    right(std::to_string(std::clamp(p.armorpoints,0,999)),58,188,white);
    // Center: active powerups and keys are separate fixed slots, no fake inventory.
    const char *powers[]={"PINVA0","PSTRA0","PINSA0","SUITA0","PMAPA0","PVISA0"};
    for(int i=0;i<6;++i)if(p.powers[i])art(powers[i],136+i*5,193,5,6);
    for(int k=0;k<NUMCARDS;++k)if(p.cards[k]){char name[9];snprintf(name,sizeof(name),"STKEYS%d",k);art(name,171+k*5,193,5,6);}
    // Weapon data from the live readyweapon; retain all fluid-ammunition telemetry.
    const char *weaponNames[]={"FIST","PISTOL","SHOTGUN","CHAINGUN","ROCKET","PLASMA","BFG9000","CHAINSAW","SUPER SG"};
    const char *weaponArt[]={"PUNGA0","PISGA0","SHOTA0","MGUNA0","LAUNA0","PLASA0","BFUGA0","CSAWA0","SGN2A0"};
    const int w=int(p.readyweapon);const bool valid=w>=0&&w<NUMWEAPONS;
    const int ammo=valid?weaponinfo[w].ammo:am_noammo;std::string title="MELEE",value="--";unsigned ac=white;
    if(ammo>=0&&ammo<NUMAMMO){const char *types[]={"BULLETS","SHELLS","CELLS","ROCKETS"};title=types[ammo];value=std::to_string(p.ammo[ammo])+"/"+std::to_string(p.maxammo[ammo]);}
    fa_hud_t ah{};fp_presentation_t ph{};bool charge=false;
    if(P_FluidAmmoGetHud(&p,&ah)){title=ah.selected==FA_HELLFIRE?"HELLFIRE":ah.selected==FA_SLUG?"SLUG":"BUCKSHOT";value=std::to_string(ah.reserve)+"/"+std::to_string(ah.maximum);const auto alternate="+"+std::to_string(ah.alternateReserve);if(modernAmmoTextWidth(alternate+" "+value)<=52)value=alternate+" "+value;if(p_fluid_ammo_hud)ac=ah.selected==FA_HELLFIRE?0xffef7950u:ah.selected==FA_SLUG?0xff78b2f5u:white;}
    else if(p_fluid_plasma_hud&&P_FluidPlasmaPresentation(&p,&ph)){title=ph.activeProfile==FP_ION?"ION":"THERMAL";ac=ph.activeProfile==FP_ION?0xff81baffu:0xfff38d4au;charge=ph.phase==FP_CHARGING||ph.phase==FP_RELEASE_PENDING;}
    if(charge)title+=" "+std::to_string(ph.cellCost);
    right(title,318,177,ac);right(value,318,183,white);
    if(valid){art(weaponArt[w],278,189,39,5,true);right(weaponNames[w],318,194,white);}
    if(charge&&ph.maximumAge>0){rect(267,188,50,1,0xff344047u);const int limit=int(int64_t(50)*std::clamp(ph.affordableMaximum,0,ph.maximumAge)/ph.maximumAge);rect(267,188,limit,1,0xff545765u);rect(267,188,int(int64_t(50)*std::clamp(ph.age,0,ph.maximumAge)/ph.maximumAge),1,ac);}
    // No fabricated cold or radiation systems: report actual hazardous floor contact.
    bool hazard=false;hazard_kind_t kind=HAZARD_NONE;
    if(p.mo&&p.mo->subsector&&p.mo->subsector->sector){const auto *s=p.mo->subsector->sector;
        hazard=P_HazardFloorContact(p.mo,s)&&P_HazardSectorDamage(s)>0;
        if(hazard)kind=P_HazardSectorInfo(s).kind;}
    if(visor&&(hazard||p.health<=25)){
        std::string warning=hazard?(kind==HAZARD_LAVA?"LAVA CONTACT":kind==HAZARD_ACID?"TOXIC CONTACT":"HAZARD FLOOR"):"LOW HEALTH";
        if(hazard&&p.powers[pw_ironfeet])warning="HAZARD / SUIT";
        // Leave the top-center dock clear when there is no warning.
        const int ww=modernAmmoTextWidth(warning)+8;rect(160-ww/2,22,ww,9,0xb019151au);centered(warning,160,24,red);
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
            color=plasmaAmmo?plasmaColor:redHellfire?0xffef7950u:blueSlug?0xff78b2f5u:speedrunYellow;
            if(dynamic) {
                // Nominal stock shot cost; HUD warning only, never gameplay logic.
                const int cost=plasmaAmmo&&plasma.phase==FP_CHARGING?std::max(1,plasma.cellCost):weapon==wp_bfg?40:weapon==wp_supershotgun?2:1;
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
inline void combatWidgets(unsigned *out,bool fixed=false,bool localPanel=false){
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
                std::snprintf(lines[SpeedrunAmmoMetric],48,"%s %d/%d",ammoHud.selected==FA_HELLFIRE?"HELLFIRE":ammoHud.selected==FA_SLUG?"SLUG":"BUCKSHOT",ammoHud.reserve,ammoHud.maximum);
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
    if(fixed&&(settings.combatMessages||ammoNotices)){combat_notice_t notices[3];int count=P_HudNotices(notices);
        for(int i=0;i<count;++i){char value[61];std::snprintf(value,sizeof(value),"%s",notices[i].text);int width=(int)std::strlen(value)*4,x=(SCREENWIDTH-width)/2,y=28+i*8;box(x-2,y-1,width+3,7);text(value,x,y,notices[i].color);}
    }
}

}
#endif
