// Focused test of the production wheel core and real scene adapter, using
// synthetic WAD patches and a minimal host fixture (no SDL/GPU dependency).
#include "../platform/hellforge_weapon_wheel.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <string_view>
#include <utility>
using namespace hellforge::wheel;
using byte=uint8_t;
constexpr int NUMWEAPONS=9,SCREENWIDTH=320,SCREENHEIGHT=200,GS_LEVEL=1,shareware=1,wp_plasma=5,wp_bfg=6,PU_CACHE=0;
static bool worldPending=true,menuactive=false,paused=false,demoplayback=false,demorecording=false,netgame=false,lan_session=false;
static int gamestate=GS_LEVEL,gamemode=0,consoleplayer=0;
static unsigned r_levelserial=1;
struct Player {int health=100;bool weaponowned[9]={true,true,true,true,true,true,true,true,true};unsigned variant[9]={};};
static Player players[1];
static std::array<byte,768> palette{};
// 2x3 sprite with two independent posts, and transparent texels.
static const std::vector<byte> patch={2,0,3,0,0,0,0,0,16,0,0,0,23,0,0,0,0,2,0,1,2,0,255,1,1,0,3,0,255};
static bool missingArt=false,missingPalette=false;
static int W_CheckNumForName(char *name){if(!std::strcmp(name,"PLAYPAL"))return missingPalette?-1:0;return missingArt?-1:1;}
static int W_LumpLength(int lump){return lump?int(patch.size()):768;}
static const void *W_CacheLumpNum(int lump,int){return lump?patch.data():palette.data();}
struct Image {int width=2,height=1;std::vector<byte> pixels{4,255,5,255};};
struct Module {const char* name;const char* pickup;const char* wheelLabel;};
static Module srsg{"SUPER RIOT SHOTGUN","SRSGD0","SRSG"};
static Image moduleImage;
static unsigned P_WcfHostVariant(const Player*p,unsigned slot){return p->variant[slot];}
static const Module *P_WcfDefinition(unsigned id){return id==9?&srsg:nullptr;}
static Image *wcfImage(unsigned id,const char*){return id==9?&moduleImage:nullptr;}
// Only shared HUD font implementation is stubbed. Record its labels and check
// adapter coordinates; core grid and sprite paths remain actual production code.
#define DOOM_MODERN_HUD_H
namespace doom3d {
static std::vector<std::string_view> labels;
struct HudCanvas {unsigned *pixels;void rect(int x,int y,int w,int h,unsigned c)const{
    for(int yy=std::max(0,y);yy<std::min(200,y+h);++yy)for(int xx=std::max(0,x);xx<std::min(320,x+w);++xx)pixels[yy*320+xx]=c;
}void centered(std::string_view s,int x,int y,unsigned)const{assert(x>=0&&x<320&&y>=0&&y<200);labels.push_back(s);}};
}
#include "../platform/scene3d/weapon_wheel.h"
static int oldSector(float x,float y){float a=std::atan2(y*1.2f,x)+1.570796327f+3.141592654f/9;return int(std::floor(a/(6.283185307f/9)+9))%9;}
int main(){
    std::mt19937 rng(12345);std::uniform_real_distribution<float>d(-200,200);
    State s;s.open(17,2);float x=0,y=0;int selected=2;
    for(int i=0;i<100000;++i){float dx=d(rng),dy=d(rng);x+=dx*.35f;y+=dy*.35f;float r=std::hypot(x,y*1.2f);if(r>76){x*=76/r;y*=76/r;}if(r>12)selected=oldSector(x,y);s.move(dx,dy);assert(s.x==x&&s.y==y&&s.selected==selected);}
    s.open(2,4);s.move(1,1);assert(s.selected==4);s.move(0,-1000);assert(s.selected==0);assert(std::abs(std::hypot(s.x,s.y*1.2f)-76)<.001);
    assert(s.release(true,true,2,true,4)==0&&!s.active);
    for(int reason=0;reason<5;++reason){s.open(3,1);assert(s.release(reason!=0,reason!=1,reason==2?4:3,reason!=3,reason==4?1:2)==-1&&!s.active);}
    s.open(1,4);assert(!s.check(true,2));s.open(2,4);assert(!s.check(false,2));s.move(20,20);assert(s.x==0&&s.y==0);
    s.open(1,4);s.move(NAN,INFINITY);assert(s.x==0&&s.y==0);s.move(1e30f,-1e30f);assert(std::isfinite(s.x)&&std::isfinite(s.y));
    const auto &g=grid();assert(g[100*320+160].kind==1&&g[0].kind==0);
    for(int i=0;i<count;++i){auto p=anchor(i);assert(g[p.y*320+p.x].slot==i);assert(sector(float(p.x-160),float(p.y-100))==i);}
    assert(background({0,2},0,true)==highlight&&background({0,2},0,false)==locked&&background({1,2},0,true)==fill);
    auto a=decodePatch(patch.data(),patch.size());assert(a.w==2&&a.h==3&&a.pixels[0]==1&&a.pixels[1]==255&&a.pixels[3]==0&&a.pixels[4]==2&&a.pixels[6]==3);
    for(size_t n=0;n<patch.size();++n)assert(!decodePatch(patch.data(),n).w);
    auto bad=patch;bad[8]=0;assert(!decodePatch(bad.data(),bad.size()).w);bad=patch;bad[17]=255;assert(!decodePatch(bad.data(),bad.size()).w);
    // Relative tall posts must decode correctly.
    const std::vector<byte> tall={1,0,44,1,0,0,0,0,12,0,0,0,250,1,0,7,0,10,1,0,8,0,255};
    auto t=decodePatch(tall.data(),tall.size());assert(t.w==1&&t.pixels[500]==7&&t.pixels[520]==8);
    int plotted=0;assert(icon(a.w,a.h,a.pixels.data(),a.pixels.size(),{100,100},40,22,[&](int px,int py,unsigned idx){assert(px>=99&&px<=100&&py>=99&&py<=101&&idx>=1&&idx<=3);++plotted;}));assert(plotted==3);
    assert(!icon(2,3,a.pixels.data(),1,{0,0},40,22,[](int,int,unsigned){}));
    const std::vector<byte> solid(80*40*2,255);
    for(int slot=0;slot<count;++slot){auto p=anchor(slot);p.y-=4;int pixels=0;
        assert(icon(80,40,solid.data(),solid.size(),p,40,22,[&](int x,int y,unsigned){const auto c=g[y*width+x];assert(c.slot==slot&&c.kind==2);++pixels;},slot));
        assert(pixels>100);
    }
    for(int i=0;i<256;++i){palette[i*3]=byte(i);palette[i*3+1]=byte(i+1);palette[i*3+2]=byte(i+2);}
    using namespace doom3d;
    std::vector<unsigned> out(320*200*3,0x12345678);wheelDraw(out);assert(out[100*320+160]==0x12345678);
    wheelState.open(1,2);wheelLoadStockArt();players[0].variant[2]=9;wheelDraw(out);
    assert(labels[2]=="SRSG");assert(labels[9]=="SUPER RIOT"&&labels[10]=="SHOTGUN"&&labels[11]=="RELEASE Q");
    assert(std::find(out.begin(),out.begin()+320*200,paletteColor(palette.data(),4,true))!=out.begin()+320*200);
    assert(std::all_of(out.begin()+320*200,out.end(),[](unsigned p){return p==0x12345678;}));
    assert(out[0]==0x12345678);assert(wheelOwned(2));gamemode=shareware;assert(!wheelOwned(5)&&!wheelOwned(6));gamemode=0;
    ++r_levelserial;wheelDraw(out);assert(!wheelState.active);
    missingArt=true;missingPalette=true;wheelState.open(r_levelserial,1);wheelLoadStockArt();wheelDraw(out);assert(wheelState.active);
    menuactive=true;wheelDraw(out);assert(!wheelState.active);
    std::puts("PASS: 100000 legacy motion comparisons; lifecycle, pixel layout, WAD decode, sprite palette, WCF and layer isolation");
}
