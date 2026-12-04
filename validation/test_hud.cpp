// Isolated rendering harness. Real native player/weapon definitions, mock WAD
// and gameplay query functions. Does not exercise SDL or native gameplay.
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
extern "C" {
#include "doomdef.h"
#include "d_player.h"
#include "r_defs.h"
#include "p_ammunition.h"
#include "p_fluid_plasma.h"
#include "p_hazard.h"
#include "z_zone.h"
}
#include "../platform/gpu3d/visor_layout.h"
#include "../platform/scene3d/visor_art.generated.h"
extern "C" {int ST_FaceIndex(){return 0;}int Arcade_MenuOpen(){return 0;}int arcade_active=0; const unsigned char *ST_HelmetFace(int){return nullptr;}}
weaponinfo_t weaponinfo[NUMWEAPONS]{};
player_t players[MAXPLAYERS]{};int playeringame[MAXPLAYERS]={1};int displayplayer=0,totalkills=4,totalsecret=3,totalitems=6,viewheight=200,usegamma=0;
int p_fluid_plasma_hud=1,p_fluid_ammo_hud=1;
bool worldPending=true,menuactive=false,automapactive=false;byte gammatable[5][256]{};
static int mockMode=0;static bool hazard=false;
extern "C" int P_FluidAmmoGetHud(const player_t *,fa_hud_t *o){if(mockMode!=1)return 0;*o={FA_SLUG,12,50,22,0};return 1;}
extern "C" int P_FluidPlasmaPresentation(const player_t *,fp_presentation_t *o){if(mockMode!=2)return 0;*o={};o->phase=FP_CHARGING;o->activeProfile=FP_ION;o->age=20;o->maximumAge=40;o->cellCost=4;o->affordableMaximum=30;return 1;}
extern "C" int P_HazardFloorContact(const mobj_t *,const sector_t *){return hazard;}
extern "C" int P_HazardSectorDamage(const sector_t *){return hazard?5:0;}
extern "C" hazard_info_t P_HazardSectorInfo(const sector_t *){return {HAZARD_ACID,5};}
static std::string lastLump;static byte pal[768];
int W_CheckNumForName(char *n){lastLump=n;return 0;}
void *W_CacheLumpName(char*,int){return pal;}
namespace doom3d {
struct Settings {int hudStyle=1,hudFace=1;float hudBackgroundOpacity=75;} settings;
bool speedrunOnlyHud(const Settings&){return false;}
struct MockImage{int width=32,height=24;std::vector<byte> pixels;};
const MockImage &lumpImage(int,bool){static MockImage im;im.pixels.assign(32*24*2,0);for(int y=0;y<24;y++)for(int x=0;x<32;x++){size_t i=2*(y*32+x);if(x>2&&x<29&&y>2&&y<21){im.pixels[i]=lastLump.find("STF")==0?125:lastLump.find("STKEYS")==0?220:180;im.pixels[i+1]=255;}}return im;}
}
// Extracted verbatim from the overlay header up to SpeedrunMetric, to avoid
// pulling in unrelated speedrun presentation fixtures.
#include "hud_under_test.inc"
int main(int argc,char**argv){
    for(int i=0;i<256;i++){gammatable[0][i]=i;pal[3*i]=i;pal[3*i+1]=i*.8;pal[3*i+2]=i*.55;}
    for(int w=0;w<NUMWEAPONS;w++)weaponinfo[w].ammo=am_shell;
    weaponinfo[wp_fist].ammo=weaponinfo[wp_chainsaw].ammo=am_noammo;weaponinfo[wp_plasma].ammo=am_cell;
    auto &p=players[0];p.health=95;p.armorpoints=80;p.readyweapon=wp_shotgun;p.ammo[am_shell]=24;p.maxammo[am_shell]=50;p.ammo[am_cell]=100;p.maxammo[am_cell]=300;
    p.cards[0]=p.cards[1]=p.cards[2]=(boolean)1;p.powers[pw_ironfeet]=123;
    sector_t sec{};subsector_t sub{};sub.sector=&sec;mobj_t mo{};mo.subsector=&sub;p.mo=&mo;
    std::vector<unsigned> data(320*200+2,0);data.front()=data.back()=0x12345678;
    auto run=[&](bool unified,bool visor){std::fill(data.begin()+1,data.end()-1,0);doom3d::modernHud(data.data()+1,unified,visor);assert(data.front()==0x12345678&&data.back()==0x12345678);};
    auto ink=[&](int x0,int y0,int x1,int y1){int n=0;for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)n+=data[1+y*320+x]!=0;return n;};
    run(true,true);assert(ink(0,176,76,200)>100&&ink(245,176,320,200)>30&&ink(136,185,202,200)>0);assert(ink(0,35,320,175)==0);assert(ink(0,0,320,35)==0);
    if(argc>1){std::ofstream f(argv[1],std::ios::binary);f.write(reinterpret_cast<char*>(data.data()+1),320*200*4);}
    for(int w=0;w<NUMWEAPONS;++w)for(int hp:{0,1,25,95,100,200,999})for(int m=0;m<3;++m){p.readyweapon=(weapontype_t)w;p.health=hp;mockMode=m;hazard=m==1;run(true,true);assert(ink(0,35,320,175)==0);assert(ink(245,176,320,200)>10);if(hazard||hp<=25)assert(ink(130,20,202,34)>0);else assert(ink(130,20,202,34)==0);}
    run(false,false);assert(ink(0,35,320,200)==0);assert(ink(220,0,320,30)>0);
    menuactive=true;run(true,true);assert(ink(0,0,320,200)==0);menuactive=false;automapactive=true;run(true,true);assert(ink(0,0,320,200)==0);
    for(auto wh:std::array<std::array<int,2>,7>{{{640,480},{1920,1080},{1920,1200},{2560,1080},{3840,1080},{1280,1024},{3440,1440}}}){
        auto v=doom_visor_layout::pieces(10,20,float(wh[0]),float(wh[1]));
        for(auto a:v){assert(a.x>=9.99f&&a.y>=19.99f&&a.x+a.w<=10+wh[0]+.01f&&a.y+a.h<=20+wh[1]+.01f);assert(a.u0>=0&&a.u1<=1&&a.v0>=0&&a.v1<=1);}
        assert(std::abs(v[1].x+v[1].w-v[2].x)<.01f&&std::abs(v[2].x+v[2].w-v[3].x)<.01f);
        assert(std::abs(v[0].x+v[0].w/2-(10+wh[0]/2.f))<.01f);
    }
    if(argc>2){std::ofstream f(argv[2],std::ios::binary);using namespace doom_visor_art;for(unsigned i=0;i<pngSize;i+=chunkSize)f.write(chunks[i/chunkSize],std::min(chunkSize,pngSize-i));}
    puts("PASS: 189 weapon/health/hazard states; menu/automap suppression; classic stats; 7 aspect ratios; chunk reconstruction");
}
