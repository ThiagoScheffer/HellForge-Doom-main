// Exercises actual CPU wheel rendering with stub native state and stock art.
// validate_weapon_categories.py copies the production header beside this fixture.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <vector>
#include "weapon_definition.h"
using byte=unsigned char;
enum {wp_chaingun=3,wp_plasma=5,wp_bfg=6,NUMWEAPONS=9,shareware=0,commercial=1,GS_LEVEL=1,PU_CACHE=0};
struct player_t {int health=100;bool weaponowned[9]={};};
static player_t players[1];
static int consoleplayer=0,gamemode=commercial,gamestate=GS_LEVEL,r_levelserial=1;
static bool worldPending=true,menuactive=false,paused=false,demoplayback=false,demorecording=false,netgame=false,lan_session=false;
struct Image{int width=1,height=1;std::vector<byte>pixels={1,255};};
static Image moduleImage;
static byte palette[768];
static const void *W_CacheLumpName(char*,int){return palette;}
static unsigned selectedVariant=1;
static unsigned P_WcfHostVariant(const player_t*,unsigned host){return host==3?selectedVariant:0;}
static const wcf_definition_t module={1,3,"M16",nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,{nullptr,nullptr,nullptr},"M16VA0",nullptr,{0,0}};
static const wcf_definition_t*P_WcfDefinition(unsigned id){return id==1?&module:nullptr;}
static const Image*wcfImage(unsigned id,const char*name){return id==1&&!std::strcmp(name,"M16VA0")?&moduleImage:nullptr;}
#include "platform/scene3d/weapon_wheel.h"
int main(){
    using namespace doom3d;
    players[0].weaponowned[3]=true;palette[3]=241;palette[4]=12;palette[5]=99;
    wheelActive=true;wheelLevel=r_levelserial;wheelSelected=3;
    std::vector<unsigned> out(320*200);wheelDraw(out);
    const int cx=int(160+std::cos(3*6.283185307f/9-1.570796327f)*65),cy=int(100+std::sin(3*6.283185307f/9-1.570796327f)*65/1.2f);
    assert(out[(cy-4)*320+cx]==0xfff10c63u);
    // '1' in M16 must draw (not be silently omitted as in the old alphabet).
    assert(out[(cy+10)*320+(cx-6+4+1)]==0xffedf3f3u);
    selectedVariant=0;std::fill(out.begin(),out.end(),0);wheelDraw(out);
    assert(out[(cy-4)*320+cx]!=0xfff10c63u);
    puts("PASS production CPU wheel header: module icon, numeric glyph, native fallback (stub stock art/state)");
}
