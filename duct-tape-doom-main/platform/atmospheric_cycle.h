#ifndef HELLFORGE_ATMOSPHERIC_CYCLE_H
#define HELLFORGE_ATMOSPHERIC_CYCLE_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Presentation only: no gameplay RNG, native actor state or bake inputs.
namespace doom_cycle {
constexpr double daySeconds=86400.0;
constexpr float hellPeakBoost=1.20f; // Artistic peak relative to the existing eclipse.
enum class Environment { Unknown, Phobos, Deimos, Inferno, E4, Starport, City, BloodHell };
inline constexpr bool hell(Environment e) {return e==Environment::Inferno||e==Environment::BloodHell;}
inline constexpr bool livingWeather(Environment e) {return e==Environment::Phobos||e==Environment::Starport||e==Environment::City;}
inline float smooth(float x) {x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);}
inline double wrap(double s) {if(!std::isfinite(s))return 43200.;s=std::fmod(s,daySeconds);return s<0?s+daySeconds:s;}
inline double difference(double target,double from) {return std::remainder(target-from,daySeconds);}
inline float daylight(double second) {
    const double h=wrap(second)/3600.;
    if(h<5.||h>=20.)return 0.f;
    if(h<8.)return smooth(float((h-5.)/3.));
    if(h<=17.)return 1.f;
    return 1.f-smooth(float((h-17.)/3.));
}
inline constexpr float mix(float a,float b,float t) {return a+(b-a)*t;}
inline constexpr float nightRetention(int model) {return model==2?.05f:model==1?.18f:.35f;}
struct State {
    bool active=false;
    float day=1.f,energy=1.f,diffuse=1.f,ambient=1.f,sky=1.f;
    std::array<float,3> tint{1,1,1};
};
inline State evaluate(bool active,Environment e,double second,int model) {
    if(!active||e==Environment::Unknown)return {};
    State s;s.active=true;s.day=daylight(second);
    const bool red=hell(e);
    s.energy=mix(red?.20f:0.f,1.f,s.day);
    s.diffuse=mix(red?.22f:.07f,1.f,s.day);
    s.ambient=mix(red?std::max(.20f,nightRetention(model)):nightRetention(model),1.f,s.day);
    s.sky=mix(red?.22f:.10f,1.f,s.day);
    const float twilight=4.f*s.day*(1.f-s.day);
    std::array<float,3> night={.64f,.78f,1.f},dusk={1.f,.72f,.46f};
    if(e==Environment::Deimos) {night={.57f,.76f,1.f};dusk={.88f,.84f,1.f};}
    if(e==Environment::Starport||e==Environment::City||e==Environment::E4)night={.83f,.72f,.68f};
    if(red) {night={1.f,.55f,.65f};dusk={1.f,.72f,.62f};}
    for(int c=0;c<3;++c)s.tint[c]=mix(mix(night[c],1.f,s.day),dusk[c],twilight*.65f);
    return s;
}
inline double secondsPerTic(float minutes,int rate=35) {
    if(!std::isfinite(minutes))minutes=12.f;
    return daySeconds/(std::clamp(double(minutes),6.,60.)*60.*std::max(1,rate));
}
struct Clock {
    double phase=43200.,previous=43200.;
    void tick(float minutes,int rate=35) {previous=phase;phase=wrap(phase+secondsPerTic(minutes,rate));}
    double sample(double fraction) const {return wrap(previous+difference(phase,previous)*std::clamp(fraction,0.,1.));}
};
// Smooth a sampled wall clock without replaying skipped hours (DST/manual
// clock changes). The first valid sample initializes directly.
struct LocalClock {
    double phase=43200.,target=43200.;bool valid=false;
    void read(double second) {target=wrap(second);if(!valid){phase=target;valid=true;}}
    void advance(double dt) {
        if(!valid||!std::isfinite(dt))return;
        dt=std::clamp(dt,0.,.25);
        phase=wrap(phase+dt);target=wrap(target+dt);
        phase=wrap(phase+difference(target,phase)*(-std::expm1(-dt/1.5)));
    }
};
inline uint32_t hash(uint32_t h) {h=(h^(h>>16))*0x7feb352du;h=(h^(h>>15))*0x846ca68bu;return h^(h>>16);}
inline float random01(uint32_t h) {return float(hash(h)&0xffffffu)/16777216.f;}
struct Weather {float cloud=0,rain=0,wind=0,severity=0;};
struct Front {
    double age=0,wait=0,build=0,wet=0,peak=0,fade=0,clear=0;
    float severity=0;uint32_t seed=0,event=0;bool initialized=false;
    double duration() const {return build+wet+peak+fade+clear;}
    void next() {
        const uint32_t h=hash(seed+(++event)*0x9e3779b9u);
        auto r=[&](uint32_t n){return random01(h+n*0x85ebca6bu);};
        age=0;wait=60.+180.*r(1);build=15.+15.*r(2);wet=15.+10.*r(3);
        peak=30.+60.*r(4);fade=20.+20.*r(5);clear=20.+20.*r(6);
        severity=.30f+.70f*r(7);
    }
    void reset(uint32_t value,bool entry) {
        *this={};seed=value;initialized=true;next();
        // A random map may already be within a front; no forced thunder.
        if(entry&&random01(seed^0xb86c529du)<.30f)
            age=wait+duration()*random01(seed^0xf45210a3u);
    }
    Weather sample() const {
        if(!initialized||age<=wait)return {};
        const double t=age-wait;
        const double rainEnd=build+wet+peak+fade;
        const float cloud=smooth(float(t/build))*(1.f-smooth(float((t-rainEnd)/clear)));
        const float rain=smooth(float((t-build)/wet))*(1.f-smooth(float((t-build-wet-peak)/fade)));
        const float wind=smooth(float(t/(build+wet)))*(1.f-smooth(float((t-build-wet-peak)/(fade+clear))));
        return {cloud*mix(.65f,1.f,severity),rain*severity,wind*severity,severity};
    }
    void tick(double dt=1./35.) {if(!initialized||!std::isfinite(dt)||dt<=0)return;age+=std::min(dt,1.);if(age>=wait+duration())next();}
};
inline float coverage(float cloud,float rain,float curtain) {return std::clamp(std::max({cloud,rain,curtain}),0.f,1.f);}
inline float weatherAmbient(float cloud) {return 1.f-.38f*std::clamp(cloud,0.f,1.f);}
}
#endif
