#include "../platform/sky_polish_rules.h"
#include "../platform/audio/wind_ambience_rules.h"
#include "../platform/settings_layout.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
using namespace doom_cycle;
using namespace doom3d;
static void check(bool c){if(!c)std::abort();}
static bool near(float a,float b,float eps=1e-6f){return std::abs(a-b)<eps;}
int main(){
    unsigned phases=0,winds=0;
    for(int e=0;e<8;++e)for(int model=0;model<3;++model)for(bool enabled:{false,true}){
        Environment env=Environment(e);
        State prev=evaluate(true,env,86399,model);applyMoon(prev,env,enabled);
        for(int t=0;t<86400;++t){
            State base=evaluate(true,env,t,model),s=base;
            applyMoon(s,env,enabled);
            float w=lunarWeight(s,env,enabled);
            check(s.day==base.day&&s.ambient==base.ambient&&s.sky==base.sky);
            check(w>=0&&w<=1&&s.energy>=0&&s.energy<=1&&s.diffuse>=0&&s.diffuse<=1);
            check(std::abs(s.energy-prev.energy)<.002f&&std::abs(s.tint[0]-prev.tint[0])<.002f);
            check(std::abs(s.diffuse-prev.diffuse)<.002f);
            if(!enabled||hell(env)||env==Environment::Unknown){check(w==0&&s.energy==base.energy&&s.diffuse==base.diffuse&&s.tint==base.tint);}
            if(s.active&&!hell(env)&&enabled&&s.day==0){check(near(s.energy,.28f)&&near(s.diffuse,.20f)&&w==1);}
            if(s.day==1)check(w==0&&duskStyle(s)==0&&s.energy==1);
            const auto disc=discMix(s.day,.8f,w);
            check(disc.gain>=0&&disc.gain<=1.1f&&disc.moonShare>=0&&disc.moonShare<=1);
            check(near(disc.gain*disc.moonShare,.95f*w));
            check(near(disc.gain*(1-disc.moonShare),.8f*s.day));
            check(duskStyle(s)>=0&&duskStyle(s)<=1);
            prev=s;++phases;
        }
    }
    for(unsigned seed=0;seed<128;++seed){
        float prev=WindAmbience_Gain(1,seed,0,35,0);
        for(int tic=0;tic<35*180;++tic){
            float calm=WindAmbience_Gain(1,seed,tic,35,0);
            float rain=WindAmbience_Gain(1,seed,tic,35,.5f);
            check(calm>=.07999f&&calm<=.60001f&&rain>=calm&&rain<=1);
            check(near(WindAmbience_Gain(1,seed,tic,35,1),1));
            check(WindAmbience_Gain(0,seed,tic,35,.5f)==1);
            check(std::abs(calm-prev)<.002f);prev=calm;++winds;
        }
    }
    check(encodeCycleMoon(0)==0&&encodeCycleMoon(1)==3);
    for(float w:{1e-10f,1e-8f,1e-6f,.001f,.5f,1.f}) {
        float packed=encodeCycleMoon(w);check(packed>=2.f&&packed<=3.f&&std::abs((packed-2.f)-w)<3e-7f);
    }
    struct Row{const char* key;const char* from;const char* old;const char* tab;const char* page;};
    Row rows[]={
        {"moonlight","Lighting","Baked light","Atmosphere","Day & night / sky"},
        {"doom2_sky_variant","Lighting","Baked light","Atmosphere","Day & night / sky"},
        {"mars_sky","Lighting","Baked light","Atmosphere","Day & night / sky"},
        {"sun_disc","Atmosphere","Air","Atmosphere","Day & night / sky"},
        {"atmospheric_clock","Atmosphere","Weather and wear","Atmosphere","Day & night / sky"},
        {"atmospheric_cycle_minutes","Atmosphere","Weather and wear","Atmosphere","Day & night / sky"},
        {"sun_shadows","Lighting","Baked light","Lighting","Natural light"},
        {"sky_light","Lighting","Baked light","Lighting","Natural light"},
        {"sun_shafts","Atmosphere","Air","Lighting","Natural light"},
        {"window_light","Lighting","Baked light","Lighting","Natural light"},
        {"bounce_light","Lighting","Baked light","Lighting","Global illumination"},
        {"baked_occlusion","Lighting","Baked light","Lighting","Global illumination"},
        {"lighting_model","Lighting","Baked light","Lighting","Global illumination"},
        {"baked_lights","Lighting","Baked light","Lighting","Global illumination"},
        {"eye_adaptation","Lighting","Live light","Lighting","Optical effects"},
        {"optical_bloom","Textures","Glow","Lighting","Optical effects"},
        {"dynamic_wind_ambience","Sound","Made-up sounds","Audio","Ambience"},
        {"ambience","Sound","Made-up sounds","Audio","Ambience"},
        {"fog","Atmosphere","Air","Atmosphere","Air & particles"},
        {"dust_motes","Atmosphere","Air","Atmosphere","Air & particles"},
        {"rain_detail","Atmosphere","Weather and wear","Atmosphere","Weather"},
        {"enhanced_invisibility","Monster AI","Navigation","Monsters","AI"},
        {"future_setting","Unknown","Future","Unknown","Future"}
    };
    std::vector<OptionTab> registry;
    std::set<std::string> seen;
    int value=7;
    for(auto r:rows){Option o{};o.key=r.key;o.title=r.key;o.flag=&value;auto pair=settingLocation(o,r.from,r.old);
        check(!strcmp(pair.first,r.tab)&&!strcmp(pair.second,r.page));registry.push_back({r.from,{{r.old,{o}}},{}});}
    auto layout=settingsLayout(std::move(registry));
    for(auto &tab:layout)for(auto &page:tab.pages)for(auto &section:page.sections)for(auto &o:section.options){
        check(o.flag==&value&&seen.insert(o.key).second);
        if(!strcmp(page.title,"Day & night / sky"))check(!strcmp(section.options.front().key,"atmospheric_clock"));
    }
    check(seen.size()==sizeof(rows)/sizeof(rows[0]));
    std::printf("%u moon/clock phases, %u wind samples, %zu layout routes passed\n",phases,winds,seen.size());
}
