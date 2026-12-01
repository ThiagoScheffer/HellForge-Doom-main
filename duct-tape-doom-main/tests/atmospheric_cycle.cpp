#include "../platform/atmospheric_cycle.h"
#include "../platform/night_stars.h"
#include "../platform/optical_exposure.h"
#include "../platform/atmospheric_exposure.h"
#include "../platform/atmospheric_skylight.h"
#include <cstdio>
#include <cstdlib>
using namespace doom_cycle;
static void check(bool ok) {if(!ok){std::fputs("atmospheric-cycle regression failed\n",stderr);std::abort();}}
static bool near(double a,double b,double eps=1e-5){return std::abs(a-b)<eps;}
static void bounds(const State &s) {
    for(float v:{s.day,s.energy,s.diffuse,s.ambient,s.sky,s.tint[0],s.tint[1],s.tint[2]})check(std::isfinite(v)&&v>=0&&v<=1.00001f);
}
int main(){
    unsigned phases=0,fronts=0,entries=0;unsigned long long intervals=0;
    for(int e=0;e<8;++e)for(int m=0;m<3;++m){
        auto env=Environment(e);auto before=evaluate(true,env,86399,m);
        for(int t=0;t<86400;++t){
            const auto s=evaluate(true,env,t,m),off=evaluate(false,env,t,m);
            bounds(s);check(!off.active&&off.day==1&&off.energy==1&&off.sky==1&&off.ambient==1&&off.diffuse==1);
            check(std::abs(s.energy-before.energy)<.001f&&std::abs(s.sky-before.sky)<.001f);
            check(std::abs(s.tint[1]-before.tint[1])<.001f);before=s;++phases;
            if(e){check(s.active);if(t<18000||t>=72000){check(near(s.energy,hell(env)?.2:0));check(s.diffuse>0);check(near(s.ambient,hell(env)?std::max(.2f,nightRetention(m)):nightRetention(m)));}if(t>=28800&&t<=61200)check(s.energy==1&&s.diffuse==1&&s.ambient==1&&s.sky==1);}
        }
    }
    unsigned starCases=0;
    for(int e=0;e<8;++e)for(int art=0;art<8;++art)for(int model=0;model<3;++model)
        for(int hour=0;hour<24;++hour)for(bool open:{false,true})for(bool enabled:{false,true}) {
            const auto env=Environment(e),sky=Environment(art);
            auto s=evaluate(enabled,env,hour*3600.,model);
            const float clear=nightStarVisibility(s,env,sky,open,0,0);
            check(clear>=0&&clear<=1);
            if(!enabled||env!=sky||!livingWeather(env)||(!open&&env!=Environment::City)||s.day>=.12f)check(clear==0);
            else if(s.day==0)check(clear==1);
            float previous=clear;
            for(int i=0;i<=100;++i) {
                float v=nightStarVisibility(s,env,sky,open,0,i/100.f);
                check(v>=0&&v<=previous+1e-6f);previous=v;
                check(nightStarVisibility(s,env,sky,open,.025f,i/100.f)==0);
                ++starCases;
            }
            check(previous==0);
        }
    std::printf("%u night-star eligibility/weather cases passed\n",starCases);
    for(int minutes=6;minutes<=60;++minutes){
        Clock c;const int total=minutes*60*35;
        for(int i=0;i<total;++i)c.tick(float(minutes));
        check(std::abs(difference(c.phase,43200.))<.0001);check(std::abs(difference(c.sample(1),c.phase))<.0001);
        auto prev=c.phase;c.tick(float(minutes+1));check(std::abs(difference(c.phase,prev)-secondsPerTic(float(minutes+1)))<.0001);
    }
    LocalClock l;l.read(86399);l.advance(.25);l.read(0);for(int i=0;i<8;++i)l.advance(.25);check(l.phase<3.);
    l.read(43200);for(int i=0;i<120;++i)l.advance(.25);check(std::abs(difference(l.target,l.phase))<.001);
    for(uint32_t seed=0;seed<1000;++seed){
        Front f;f.reset(seed,false);Front repeat;repeat.reset(seed,false);check(near(f.wait,repeat.wait));check(f.wait>=60&&f.wait<=240);check(f.severity>=.30&&f.severity<=1);
        const double start=f.wait,build=f.build,wet=f.wet,peak=f.peak,fade=f.fade,clear=f.clear;
        f.age=start+build*.5;auto a=f.sample();check(a.cloud>0&&a.rain==0);
        f.age=start+build+wet+peak*.5;a=f.sample();check(near(a.rain,f.severity)&&a.cloud>0&&a.wind>0);
        f.age=start+build+wet+peak+fade+clear*.5;a=f.sample();check(a.rain==0&&a.cloud>0);
        f.age=0;Weather previous{};
        for(double t=0;t<start+build+wet+peak+fade+clear;t+=.25){
            auto w=f.sample();for(float x:{w.cloud,w.rain,w.wind})check(x>=0&&x<=1&&std::isfinite(x));
            check(std::abs(w.cloud-previous.cloud)<.035f&&std::abs(w.rain-previous.rain)<.035f&&std::abs(w.wind-previous.wind)<.035f);
            check(coverage(w.cloud,w.rain,0)>=w.cloud);previous=w;f.tick(.25);++intervals;
        }
        Front entry;entry.reset(seed,true);if(entry.age>entry.wait)++entries;++fronts;
    }
    check(entries>240&&entries<360);
    check(livingWeather(Environment::Phobos)&&livingWeather(Environment::Starport)&&livingWeather(Environment::City));
    for(auto e:{Environment::Deimos,Environment::Inferno,Environment::E4,Environment::BloodHell,Environment::Unknown})check(!livingWeather(e));
    for(int model=0;model<3;++model)for(int fps:{30,60,120,144}){
        doom3d::SmoothExposure e;float adapted=-1;
        for(int i=0;i<fps*10;++i){float v=e.step(i<fps?.1f:.8f,1.f/fps,model,false,0.f);check(v<=1.06251f&&v>=.59999f);float c=doom3d::atmosphericExposureStep(i<fps?.1f:.8f,1.f/fps,adapted,model,false,0.f);check(c<=1.06251f&&c>=.59999f);}
    }
    std::printf("%u phase samples; %u fronts; %llu weather intervals; %u randomized map entries; clock/exposure passed\n",phases,fronts,intervals,entries);
}
