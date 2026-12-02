// Focused test of the real artwork masks and images.cpp region builder.
// Synthetic palette isolates independent colours; actual PLAYPAL is not supplied.
#include "platform/scene3d/images.cpp"
#include <fstream>
#include <iterator>
#include <cassert>
#include <numeric>
static unsigned char testPalette[768];
extern "C" void *W_CacheLumpName(char *,int) {return testPalette;}
extern "C" int Game_GlowKind(const char *n,int flat) {return doom_emissive_kind(n,flat);}
extern "C" int M_CheckParm(char *) {return 0;}
using namespace doom3d;
using namespace doom_material_light;
static std::vector<byte> read(const std::string &name) {
    std::ifstream f(name,std::ios::binary);assert(f);
    return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
}
int main(int argc,char **argv) {
    assert(argc==2);
    auto fixture=[&](const char *name){return read(std::string(argv[1])+"/"+name+".bin");};
    const auto common=fixture("UACDOOR1");
    for(int i=0;i<256;++i)for(int c=0;c<3;++c)testPalette[i*3+c]=128;
    auto set=[](int i,int r,int g,int b){testPalette[3*i]=r;testPalette[3*i+1]=g;testPalette[3*i+2]=b;};
    for(int i=88;i<=103;++i)set(i,200,200,200);
    for(int i:{39,178,184})set(i,200,30,30);
    for(int i:{231,160,164})set(i,200,200,30);
    for(int i:{198,203,206})set(i,30,30,200);
    int id=0;
    for(const auto &f:doom_adaptive_uac::fixtures) {
        const bool flat=f.kind==DOOM_ADAPTIVE_FLAT;
        auto pixels=fixture(f.name);assert(pixels.size()==size_t(f.w)*f.h*2);
        std::vector<byte> m(f.w*f.h,0), untouched(m.size(),17);
        assert(doom_adaptive_uac::mask(f.name,flat,f.w,f.h,pixels.data(),m.data())==f.kind);
        assert(doom_adaptive_uac::mask(f.name,!flat,f.w,f.h,pixels.data(),untouched.data())==DOOM_ADAPTIVE_NONE);
        auto altered=pixels;altered[0]^=1;
        assert(doom_adaptive_uac::mask(f.name,flat,f.w,f.h,altered.data(),untouched.data())==DOOM_ADAPTIVE_NONE);
        assert(std::all_of(untouched.begin(),untouched.end(),[](byte p){return p==17;}));
        const double total=std::accumulate(m.begin(),m.end(),0.0);
        assert(total>0);
        const float coverage=float(total/(255*m.size()));
        if(f.kind==DOOM_ADAPTIVE_DOOR) {
            int white=0,strip=0;
            for(int y=0;y<f.h;++y)for(int x=0;x<f.w;++x) {
                const size_t p=size_t(y)*f.w+x;
                const bool spot=y>=35&&y<=36&&((x>=16&&x<30)||(x>=98&&x<112));
                const bool changed=pixels[p*2]!=common[p*2];
                if(changed)assert(m[p]);
                if(m[p]) {assert(spot||changed);white+=spot;strip+=changed;}
            }
            assert(white==54);assert(strip==(id==6?0:327));
            Image image;image.width=f.w;image.height=f.h;image.adaptiveEmission=f.kind;
            image.emissionCoverage=coverage;image.emissionWeight=std::clamp(coverage*8.f,.25f,1.f);
            buildArtworkEmission(id,f.name,image,{}, {},m,pixels.data(),image.emissionWeight);
            const auto *regions=wallArtworkEmission(id);assert(regions);
            assert(regions->regions.size()==(id==6?2u:4u));
            for(size_t i=0;i<regions->regions.size();++i) {
                const auto &r=regions->regions[i];const auto p=artworkProfile(r.kind);
                assert(p.live&&p.radius<65&&p.maximumStrength<=.30f);
                auto c=r.full.center();assert((i%2==0)==(c.x<64));
                if(i<2)assert(r.color[0]==r.color[1]&&r.color[1]==r.color[2]);
                else if(id==7)assert(r.color[0]>r.color[1]&&r.color[0]>r.color[2]);
                else if(id==8)assert(r.color[0]==r.color[1]&&r.color[0]>r.color[2]);
                else assert(r.color[2]>r.color[0]&&r.color[2]>r.color[1]);
                size_t budget=4096;
                assert(clippedRegion(r,i%2==0?64:0,0,i%2==0?128:64,128,budget).weight==0);
            }
        } else {
            for(int model:{doom_lighting_model::Enhanced,doom_lighting_model::Hybrid,doom_lighting_model::Physical})
                for(int peak=0;peak<=255;++peak) {
                    float s=adaptiveStrength(f.kind,coverage,peak,model,1,1);
                    assert(s>0&&s<=(flat?.45f:.90f));
                }
            assert(adaptiveRadius(f.kind)==(flat?128:224));
            // Open synthetic room with receiver 64 units from the source;
            // actual bake transport, not a screenshot or whole-map test.
            BakeMap map;map.sectors.push_back({0,128,false,{}});
            const float strength=adaptiveStrength(f.kind,coverage,255,doom_lighting_model::Physical,1,1);
            BakeLight lamp={0,0,96,adaptiveRadius(f.kind),strength,1,{1,1,1},0,0,0};
            float rgb[3]={},normal[3]={0,0,1};
            assert(addBakedLight(map,lamp,0,0,0,32,normal,rgb)>0);
            assert(std::round(rgb[0]*32)>0);
        }
        std::printf("%s: exact identity, %.3f mask coverage, %d independent regions\n",f.name,coverage,f.kind==DOOM_ADAPTIVE_DOOR?(id==6?2:4):0);
        ++id;
    }
    std::puts("PASS: actual WAD masks, mismatched artwork rejection, precise door pixels, actual independent region builder and compact live profiles");
}
