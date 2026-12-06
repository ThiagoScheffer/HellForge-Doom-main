#ifndef HELLFORGE_PERFORMANCE_ENGINE_H
#define HELLFORGE_PERFORMANCE_ENGINE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Exclusive wall-time buckets; order is also the schema-3 CSV order. */
#define HF_PERF_PHASES(X) \
 X(Input,input) X(Scheduler,scheduler) X(Network,network) X(Tic,tic) \
 X(World,world) X(Players,players) X(Thinkers,thinkers) X(Mobj,mobj) \
 X(AI,ai) X(Sight,sight) X(Collision,collision) \
 X(SolidTick,solid_tick) X(SolidSupport,solid_support) X(SolidSight,solid_sight) X(SolidTrace,solid_trace) X(SolidEdit,solid_edit) \
 X(Environment,environment) X(EnvActors,env_actors) X(EnvFluid,env_fluid) X(EnvBodies,env_bodies) X(EnvWeather,env_weather) X(EnvWear,env_wear) X(EnvBlood,env_blood) \
 X(PositionalAudio,positional_audio) X(Audio,audio) X(Ambience,ambience) X(Acoustics,acoustics) X(AudioLock,audio_lock) \
 X(Display,display) X(Renderer,renderer) X(GpuWait,gpu_wait) X(Trace,trace) X(MonsterFire,monster_fire)
#define HF_PERF_ENUM(a,b) HFPerf_##a,
typedef enum { HF_PERF_PHASES(HF_PERF_ENUM) HFPerf_Phases } HFPerfPhase;
#undef HF_PERF_ENUM
#define HF_PERF_COUNTERS(X) \
 X(Saturation,command_saturation) X(ThinkerVisits,thinker_visits) X(ActorVisits,actor_visits) \
 X(AISearch,ai_idle_checks) X(AIReuse,ai_idle_reuses) X(SightCalls,sight_calls) X(CollisionCalls,collision_calls) \
 X(SupportCalls,solid_support_calls) X(SupportHit,solid_support_hits) X(SupportMiss,solid_support_misses) \
 X(SolidSightCalls,solid_sight_calls) X(SolidSightHit,solid_sight_hits) X(SolidSightMiss,solid_sight_misses) \
 X(AudioLocks,audio_locks) X(GeometryMutations,geometry_mutations) X(MeshInvalidations,ray_mesh_invalidations) \
 X(LocalRayHit,srq_environment_local_hits) X(LocalRayInvalid,srq_environment_local_invalidations) \
 X(GlobalRayInvalid,srq_environment_global_invalidations) X(JournalOverflow,srq_environment_journal_overflows) \
 X(WearValidate,srq_wear_support_validations) X(WearReuse,srq_wear_support_reuses) \
 X(WearPortal,srq_wear_portal_calls) X(WearRunoff,srq_wear_runoff_calls) X(WearPuddle,srq_wear_puddle_calls) \
 X(WearRoof,srq_wear_roof_calls) X(WearLeak,srq_wear_leak_calls) X(WearWindow,srq_wear_window_calls) \
 X(SightBuilds,srq_sight_mesh_builds) X(AdaptiveBuilds,srq_adaptive_mesh_builds) X(MeshFallbacks,srq_mesh_budget_fallbacks) \
 X(MonsterFireQueries,monster_fire_queries) X(MonsterFireCells,monster_fire_cells) X(MonsterFireCandidates,monster_fire_candidates) \
 X(MonsterFireBlockedStart,monster_fire_blocked_starts) X(MonsterFireBlockedLaunch,monster_fire_blocked_launches) \
 X(MonsterFireStartDeferred,monster_fire_start_deferred) X(MonsterFireLaunchDeferred,monster_fire_launch_deferred) \
 X(MonsterFireBudget,monster_fire_budget_exhaustions) X(MonsterFireUnsupported,monster_fire_unsupported) \
 X(MonsterFireReuse,monster_fire_group_reuses) X(MonsterFireRetry,monster_fire_retry_deferrals) \
 X(MonsterFireGroupOverflow,monster_fire_group_overflows) X(MonsterFireReposition,monster_fire_repositions) \
 X(MonsterFireBlockedHitscan,monster_fire_blocked_hitscan)
#define HF_PERF_ENUM(a,b) HFCount_##a,
typedef enum { HF_PERF_COUNTERS(HF_PERF_ENUM) HFCount_Count } HFPerfCounter;
#undef HF_PERF_ENUM
/* Supplemental ray metrics overlap exclusive phases; never sum into frame time. */
#define HF_RAY_CALLERS(X) X(Other,other) X(Gameplay,gameplay) X(Projectile,projectile) X(Wear,wear) X(Weather,weather) X(Window,window) X(Blood,blood) X(Spray,spray) X(Flashlight,flashlight) X(Light,light) X(Camera,camera) X(Sight,sight)
#define HF_RAY_ENUM(a,b) HFRay_##a,
typedef enum { HF_RAY_CALLERS(HF_RAY_ENUM) HFRay_Count } HFRayCaller;
#undef HF_RAY_ENUM
typedef struct {
 uint64_t totalNs,volumeNs,buildNs,traversalNs;
 uint64_t volumeMisses,volumeEvictions,meshHits,meshMisses,meshBuilds,meshEvictions;
 unsigned resultHit,resultMiss;
} HFRaySample;
/* Main-thread only. Audio callback and renderer workers must not call these. */
typedef struct {
 uint64_t (*begin)(unsigned);
 void (*end)(uint64_t);
 void (*count)(unsigned,uint64_t);
 void (*schedule)(int,int,int);
 int detailed;
 void (*ray)(unsigned,const HFRaySample*);
} HFPerfHooks;
extern const HFPerfHooks *hf_perf_hooks;
static inline uint64_t HFPerf_Begin(unsigned phase) {
 return hf_perf_hooks ? hf_perf_hooks->begin(phase) : 0;
}
static inline uint64_t HFPerf_BeginDetail(unsigned phase) {
 return hf_perf_hooks && hf_perf_hooks->detailed ? hf_perf_hooks->begin(phase) : 0;
}
static inline void HFPerf_End(uint64_t token) { if(token && hf_perf_hooks) hf_perf_hooks->end(token); }
static inline void HFPerf_Count(unsigned counter) { if(hf_perf_hooks) hf_perf_hooks->count(counter,1); }
static inline void HFPerf_CountMany(unsigned counter,uint64_t amount) { if(hf_perf_hooks) hf_perf_hooks->count(counter,amount); }
static inline void HFPerf_Schedule(int real,int available,int requested) {
 if(hf_perf_hooks) hf_perf_hooks->schedule(real,available,requested);
}
#define HF_PERF_CALL(phase,expr) do { uint64_t hf_token=HFPerf_Begin(HFPerf_##phase); expr; HFPerf_End(hf_token); } while(0)
#ifdef __cplusplus
}
struct HFPerfScope {
 uint64_t token;
 explicit HFPerfScope(unsigned phase,bool detail=false):token(detail?HFPerf_BeginDetail(phase):HFPerf_Begin(phase)){}
 ~HFPerfScope(){HFPerf_End(token);}
 HFPerfScope(const HFPerfScope&)=delete;
 HFPerfScope& operator=(const HFPerfScope&)=delete;
};
#endif
#endif
