// Compatibility filename retained for existing CMake target source lists.
// This is the unified HD binary artwork manager; no legacy artwork is loaded.
#include "internal.h"
#include "hd_asset_pack.h"
#include <new>
namespace doom3d {
namespace {
using Pair=std::array<GpuTextureRef,2>;
struct Cache {Pair textures{};bool attempted=false;};
std::array<Cache,8> caches{};
const Pair empty{};
bool marsAttempted=false;
const char *displayName(const char *name) {
    if(!std::strcmp(name,"phobos"))return "Phobos";
    if(!std::strcmp(name,"deimos"))return "Deimos";
    if(!std::strcmp(name,"megacity"))return "Megacity";
    if(!std::strcmp(name,"industrial"))return "Industrial";
    if(!std::strcmp(name,"inferno"))return "Inferno";
    if(!std::strcmp(name,"mars"))return "Mars";
    return name;
}
struct IO {SDL_IOStream *p;~IO(){if(p)SDL_CloseIO(p);}};
bool loadPack(const hd_asset::Spec &spec,Pair &out) {
    try {
        const char *base=SDL_GetBasePath();if(!base)return false;
        const std::string path=std::string(base)+"assets/hellforge_hd/"+spec.name+".hdart";
        IO file{SDL_IOFromFile(path.c_str(),"rb")};if(!file.p)return false;
        const Sint64 length=SDL_GetIOSize(file.p);
        if(length<static_cast<Sint64>(hd_asset::headerSize)||length>static_cast<Sint64>(hd_asset::maxPackBytes))return false;
        std::vector<unsigned char> compressed(static_cast<size_t>(length));
        if(SDL_ReadIO(file.p,compressed.data(),compressed.size())!=compressed.size())return false;
        hd_asset::Pack pack{};if(!hd_asset::parse(compressed,spec,pack))return false;
        Pair next{};
        // Decode/upload one stream at a time, rather than retaining both decoded atlases.
        for(uint32_t i=0;i<spec.count;++i) {
            const auto &st=pack.streams[i];std::vector<unsigned char> pixels;
            if(!hd_asset::decode(compressed,st,pixels))return false;
            next[i]=gpuCreateTexture(st.channels==1?GpuFormat::R8:GpuFormat::RGBA8,
                int(spec.width),int(spec.height),pixels.data(),int(spec.width*st.channels),int(spec.levels));
            if(!next[i])return false;
        }
        out=std::move(next);return true;
    } catch(const std::bad_alloc &) {return false;}
}
}
const std::array<GpuTextureRef,2> &hdArtworkFor(int profile) {
    return profile>=2&&profile<=7&&profile!=6?caches[profile].textures:empty;
}
void retainHDArtwork(unsigned required) {
    // Called before encoding any scenery draws this frame. SDL GPU release
    // retires the backing resource once previously submitted GPU work is safe.
    // Auto/transfer skies may require more than one profile simultaneously.
    for(int p=2;p<=7;++p)if(!(required&(1u<<p))) {
        auto &cache=caches[p];
        if(cache.textures[0]||cache.textures[1]) {
            const auto *spec=hd_asset::specFor(p);
            if(spec) {fprintf(stderr,"[HDART] %s: inactive textures released\n",displayName(spec->name));fflush(stderr);}
        }
        cache=Cache{};
    }
    for(int p=2;p<=7;++p) {
        if(!(required&(1u<<p)))continue;
        const auto *spec=hd_asset::specFor(p);if(!spec)continue;
        auto &cache=caches[p];if(cache.attempted)continue;
        cache.attempted=true;
        if(!loadPack(*spec,cache.textures))
            fprintf(stderr,"HD Ambient: %s pack unavailable or invalid; retaining original background.\n",spec->name);
        else {fprintf(stderr,"[HDART] %s: validated and loaded\n",displayName(spec->name));fflush(stderr);}
    }
}
void resetHDArtwork() {for(auto &cache:caches)cache=Cache{};}
void prepareMarsArtwork() {
    if(marsAttempted)return;
    marsAttempted=true;
    Pair texture{};const auto *spec=hd_asset::specFor(8);
    if(spec&&loadPack(*spec,texture)) {
        marsArtwork=std::move(texture[0]);
        fprintf(stderr,"[HDART] Mars: validated and loaded\n");fflush(stderr);
    }
    else fprintf(stderr,"Mars artwork: binary pack unavailable; using procedural fallback.\n");
}
void resetMarsArtwork(){marsArtwork=nullptr;marsAttempted=false;}
}
