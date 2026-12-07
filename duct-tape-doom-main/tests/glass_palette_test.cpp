#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>
#include "../platform/audio/impact_variation.h"
extern "C" {
#include "../platform/audio/made_bank.h"
#include "../platform/audio/impact_synth.h"
}
#include "../platform/mod_audio.h"
static std::vector<unsigned char> ogg;
static std::vector<float> decoded;
static bool reject=false;
static int calls=0;
// Test adapter: independent FFmpeg decode of the supplied OGG. Verify exactly
// the bytes offered to the production loader; the bundled stb decoder is not
// in the source snapshot. This is not a test of the stb decoder itself.
namespace doommod {
Audio decodeAudio(const std::vector<std::uint8_t> &bytes) {
    ++calls;
    if(reject) throw std::runtime_error("fixture rejection");
    assert(bytes==ogg);
    return {44100,1,decoded};
}
}
#include "../platform/glass/audio_palette.inc"
static unsigned char *sample(unsigned char value) {
    auto *p=(unsigned char*)std::malloc(220);assert(p);std::memset(p,value,220);return p;
}
int main(int argc,char**argv){
    assert(argc==3);
    std::ifstream file(argv[1],std::ios::binary);
    ogg.assign(std::istreambuf_iterator<char>(file),{});assert(!ogg.empty());
    std::ifstream raw(argv[2],std::ios::binary|std::ios::ate);
    auto size=raw.tellg();assert(size>0&&size%sizeof(float)==0);decoded.resize((size_t)size/sizeof(float));raw.seekg(0);assert(raw.read(reinterpret_cast<char*>(decoded.data()),size));
    // Exhaustively test 0..16 counts and stale history, then repeated selection.
    for(int count=0;count<=16;++count)for(int last=-1;last<=16;++last)for(int prev=-1;prev<=16;++prev)for(unsigned seed=0;seed<32;++seed){
        int v=HF_ImpactVariation(count,last,prev,seed);
        if(!count){assert(v==-1);continue;}assert(v>=0&&v<count);
        if(count>1)assert(v!=last);
        if(count>2)assert(v!=prev);
    }
    MadeBank_Build();
    assert(MadeBank_Variants(IMPACT_GLASS_IMPACT)==6);
    assert(MadeBank_Impact(IMPACT_GLASS_IMPACT,0));
    assert(MadeBank_Variants(IMPACT_STEP_STONE)==16);
    reject=true;GlassSounds_LoadEmbedded(MadeBank_ReplaceImpact);
    assert(calls==1&&MadeBank_RecordedVariants(IMPACT_GLASS_IMPACT)==0);
    reject=false;GlassSounds_LoadEmbedded(MadeBank_ReplaceImpact);
    assert(calls==2&&MadeBank_RecordedVariants(IMPACT_GLASS_IMPACT)==1);
    assert(MadeBank_Variants(IMPACT_GLASS_IMPACT)==1);
    auto *first=MadeBank_Impact(IMPACT_GLASS_IMPACT,0);
    assert(first&&first->length>15000&&first->length<16000&&first->rate==22050);
    auto *firstData=first->data;
    for(int i=0;i<5000;++i)assert(MadeBank_Impact(IMPACT_GLASS_IMPACT,i)->data==firstData);
    assert(MadeBank_Variants(IMPACT_GLASS_CRACK)==6&&MadeBank_RecordedVariants(IMPACT_GLASS_CRACK)==0);
    auto *sparse=sample(17);assert(MadeBank_ReplaceImpact(IMPACT_GLASS_IMPACT,5,sparse,220,22050));
    assert(MadeBank_Variants(IMPACT_GLASS_IMPACT)==2);
    assert(MadeBank_Impact(IMPACT_GLASS_IMPACT,1)->data==sparse);
    auto *middle=sample(88);assert(MadeBank_ReplaceImpact(IMPACT_GLASS_IMPACT,2,middle,220,22050));
    assert(MadeBank_Variants(IMPACT_GLASS_IMPACT)==3);
    assert(MadeBank_Impact(IMPACT_GLASS_IMPACT,1)->data==middle);
    assert(MadeBank_Impact(IMPACT_GLASS_IMPACT,2)->data==sparse);
    for(int i=1;i<5;++i)if(i!=2)assert(MadeBank_ReplaceImpact(IMPACT_GLASS_IMPACT,i,sample((unsigned char)i),220,22050));
    assert(MadeBank_Variants(IMPACT_GLASS_IMPACT)==6);
    auto *bad=sample(1);assert(!MadeBank_ReplaceImpact(IMPACT_GLASS_IMPACT,6,bad,220,22050));assert(!MadeBank_ReplaceImpact(IMPACT_STEP_STONE,0,bad,220,22050));std::free(bad);
    MadeBank_Build();assert(MadeBank_RecordedVariants(IMPACT_GLASS_IMPACT)==0&&MadeBank_Variants(IMPACT_GLASS_IMPACT)==6);
    assert(MadeBank_Impact(IMPACT_GLASS_IMPACT,0)->length==Impact_Length(IMPACT_GLASS_IMPACT,22050));
    puts("glass palette: native bank, recorded priority, sparse slots, failure fallback, restart and bounded selection passed");
}
