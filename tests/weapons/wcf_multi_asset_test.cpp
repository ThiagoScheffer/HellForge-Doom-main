/* Production registry and renderer adapter, with stub resource/GPU backend. */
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
#include "../../weapons/registry.h"
#include "../../weapons/presentation.h"
using byte=unsigned char;
static const wcf_definition_t*P_WcfDefinition(unsigned id){return WCF_Find(id);}
static int P_WcfAssetPath(unsigned id,char*out,size_t cap){auto*d=WCF_Find(id);return d&&std::snprintf(out,cap,"%s",d->archive)>0;}
static unsigned missing=2,opens=0,uploads=0;
static int W_CheckNumForName(char*){return 1;}
static constexpr int PU_CACHE=0;
static byte palette[768];
static const void*W_CacheLumpNum(int,int){return palette;}
namespace doommod {
struct ModImage{int width=480,height=270,left=80,top=67;std::vector<byte>pixels=std::vector<byte>(480*270*2,255);};
class TextureBank{
    ModImage data;unsigned id=0;
public:
    explicit TextureBank(const byte*){}
    void addArchive(const std::string&path){++opens;for(unsigned i=1;i<32;++i)if(auto*d=WCF_Find(i);d&&path==d->archive)id=i;assert(id);}
    const ModImage&image(const char*name){if(id==missing&&!strcmp(name,"SAKOH0"))throw std::runtime_error("mock missing extended pose");return data;}
};
}
struct Image{int width,height,left,top;};
static std::map<int,Image>images;
static Image upload(int w,int h,const byte*,int left,int top,const byte* = nullptr){++uploads;return {w,h,left,top};}
#include "../../platform/scene3d/weapon_categories.inc"
int main(){
    const unsigned all=WCF_Bit(1)|WCF_Bit(2);
    assert(wcfAssetMask()==(all&~WCF_Bit(2)));assert(opens==2);assert(wcfImage(1,"M16AA0"));assert(!wcfImage(2,"SAKOA0"));assert(!wcfImage(3,"CSHKA0"));
    missing=0;wcfFailed.clear();assert(wcfAssetMask()==all);assert(opens==3);
    std::set<int> keys;
    unsigned uniqueFrames=0;
    for(unsigned id=1;id<=2;++id){const auto*d=WCF_Find(id);std::set<std::string> names;
        for(unsigned i=0;i<6+d->poseCount;++i){const char*name=wcf::frameName(*d,i);if(!name||!names.insert(name).second)continue;
            int key=wcfImageKey(id,name);assert(key&&keys.insert(key).second);assert(wcfImage(id,name));++uniqueFrames;}
        assert(!wcfImage(id,"invalid"));
    }
    assert(uniqueFrames==20);assert(images.size()==uniqueFrames);assert(uploads==uniqueFrames);
    assert(wcfImageKey(2,"SAKAH0")==0);assert(wcfImageKey(2,"SAKOH0"));
    images.clear();assert(wcfImage(2,"SAKOH0"));assert(!wcfImage(3,"CSHKQ0"));assert(opens==3);
    puts("PASS production registry/adapter: 20 unique required frames, per-module failure isolation, null fire slots, cache recreation (stub resource/GPU backend)");
}
