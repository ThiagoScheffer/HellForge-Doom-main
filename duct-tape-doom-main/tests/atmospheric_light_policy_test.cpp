// c++ -std=c++17 -Wall -Wextra -Werror -pedantic tests/atmospheric_light_policy_test.cpp -o /tmp/air_test && /tmp/air_test
#include "../platform/atmospheric_light.h"
#include <iostream>
#include <cstdlib>
#include <limits>
using namespace doom_atmospheric_light;
static int checks=0;
static void check(bool ok,const char* label) {++checks;if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}}
static bool close(float a,float b){return std::abs(a-b)<1e-6f;}
int main(){
    auto off=evaluate(false,true,true,1,1,1,1,2,2);
    check(off.scatter==0&&off.diffusion==0&&off.densityScale==1,"master off");
    auto dry=evaluate(true,true,true,0,0,0,1,1,1);
    check(dry.scatter==0&&dry.diffusion==0&&dry.densityScale==1,"dry daylight");
    auto night=evaluate(true,true,true,0,0,1,1,1,1);
    check(night.scatter==0&&night.diffusion>0&&night.densityScale==1,"darkness alone is not fog");
    auto wet=evaluate(true,true,true,1,0,1,1,1,1);
    auto day=evaluate(true,true,true,1,0,0,1,1,1);
    check(close(wet.scatter,day.scatter)&&wet.diffusion>day.diffusion,"night changes optics not scattering density");
    check(wet.scatter>0&&wet.densityScale>1&&wet.diffusion>1,"night rain active");
    auto fog=evaluate(true,true,true,0,1,1,1,1,1);
    check(fog.scatter>0&&fog.diffusion>=wet.diffusion,"fog without rain");
    auto indoor=evaluate(true,true,true,1,1,1,0,1,1);
    check(indoor.scatter==0&&indoor.diffusion==0&&indoor.densityScale==1,"shelter gate");
    auto independent=evaluate(true,false,true,1,1,1,1,1,1);
    check(independent.scatter==0&&independent.diffusion>0&&independent.densityScale==1,"scatter off");
    independent=evaluate(true,true,false,1,1,1,1,1,1);
    check(independent.scatter>0&&independent.diffusion==0,"diffusion off");
    independent=evaluate(true,true,true,1,1,1,1,0,0);
    check(independent.scatter==0&&independent.diffusion==0&&independent.densityScale==1,"zero sliders");
    for(int d=0;d<=10;++d)for(int f=0;f<=10;++f)for(int n=0;n<=10;++n){
        auto a=evaluate(true,true,true,d*.1f,f*.1f,n*.1f,1,2,2);
        check(a.scatter>=0&&a.scatter<=2&&a.diffusion>=0&&a.diffusion<=1.8f&&a.densityScale>=1&&a.densityScale<=1.8f,"bounded response");
        auto b=evaluate(true,true,true,d*.1f,f*.1f,n*.1f,.5f,2,2);
        check(b.scatter<=a.scatter&&b.diffusion<=a.diffusion&&b.densityScale<=a.densityScale,"shelter attenuation");
    }
    for(int q=-2;q<5;++q)check(candidates(q)>=4&&candidates(q)<=12&&rainSamples(q)>=1&&rainSamples(q)<=2,"quality bounds");
    auto invalid=evaluate(true,true,true,std::numeric_limits<float>::quiet_NaN(),0,0,1,1,1);
    check(invalid.scatter==0&&invalid.diffusion==0,"nonfinite input");
    doom_flash_t f={{0,0,32,128},1,0,0,0,{.3f,.6f,1.f,.35f},{12,1,0,0}};
    check(openAmount(f,32,0,32)>0,"front light");
    check(openAmount(f,-32,0,32)==0,"panel back face");
    check(openAmount(f,256,0,32)==0,"outside radius");
    check(close(openAmount(f,32,0,32),doom_flash_at(32,0,32,&f,nullptr)),"open CPU parity");
    doom_light_blocker_t blocker={{16,-32,16,32},{1,-1,0,0}};f.count=1;
    check(doom_flash_at(32,0,32,&f,&blocker)==0,"closed wall occlusion");
    blocker.opening[0]=-128;blocker.opening[1]=128;
    check(doom_flash_at(32,0,32,&f,&blocker)>0,"open portal");
    f.strength=0;check(openAmount(f,32,0,32)==0,"extinguished lamp");
    f.strength=1;f.direction[3]=.5f;check(openAmount(f,32,0,32)==0,"flashlight not counted twice");
    auto base=std::array<float,3>{.1f,.1f,.1f};
    check(coupleRain(base,{0,0,0})==base,"unlit rain unchanged");
    auto color=coupleRain(base,{.1f,.3f,.9f});check(color[2]>color[1]&&color[1]>color[0],"light hue preserved");
    color=coupleRain(base,{100,200,300});check(color[2]<=1&&color[0]>=0,"overlap bounded");
    std::cout<<"PASS: "<<checks<<" atmospheric policy checks\n";
}
