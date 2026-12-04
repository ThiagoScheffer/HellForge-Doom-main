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

}
