// Isolated renderer adapter test: the actual .inc, with GPU and resource-bank stubs.
// This tests cache/failure routing, NOT the full TextureBank decoder or SDL renderer.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
#include "../../weapons/weapon_definition.h"
#include "../../weapons/presentation.h"
using byte=unsigned char;
static const wcf_definition_t def{1,3,"M16","wcf_m16","Vanilla M16","help","unlocked","weapons/m16/assets.pk3","M16AA0",{"M16AB0","M16AC0","M16AD0"},"M16VA0","wcf/m16/fire",{0,1},0,2002,"M16AE0",{{0,0,2,2},{0,0,2,2},{0,0,2,2}},1};
static const wcf_definition_t *P_WcfDefinition(unsigned id){return id==1?&def:nullptr;}
static int P_WcfAssetPath(unsigned id,char*out,size_t cap){if(id!=1)return 0;return std::snprintf(out,cap,"%s",def.archive)>0;}
static bool havePalette=true,missingFrame=false,missingArchive=false;
static int opens=0,uploads=0;
static int W_CheckNumForName(char*){return havePalette?1:-1;}
static constexpr int PU_CACHE=0;
static byte palette[768];
static const void *W_CacheLumpNum(int,int){return palette;}
namespace doommod {
struct ModImage{int width=119,height=91,left=-73,top=-98;std::vector<byte>pixels=std::vector<byte>(119*91*2,255);};
class TextureBank{
    ModImage imageData;
public:
    explicit TextureBank(const byte*){}
    void addArchive(const std::string&path){++opens;assert(path==def.archive);if(missingArchive)throw std::runtime_error("mock missing archive");}
    const ModImage&image(const char*name){if(missingFrame&&!std::strcmp(name,"M16AD0"))throw std::runtime_error("mock missing frame");return imageData;}
};
}
struct Image{int width,height,left,top;};
static std::map<int,Image>images;
static Image upload(int w,int h,const byte*,int left,int top,const byte* = nullptr){++uploads;return {w,h,left,top};}
#include "../../platform/scene3d/weapon_categories.inc"
int main(){
    byte source[]={1,255,2,255,1,255,1,0,1,128,1,255};
    palette[3]=255;palette[4]=100;palette[5]=10;palette[6]=60;palette[7]=60;palette[8]=60;
    auto flash=wcf::flashMask(def,0,3,2,source,palette);assert(flash.size()==6);
    assert(flash[0]==255&&flash[1]==0&&flash[2]==0&&flash[3]==0&&flash[4]==128&&flash[5]==0);
    assert(wcf::flashMask(def,-1,3,2,source,palette).empty());
    havePalette=false;assert(!wcfAssetMask());assert(opens==0);havePalette=true;
    missingArchive=true;assert(!wcfAssetMask());assert(opens==1);missingArchive=false;
    assert(!wcfAssetMask());assert(opens==1);wcfFailed.clear();
    missingFrame=true;assert(!wcfAssetMask());assert(opens==2);missingFrame=false;wcfFailed.clear();
    assert(wcfAssetMask()==(1u<<1));assert(opens==3);assert(uploads==0);assert(!wcfImage(99,"M16AA0"));assert(!wcfImage(1,"invalid"));
    auto*idle=wcfImage(1,"M16AA0");assert(idle&&idle->width==119&&idle->height==91&&idle->left==-73&&idle->top==-98);assert(uploads==1);
    assert(wcfImage(1,"M16AA0")==idle&&uploads==1);
    for(const char *name:{"M16AB0","M16AC0","M16AD0","M16VA0","M16AE0"})assert(wcfImage(1,name));assert(images.size()==6&&uploads==6);
    assert(wcfImageKey(1,"M16VA0")==-920000068);assert(wcfImageKey(1,"invalid")==0);
    images.clear();assert(wcfImage(1,"M16AA0")&&uploads==7&&opens==3);
    puts("PASS actual WCF renderer adapter: missing resources, per-module cache, offsets and GPU-cache recreation (mock resource/GPU backend)");
}
