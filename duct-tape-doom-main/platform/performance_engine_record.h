#ifndef HELLFORGE_PERFORMANCE_ENGINE_RECORD_H
#define HELLFORGE_PERFORMANCE_ENGINE_RECORD_H
#include "performance_engine.h"
#include <array>
#include <cstddef>
#include <algorithm>
#include <limits>
namespace doom3d::performance {
struct RayFrame {
 std::array<float,HFRay_Count> callerMs{};
 std::array<uint32_t,HFRay_Count> callerCalls{};
 float volumeMs=0,buildMs=0,traversalMs=0,coldMs=0,warmMs=0,maxMs=0;
 uint32_t volumeMisses=0,volumeEvictions=0,meshHits=0,meshMisses=0,meshBuilds=0,meshEvictions=0,resultHits=0,resultMisses=0;
};
struct EngineFrame {
    RayFrame ray{};
    std::array<float,HFPerf_Phases> exclusive{};
    std::array<uint32_t,HFCount_Count> counters{};
    int realTics=-1,availableTics=-1,requestedTics=-1;
    uint32_t executedTics=0;
    float totalTic=0,maxTic=0,unattributed=0;
    bool valid=false,detailed=false;
};
/* Clock injection keeps accounting testable without SDL, GPU, or the game.
   All operations are on the main thread. Scopes may cross presentation marks;
   the top of stack owns each elapsed slice exactly once. */
class EngineRecorder {
    struct Scope {unsigned phase;uint64_t token,start;};
    std::array<Scope,64> stack{};
    std::size_t depth=0;
    uint64_t nextToken=0,last=0,anchor=0;
    bool anchored=false,healthy=true,detail=false;
    std::array<uint64_t,HFPerf_Phases> ns{};
    EngineFrame pending{};
    uint64_t totalTicNs=0,maxTicNs=0;
    static float ms(uint64_t n){return float(double(n)/1000000.0);}
    void charge(uint64_t now){
        if(now<last){healthy=false;return;}
        if(depth)ns[stack[depth-1].phase]+=now-last;
        last=now;
    }
    void clear(){ns.fill(0);pending={};totalTicNs=maxTicNs=0;healthy=true;}
    static void increment(uint32_t &n){if(n!=std::numeric_limits<uint32_t>::max())++n;}
public:
    void reset(uint64_t now,bool detailed){depth=0;last=anchor=now;anchored=false;detail=detailed;clear();}
    uint64_t begin(unsigned phase,uint64_t now){
        if(phase>=HFPerf_Phases||depth==stack.size()){healthy=false;return 0;}
        charge(now);
        const uint64_t token=++nextToken;
        stack[depth++]={phase,token,now};return token;
    }
    void end(uint64_t token,uint64_t now){
        if(!token||!depth||stack[depth-1].token!=token){
            // A settings/boundary reset intentionally discards older scopes.
            // A live non-LIFO token indicates an instrumentation defect.
            for(std::size_t i=0;i<depth;++i)if(stack[i].token==token){healthy=false;depth=0;last=now;break;}
            return;
        }
        charge(now);const Scope s=stack[--depth];
        if(s.phase==HFPerf_Tic){
            increment(pending.executedTics);
            if(now>=s.start){totalTicNs+=now-s.start;maxTicNs=std::max(maxTicNs,now-s.start);}
        }
    }
    void count(unsigned counter,uint64_t amount=1){if(counter<HFCount_Count){auto& n=pending.counters[counter];n+=uint32_t(std::min(amount,uint64_t(std::numeric_limits<uint32_t>::max()-n)));}}
    void ray(unsigned caller,const HFRaySample& sample){
        if(!detail||caller>=HFRay_Count)return;
        auto& r=pending.ray;
        auto add=[](uint32_t& n,uint64_t v){n+=uint32_t(std::min(v,uint64_t(std::numeric_limits<uint32_t>::max()-n)));};
        add(r.callerCalls[caller],1);r.callerMs[caller]+=ms(sample.totalNs);
        r.volumeMs+=ms(sample.volumeNs);r.buildMs+=ms(sample.buildNs);r.traversalMs+=ms(sample.traversalNs);
        if(sample.volumeMisses||sample.meshMisses)r.coldMs+=ms(sample.totalNs);else r.warmMs+=ms(sample.totalNs);
        r.maxMs=std::max(r.maxMs,ms(sample.totalNs));
        add(r.volumeMisses,sample.volumeMisses);add(r.volumeEvictions,sample.volumeEvictions);
        add(r.meshHits,sample.meshHits);add(r.meshMisses,sample.meshMisses);add(r.meshBuilds,sample.meshBuilds);add(r.meshEvictions,sample.meshEvictions);
        add(r.resultHits,sample.resultHit);add(r.resultMisses,sample.resultMiss);
    }
    void schedule(int real,int available,int requested){pending.realTics=real;pending.availableTics=available;pending.requestedTics=requested;}
    EngineFrame snapshot(uint64_t now){
        charge(now);EngineFrame f=pending;f.detailed=detail;
        uint64_t sum=0;
        for(std::size_t i=0;i<ns.size();++i){sum+=ns[i];f.exclusive[i]=ms(ns[i]);}
        f.totalTic=ms(totalTicNs);f.maxTic=ms(maxTicNs);
        f.valid=anchored&&healthy&&now>=anchor&&sum<=now-anchor;
        if(f.valid)f.unattributed=ms(now-anchor-sum);
        // An entire completed tic must belong to this interval. Normal gameplay
        // does not present from inside a tic; mark nested loading/wipes invalid.
        bool splitTic=false;
        for(std::size_t i=0;i<depth;++i)if(stack[i].phase==HFPerf_Tic){splitTic=true;stack[i].start=now;}
        if(splitTic)f.valid=false;
        anchor=last=now;anchored=true;clear();
        if(splitTic)healthy=false; // also reject the interval containing the partial completion
        return f;
    }
};
} // namespace doom3d::performance
#endif
