#include "performance_trace.h"
#include <SDL3/SDL.h>
#include <cassert>
#include <cmath>
#include <cstring>
#include <numeric>
using namespace doom3d::performance;
extern "C" {const HFPerfHooks *hf_perf_hooks=nullptr;}
extern "C" void test_c_tic(void);
constexpr uint64_t M=1000000;
static uint64_t now=1000*M;
extern "C" void test_advance(unsigned ms){now+=ms*M;}
// Test doubles are used ONLY in the host-side export test, never in engine builds.
uint64_t SDL_GetTicksNS(){return now;}
bool SDL_GetCurrentTime(SDL_Time *t){*t=1796539565139573500LL;return true;}
int SDL_GetVersion(){return 3000000;}
const char *SDL_GetPlatform(){return "test";}
bool SDL_OpenURL(const char*){return true;}
bool SDL_ShowSimpleMessageBox(unsigned,const char*,const char*,void*){return true;}
static void near(float a,float b){assert(std::abs(a-b)<.0001f);}
static void accounting(const EngineFrame &f,float interval){
    assert(f.valid);near(std::accumulate(f.exclusive.begin(),f.exclusive.end(),f.unattributed),interval);
}
static void unit(){
    EngineRecorder r;
    r.reset(0,true);
    auto display=r.begin(HFPerf_Display,0);
    auto renderer=r.begin(HFPerf_Renderer,2*M);
    assert(!r.snapshot(10*M).valid);
    auto trace=r.begin(HFPerf_Trace,10*M);
    r.end(trace,13*M);r.end(renderer,14*M);r.end(display,15*M);
    auto audio=r.begin(HFPerf_Audio,15*M);
    auto lock=r.begin(HFPerf_AudioLock,16*M);r.end(lock,24*M);r.end(audio,25*M);
    r.schedule(2,2,2);
    for(int i=0;i<2;++i){
        auto tic=r.begin(HFPerf_Tic,(26+i*10)*M);
        auto world=r.begin(HFPerf_World,(27+i*10)*M);
        auto ai=r.begin(HFPerf_AI,(28+i*10)*M);r.count(HFCount_AISearch);r.end(ai,(31+i*10)*M);
        r.end(world,(33+i*10)*M);r.end(tic,(34+i*10)*M);
    }
    HFRaySample ray{};ray.totalNs=3*M;ray.volumeNs=M;ray.buildNs=M;ray.traversalNs=M;ray.meshBuilds=1;ray.meshMisses=1;ray.volumeMisses=1;
    r.ray(HFRay_Wear,ray);ray={};ray.totalNs=M;ray.resultHit=1;r.ray(HFRay_Wear,ray);
    auto f=r.snapshot(50*M);accounting(f,40);
    near(f.exclusive[HFPerf_Trace],3);near(f.exclusive[HFPerf_Renderer],1);
    near(f.exclusive[HFPerf_Display],1);near(f.exclusive[HFPerf_AudioLock],8);near(f.exclusive[HFPerf_Audio],2);
    near(f.exclusive[HFPerf_AI],6);near(f.exclusive[HFPerf_World],6);near(f.exclusive[HFPerf_Tic],4);
    near(f.totalTic,16);near(f.maxTic,8);assert(f.executedTics==2&&f.requestedTics==2&&f.counters[HFCount_AISearch]==2);
    near(f.ray.callerMs[HFRay_Wear],4);near(f.ray.coldMs,3);near(f.ray.warmMs,1);near(f.ray.maxMs,3);
    assert(f.ray.callerCalls[HFRay_Wear]==2&&f.ray.meshBuilds==1&&f.ray.resultHits==1);
    f=r.snapshot(51*M);accounting(f,1);near(f.unattributed,1);assert(f.executedTics==0&&f.requestedTics==-1&&f.ray.callerCalls[HFRay_Wear]==0);
    // Reset while scopes are open; stale tokens must not corrupt new scopes.
    auto stale=r.begin(HFPerf_Display,51*M);r.reset(52*M,false);
    auto live=r.begin(HFPerf_Renderer,53*M);r.end(stale,54*M);r.end(live,55*M);
    assert(!r.snapshot(56*M).valid);f=r.snapshot(57*M);accounting(f,1);assert(!f.detailed);
    // A tic crossing a presentation mark is invalid on both sides.
    auto tic=r.begin(HFPerf_Tic,57*M);assert(!r.snapshot(58*M).valid);
    r.end(tic,59*M);assert(!r.snapshot(60*M).valid);accounting(r.snapshot(61*M),1);
    // Overflow, non-LIFO scopes and backwards clocks must not be reported as valid.
    r.reset(0,true);r.snapshot(0);uint64_t tokens[64];for(auto &t:tokens)t=r.begin(HFPerf_Display,0);
    assert(!r.begin(HFPerf_Display,0));assert(!r.snapshot(M).valid);
    for(int i=63;i>=0;--i)r.end(tokens[i],M);
    accounting(r.snapshot(2*M),1);
    auto first=r.begin(HFPerf_Display,2*M);r.begin(HFPerf_Renderer,2*M);r.end(first,3*M);
    assert(!r.snapshot(4*M).valid);r.begin(HFPerf_Display,3*M);assert(!r.snapshot(5*M).valid);
}
static Frame emit(float interval,unsigned state=0,unsigned level=1){
    Frame f;f.time=now;f.interval=interval;f.outside=interval;f.hasView=true;
    f.level=level;f.state=state;f.width=f.outputWidth=640;f.height=f.outputHeight=480;
    std::strcpy(f.map,"MAP14");captureEngineFrame(f);submit(f,false);return f;
}
static void integration(){
    assert(!hf_perf_hooks);test_c_tic();assert(!HFPerf_Begin(HFPerf_Tic));
    Config cfg;cfg.autoExport=false;configure(true,cfg,1,"performance_trace 1\n");
    identify("vulkan","test","fifo",1);assert(hf_perf_hooks&&hf_perf_hooks->detailed);
    test_advance(16);assert(!emit(16).engine.valid);
    // 100 ms peak: 80 ms audio lock, two completed tics, 10 ms renderer.
    {HFPerfScope audio(HFPerf_Audio);HFPerfScope lock(HFPerf_AudioLock);test_advance(80);HFPerf_Count(HFCount_AudioLocks);}
    HFPerf_Schedule(2,2,2);test_c_tic();test_c_tic();
    {HFPerfScope render(HFPerf_Renderer);test_advance(10);}
    auto f=emit(100);accounting(f.engine,100);assert(f.engine.executedTics==2);near(f.engine.totalTic,10);
    // A second incident after a transition: 2 tics, 90 ms combined environmental work.
    boundary(now,"test_boundary");test_advance(16);assert(!emit(16).engine.valid);
    HFPerf_Schedule(2,2,2);
    for(int i=0;i<2;i++){HFPerfScope tic(HFPerf_Tic);HFPerfScope env(HFPerf_Environment);test_advance(45);}
    {HFPerfScope render(HFPerf_Renderer);test_advance(10);}
    HFRaySample sample{};sample.totalNs=3*M;sample.volumeNs=M;sample.buildNs=M;sample.traversalNs=M;
    sample.volumeMisses=1;sample.meshMisses=1;sample.meshBuilds=1;sample.resultMiss=1;
    hf_perf_hooks->ray(HFRay_Wear,&sample);HFPerf_CountMany(HFCount_MeshInvalidations,17);
    HFPerf_CountMany(HFCount_LocalRayHit,42);HFPerf_CountMany(HFCount_WearReuse,12);
    HFPerf_CountMany(HFCount_SightBuilds,4);HFPerf_CountMany(HFCount_MeshFallbacks,7);
    f=emit(100);accounting(f.engine,100);assert(f.engine.executedTics==2);near(f.engine.totalTic,90);
    // Change to basic; missing detailed stages are blank, not fabricated zeros.
    cfg.detailed=false;configure(true,cfg,2,"performance_trace_detail 0\n");
    assert(hf_perf_hooks&&!hf_perf_hooks->detailed&&!HFPerf_BeginDetail(HFPerf_AI));
    test_advance(16);assert(!emit(16).engine.valid);test_c_tic();test_advance(11);f=emit(16);accounting(f.engine,16);
    assert(!f.engine.detailed);
    suspendEngine(true);assert(!hf_perf_hooks);test_advance(500);suspendEngine(false);
    assert(hf_perf_hooks);test_advance(16);assert(!emit(16).engine.valid);
    test_advance(16);accounting(emit(16).engine,16);
    configure(false,cfg,3,"performance_trace 0\n");assert(!hf_perf_hooks);
    assert(exportReport());shutdown();assert(!hf_perf_hooks);
}
int main(){unit();integration();}
