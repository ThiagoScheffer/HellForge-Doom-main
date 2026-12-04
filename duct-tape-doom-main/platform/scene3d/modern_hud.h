// Full-view HUD drawn into the existing transparent overlay. No world renderer changes.
#ifndef DOOM_MODERN_HUD_H
#define DOOM_MODERN_HUD_H
#include "../hud_screen_position.h"
#include "../../linuxdoom-1.10/p_ammunition.h"
extern "C" { int ST_FaceIndex(void); int Arcade_MenuOpen(void); extern int arcade_active; }
extern "C" { const unsigned char *ST_HelmetFace(int index); }
namespace doom3d {
inline const char *hudGlyph(char c){
    static constexpr const char* alphabet="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-/:.,";
    static constexpr const char* glyphs[]={"111101101101111","010110010010111","111001111100111","111001111001111","101101111001001","111100111001111","111100111101111","111001010010010","111101111101111","111101111001111",
        "010101111101101","110101110101110","111100100100111","110101101101110","111100110100111","111100110100100","111100101101111","101101111101101","111010010010111","001001001101111","101101110101101","100100100100111","101111111101101","110101101101101","111101101101111","111101111100100","111101101111001","110101110101101","111100111001111","111010010010010","101101101101111","101101101101010","101101111111101","101101010101101","101101010010010","111001010100111","000000111000000","001001010100100","000010000010000","000000000000010","000000000010100"};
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
inline void modernHud(unsigned *out) {
    if(speedrunOnlyHud(settings)||!worldPending||menuactive||automapactive||Arcade_MenuOpen())return;
    std::vector<unsigned> hud(SCREENWIDTH*SCREENHEIGHT,0);
    const auto& p=players[displayplayer];
    auto rect=[&](int x,int y,int w,int h,unsigned color){
        for(int yy=std::max(0,y);yy<std::min(SCREENHEIGHT,y+h);++yy)
            for(int xx=std::max(0,x);xx<std::min(SCREENWIDTH,x+w);++xx)hud[yy*SCREENWIDTH+xx]=color;
    };
    // Compact, neutral 3x5 lettering; values use twice the label size.
    struct Label {std::string value;int x,y,size;unsigned color;bool fixed=false;};
    std::vector<Label> labels;
    auto text=[&](const std::string& value,int x,int y,int size,unsigned color){labels.push_back({value,x,y,size,color});};
    auto artTo=[&](auto &&paint,const char* name,int x,int y,int maxW,int maxH){
        int lump=W_CheckNumForName((char*)name);if(lump<0)return;
        const auto& img=lumpImage(lump,false);if(img.width<=0||img.height<=0)return;
        const byte* palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
        float scale=std::min(float(maxW)/img.width,float(maxH)/img.height);
        int w=std::max(1,int(img.width*scale)),h=std::max(1,int(img.height*scale));
        for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){int sx=std::min(img.width-1,int(xx/scale)),sy=std::min(img.height-1,int(yy/scale));size_t at=(sy*img.width+sx)*2;
            if(at+1<img.pixels.size()&&img.pixels[at+1]){const byte* rgb=palette+img.pixels[at]*3;paint(x+xx,y+yy,1,1,(unsigned(img.pixels[at+1])<<24)|(unsigned(gammatable[usegamma][rgb[0]])<<16)|(unsigned(gammatable[usegamma][rgb[1]])<<8)|gammatable[usegamma][rgb[2]]);}}
    };
    auto art=[&](const char* name,int x,int y,int w,int h){artTo(rect,name,x,y,w,h);};
    const bool tactical=settings.hudStyle==2;
    const unsigned white=0xffedf3f3,muted=0xff9aafb7,red=p.health<=25?0xffff5d4c:0xffeead72,blue=0xff6ed6dc,back=hudBackdrop(0x142028,settings.hudBackgroundOpacity);
    int hx=12,ax=tactical?76:88;
    if(settings.hudFace==1){hx=52;ax=tactical?100:98;}
    rect(hx-4,164,tactical?42:40,31,back);rect(ax-4,164,40,31,back);
    text("HEALTH",hx,167,1,muted);text(std::to_string(std::max(0,p.health)),hx,176,2,red);
    text("ARMOR",ax,167,1,muted);text(std::to_string(std::max(0,p.armorpoints)),ax,176,2,blue);
    auto bar=[&](int x,int value,unsigned color){rect(x,190,32,2,hudBackdrop(0x344650,settings.hudBackgroundOpacity));rect(x,190,std::clamp(value,0,100)*32/100,2,color);if(value>100)rect(x,193,std::min(value-100,100)*32/100,1,color);};
    bar(hx,p.health,red);bar(ax,p.armorpoints,blue);
    const int ammo=p.readyweapon>=0&&p.readyweapon<NUMWEAPONS?weaponinfo[p.readyweapon].ammo:am_noammo;
    fa_hud_t ammoHud{};
    fp_presentation_t plasma{};
    std::string ammoTitle="AMMO",ammoReserve,ammoMaximum,ammoDetail;
    unsigned ammoColor=white,titleColor=muted,detailColor=muted;
    bool charging=false,melee=false;
    if(P_FluidAmmoGetHud(&p,&ammoHud)){
        const bool slug=ammoHud.selected==FA_SLUG;
        const bool hellfire=ammoHud.selected==FA_HELLFIRE;
        ammoColor=titleColor=p_fluid_ammo_hud?(hellfire?0xffef7950u:slug?0xff78b2f5u:white):white;
        ammoTitle=hellfire?"HELLFIRE":slug?"SLUG":"BUCKSHOT";
        ammoReserve=std::to_string(ammoHud.reserve);
        ammoMaximum="/"+std::to_string(ammoHud.maximum);
        if(tactical)ammoDetail=std::string(ammoHud.selected!=FA_BUCKSHOT?"BUCK ":p.readyweapon==wp_supershotgun?"HELL ":"SLUG ")+std::to_string(ammoHud.alternateReserve);
    }else if(p_fluid_plasma_hud&&P_FluidPlasmaPresentation(&p,&plasma)){
        ammoColor=titleColor=plasma.activeProfile==FP_ION?0xff81baffu:0xfff38d4au;
        ammoTitle=plasma.activeProfile==FP_ION?"ION":"THERMAL";
        ammoReserve=std::to_string(p.ammo[am_cell]);
        ammoMaximum="/"+std::to_string(p.maxammo[am_cell]);
        charging=plasma.phase==FP_CHARGING||plasma.phase==FP_RELEASE_PENDING;
        if(charging){ammoDetail="CHG "+std::to_string(plasma.cellCost);detailColor=ammoColor;}
    }else if(ammo>=0&&ammo<NUMAMMO){
        ammoReserve=std::to_string(p.ammo[ammo]);
        ammoMaximum="/"+std::to_string(p.maxammo[ammo]);
    }else{
        melee=true;ammoReserve=p.readyweapon==wp_chainsaw?"SAW":"FIST";
    }
    // Fixed top-right statistics, independent of the bottom-panel scale/dock.
    const char* statNames[]={"KILLS","SECRETS","ITEMS"};
    const auto counts=hudMapCounts();
    const int totals[]={totalkills,totalsecret,totalitems};
    for(int row=0;row<3;++row){
        std::string value=std::string(statNames[row])+" "+std::to_string(counts[row])+"/"+std::to_string(totals[row]);
        unsigned color=totals[row]>0&&counts[row]>=totals[row]?0xff83edb0:0xffedf3f3;
        labels.push_back({value,312-int(value.size())*4,4+row*7,1,color,true});
    }
    if(tactical){int sec=leveltime/35;char timer[20];snprintf(timer,sizeof(timer),"%02d-%02d",sec/60,sec%60);labels.push_back({timer,12,4,1,white,true});}
    if(settings.hudFace){
        int face=std::clamp(ST_FaceIndex(),0,41),pain=face/8,variant=face%8;char name[9];
        if(face==40)snprintf(name,sizeof(name),"STFGOD0");else if(face==41)snprintf(name,sizeof(name),"STFDEAD0");
        else if(variant<3)snprintf(name,sizeof(name),"STFST%d%d",pain,variant);
        else if(variant<5)snprintf(name,sizeof(name),variant==3?"STFTR%d0":"STFTL%d0",pain);
        else snprintf(name,sizeof(name),variant==5?"STFOUCH%d":variant==6?"STFEVL%d":"STFKILL%d",pain);
        int x=settings.hudFace==2?146:10;
        const unsigned char* helmet=ST_HelmetFace(face);
        rect(x-(helmet?4:2),157,helmet?36:32,38,back);rect(x-(helmet?4:2),157,helmet?36:32,1,red);
        if(const unsigned char* patch=helmet){
            int width=patch[0]|patch[1]<<8,height=patch[2]|patch[3]<<8;
            const byte* pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
            // Preserve every source pixel: shrinking 32 to 28 drops eye rows/columns.
            int w=width,h=height;
            for(int xx=0;xx<w;++xx){int sx=xx*width/w;const auto* p=patch+8+sx*4;
                const auto* post=patch+(unsigned(p[0])|unsigned(p[1])<<8|unsigned(p[2])<<16|unsigned(p[3])<<24);
                while(post[0]!=255){for(int yy=0;yy<h;++yy){int sy=yy*height/h;if(sy<post[0]||sy>=post[0]+post[1])continue;
                    auto rgb=pal+post[3+sy-post[0]]*3;rect(x+(28-w)/2+xx,161+yy,1,1,0xff000000|unsigned(gammatable[usegamma][rgb[0]])<<16|unsigned(gammatable[usegamma][rgb[1]])<<8|gammatable[usegamma][rgb[2]]);}post+=post[1]+4;}
            }
        }else art(name,x,161,28,32);
    }
    if(!settings.hudStyle){
        std::fill(hud.begin(),hud.end(),0);
        labels.erase(std::remove_if(labels.begin(),labels.end(),[](const Label& l){return !l.fixed;}),labels.end());
    }
    // Scale each panel about its dock, so reducing size does not drag the
    // corner HUD toward the weapon. Centered layout moves the docks inward.
    const float scale=std::clamp(settings.hudScale/100.f,.5f,1.f);
    for(int group=0;group<3;++group)for(int y=0;y<SCREENHEIGHT;++y)for(int x=0;x<SCREENWIDTH;++x){
        bool topStats=y<30;
        float sx=x,sy=y;
        // Inverse mapping leaves no gaps when enlarging and samples crisply
        // when shrinking. The panel ranges do not overlap at any valid size.
        float anchor=group==0?8.f:group==1?160.f:312.f;
        // Leave a dedicated gap for the center face even at full size.
        float destination=settings.hudLayout==1?(group==0?18.f:group==1?160.f:242.f):anchor;
        sx=anchor+(x-destination)/scale;
        if(settings.hudLayout==2){
            if(y>=30&&y<100){sy=140+(y-38)/scale;topStats=false;}
            else {sy=10+(y-75)/scale;topStats=true;}
        }else sy=topStats?10+(y-10)/scale:195+(y-195)/scale;
        int ix=int(std::floor(sx)),iy=int(std::floor(sy));
        if(ix<0||ix>=SCREENWIDTH||iy<0||iy>=SCREENHEIGHT)continue;
        if((ix<136?0:ix<202?1:2)!=group)continue;
        if((topStats&&iy>=30)||(!topStats&&iy<140))continue;
        unsigned color=hud[iy*SCREENWIDTH+ix];
        if(scale<1.f){
            // Area filtering preserves thin glyph strokes at fractional sizes.
            // Point sampling discarded entire columns of the 3x5 lettering.
            float edgeX=sx+1.f/scale,edgeY=sy+1.f/scale;
            float alpha=0,redSum=0,greenSum=0,blueSum=0;
            for(int yy=iy;yy<int(std::ceil(edgeY))&&yy<SCREENHEIGHT;++yy)
                for(int xx=ix;xx<int(std::ceil(edgeX))&&xx<SCREENWIDTH;++xx){
                    if((xx<136?0:xx<202?1:2)!=group)continue;
                    float weight=(std::min(edgeX,float(xx+1))-std::max(sx,float(xx)))
                        *(std::min(edgeY,float(yy+1))-std::max(sy,float(yy)));
                    unsigned sample=hud[yy*SCREENWIDTH+xx];
                    float a=float(sample>>24)*weight;
                    alpha+=a;redSum+=float((sample>>16)&255)*a;
                    greenSum+=float((sample>>8)&255)*a;blueSum+=float(sample&255)*a;
                }
            color=alpha>0?(unsigned(std::clamp(alpha*scale*scale,0.f,255.f))<<24)
                |(unsigned(redSum/alpha)<<16)|(unsigned(greenSum/alpha)<<8)|unsigned(blueSum/alpha):0;
        }
        if(color>>24)out[y*SCREENWIDTH+x]=color;
    }
    // Rasterize lettering after layout, at whole pixel sizes. Scaling the
    // panels must never erase strokes from numbers or small labels.
    for(int yy=1;yy<25;++yy)for(int xx=222;xx<315;++xx){
        out[yy*SCREENWIDTH+xx]=hudBackdrop(0x10141a,settings.hudBackgroundOpacity);
    }
    for(const auto& label:labels){
        int group=label.x<136?0:label.x<202?1:2;
        float anchor=group==0?8.f:group==1?160.f:312.f;
        float destination=settings.hudLayout==1?(group==0?18.f:group==1?160.f:242.f):anchor;
        int x=int(std::round(destination+(label.x-anchor)*scale));
        auto mappedY=[&](int source){return int(std::round(settings.hudLayout==2
            ?(source<30?16+60*scale+(source-10)*scale:38+(source-140)*scale)
            :(source<30?10+(source-10)*scale:195+(source-195)*scale)));};
        int y=mappedY(label.y);
        int size=std::max(1,int(std::round(label.size*scale)));
        if(label.y>=176&&label.y<=177)y=std::max(y,mappedY(167)+6);
        if(label.y==188)y=std::min(y,mappedY(195)-5);
        if(label.y==18)y=std::max(y,mappedY(10)+6);
        if(label.fixed){x=label.x;y=label.y;size=label.size;}
        std::string value=label.value;
        if(scale<.7f){if(value=="HEALTH")value="HP";else if(value=="ARMOR")value="AR";}
        for(char c:value){
            if(const char* bits=hudGlyph(c)){
                for(int row=0;row<5;++row)for(int col=0;col<3;++col)if(bits[row*3+col]=='1')
                    for(int yy=0;yy<size;++yy)for(int xx=0;xx<size;++xx){
                        int px=x+col*size+xx,py=y+row*size+yy;
                        if(px>=0&&px<SCREENWIDTH&&py>=0&&py<SCREENHEIGHT)out[py*SCREENWIDTH+px]=label.color;
                    }
            }
            x+=4*size;
        }
    }
    if(settings.hudStyle){
        const auto l=modernAmmoLayout(scale,settings.hudLayout,ammoTitle,ammoReserve,
            ammoMaximum,ammoDetail,charging,melee);
        auto paint=[&](int x,int y,int w,int h,unsigned color){
            for(int yy=std::max(0,y);yy<std::min(SCREENHEIGHT,y+h);++yy)
                for(int xx=std::max(0,x);xx<std::min(SCREENWIDTH,x+w);++xx)
                    out[yy*SCREENWIDTH+xx]=color;
        };
        auto drawText=[&](const std::string &value,int x,int y,int size,unsigned color){
            for(char c:value){
                if(const char *bits=hudGlyph(c))for(int row=0;row<5;++row)for(int col=0;col<3;++col)
                    if(bits[row*3+col]=='1')paint(x+col*size,y+row*size,size,size,color);
                x+=4*size;
            }
        };
        paint(l.x,l.y,l.width,l.height,back);
        const int left=l.x+l.pad;
        drawText(ammoTitle,left,l.y+l.titleY,1,titleColor);
        drawText(ammoReserve,left,l.y+l.reserveY,l.reserveSize,ammoColor);
        drawText(ammoMaximum,l.x+l.maximumX,l.y+l.maximumY,1,muted);
        if(l.detailY>=0)drawText(ammoDetail,left,l.y+l.detailY,1,detailColor);
        if(l.barY>=0&&plasma.maximumAge>0){
            const int width=l.width-2*l.pad;
            const int limit=int(int64_t(width)*std::clamp(plasma.affordableMaximum,0,plasma.maximumAge)/plasma.maximumAge);
            const int progress=int(int64_t(width)*std::clamp(plasma.age,0,plasma.maximumAge)/plasma.maximumAge);
            const int y=l.y+l.barY;
            paint(left,y,width,2,0xff23242bu);
            paint(left,y,limit,2,0xff545765u);
            paint(left,y,progress,2,ammoColor);
            if(limit>0)paint(left+limit-1,y,1,1,white);
        }
        // Keep keys attached to the ammo panel as its row count changes.
        const int keyW=std::max(1,int(std::round(14*scale)));
        const int keyH=std::max(1,int(std::round(8*scale)));
        const int keyStep=int(std::round(18*scale));
        for(int key=0;key<NUMCARDS;++key)if(p.cards[key]){
            char name[9];snprintf(name,sizeof(name),"STKEYS%d",key);
            artTo(paint,name,left+(key%3)*keyStep,l.y-3-keyH-(key/3)*(keyH+1),keyW,keyH);
        }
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
