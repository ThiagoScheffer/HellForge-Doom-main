#include "../platform/visor_effects.h"
#include "../platform/scene3d/blood_contamination.generated.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace doom_visor;
static unsigned checks=0;
#define CHECK(x) do{++checks;assert(x);}while(0)
static int active(const Film&f){int n=0;for(auto&s:f.stains)n+=s.amount>0;return n;}
static float total(const Film&f){float n=0;for(auto&s:f.stains)n+=s.amount;return n;}
int main(){
    Film f;
    CHECK(!f.impact(1,10,129));CHECK(!f.impact(1,10,-1));CHECK(!f.impact(1,10,std::numeric_limits<float>::quiet_NaN()));
    CHECK(f.impact(1,10,0,-.5f,1));CHECK(active(f)==1);CHECK(f.stains[0].x<0&&f.stains[0].tint==1);
    Stain first=f.stains[0];f.tick(0,4,.2f);CHECK(f.impact(2,20,32,.5f,2));CHECK(active(f)==2);
    CHECK(f.stains[0].x==first.x&&f.stains[0].y==first.y&&f.stains[0].variant==first.variant&&f.stains[0].age>.19f);
    CHECK(f.stains[1].x>0&&f.stains[1].tint==2&&f.stains[1].age==0);
    CHECK(!f.impact(1,20,1));CHECK(!f.impact(2,20,1));CHECK(f.impact(3,20,128));CHECK(f.impact(4,20,0));CHECK(active(f)==4);
    CHECK(f.impact(5,21,64));CHECK(active(f)==4);CHECK(f.impact(0,22,10));CHECK(!f.impact(0,22,10));
    f.clearBlood();CHECK(active(f)==0&&f.blood==0);CHECK(!f.impact(5,22,10));
    f={};Film washed{},red{};f.impact(1,1,0);washed=f;red=f;
    for(int i=0;i<70;++i){f.tick(0,4,1.f/35);washed.tick(1,4,1.f/35);red.tick(0,4,1.f/35,1);}
    CHECK(total(washed)<total(f));CHECK(total(red)==total(f));CHECK(washed.water>0&&washed.crimson==0);CHECK(red.crimson>0);
    for(int i=0;i<12*35;++i){f.tick(0,4,1.f/35);}
    CHECK(active(f)==0);
    for(int dry=1;dry<=10;++dry){
        f={};for(int i=0;i<350;++i)f.tick(1,dry,1.f/35);CHECK(f.water>.99f);
        float stop=f.lastSupply;f.tick(0,dry,1.f/35);CHECK(f.lastSupply==stop&&f.liquidTime>stop);
        for(int i=0;i<dry*35;++i){f.tick(0,dry,1.f/35);}
        CHECK(f.water==0&&f.crimson==0&&f.lastSupply==0&&f.liquidTime==0);
        f={};for(int i=0;i<350;++i)f.tick(.1f,dry,1.f/35);CHECK(f.water>.01f&&f.water<.3f);
        f={};for(int i=0;i<350;++i)f.tick(0,dry,1.f/35,1);CHECK(f.crimson>.99f&&f.water>.99f);
        for(int i=0;i<dry*35+1;++i){f.tick(0,dry,1.f/35);}
        CHECK(f.water==0&&f.crimson==0);
    }
    for(int i=0;i<=1000;++i){float t=i/1000.f;float s=radialScale(t,.04f);CHECK(s>=.96f&&s<=1.f);if(t<=.16f)CHECK(s==1.f);CHECK(doom_liquid::runoffGrowth(t*3.f)>=0&&doom_liquid::runoffGrowth(t*3.f)<=1);if(i)CHECK(doom_liquid::runoffGrowth(t*3.f)>=doom_liquid::runoffGrowth((i-1)*.003f));}
    CHECK(doom_liquid::runoffGrowth(-1)==0);CHECK(doom_liquid::runoffGrowth(4)==1);
    CHECK(curvature(-1)==0);CHECK(curvature(2)==.04f);
    f={};f.tick(1,4,std::numeric_limits<float>::quiet_NaN());CHECK(f.water==0);
    // The renderer's exact padded atlas and world-size converted masks.
    auto atlas=doom_bcont::atlas();
    CHECK(atlas.size()==137280);
    for(int n=0;n<4;++n){
        int count=0,world=0,w=doom_bcont::widths[n],h=doom_bcont::heights[n];
        for(int y=0;y<doom_bcont::slotHeight;++y)for(int x=0;x<doom_bcont::atlasWidth;++x){
            const bool inside=x>=2&&x<2+w&&y>=2&&y<2+h;
            const int expected=inside?doom_bcont::masks[n][(y-2)*w+x-2]:0;
            CHECK(atlas[(n*doom_bcont::slotHeight+y)*doom_bcont::atlasWidth+x]==expected);count+=expected>0;
        }
        CHECK(count>0);
        for(int y=0;y<32;++y)for(int x=0;x<32;++x){int p=doom_bcont::worldMasks[n][y*32+x];if(x==0||x==31||y==0||y==31)CHECK(p==0);world+=p>0;}
        CHECK(world>=8&&world<600);
        for(auto anchor:doom_bcont::worldAnchors[n]){CHECK(anchor.x>0&&anchor.x<31&&anchor.y>0&&anchor.y<31);CHECK(doom_bcont::worldMasks[n][anchor.y*32+anchor.x]>0);}
        if(n==2)for(int y=0;y<8;++y)for(int x=0;x<32;++x)CHECK(doom_bcont::worldMasks[n][y*32+x]==0);
        std::printf("BCONT%d world covered texels: %d/1024\n",n+1,world);
    }
    std::printf("PASS visor layers, runoff, wetness, atlas and curvature: %u checks\n",checks);
}
