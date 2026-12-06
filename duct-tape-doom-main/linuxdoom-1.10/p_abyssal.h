#ifndef P_ABYSSAL_H
#define P_ABYSSAL_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct mobj_s;
/* Stable serialized IDs: never renumber. Rarity is encounter policy, not a stat multiplier. */
enum { ABYSSAL_NONE=0, ABYSSAL_DARK_LOST_SOUL=1, ABYSSAL_GHOUL=2, ABYSSAL_BLOODY_LOST_SOUL=3, ABYSSAL_HELL_REVENANT=4, ABYSSAL_DEMON_MARINE=5, ABYSSAL_ABADDON=6, ABYSSAL_AZAZEL=7, ABYSSAL_BLOOD_GHOST=8, ABYSSAL_BLOT=9, ABYSSAL_CARRIONNETTE=10, ABYSSAL_FLESHWIZARD=11, ABYSSAL_IMPTRITE=12, ABYSSAL_SLIMEWORM=13, ABYSSAL_SMALLRAT=14 };
enum { ABYSSAL_MODULE_FIRST=ABYSSAL_ABADDON, ABYSSAL_MODULE_LAST=ABYSSAL_SMALLRAT };
enum { ABYSSAL_COMMON=0, ABYSSAL_RARE, ABYSSAL_UNIQUE, ABYSSAL_LEGENDARY };
enum { ABYSSAL_PREDATION=1, ABYSSAL_CONTACT_FIRE=2, ABYSSAL_EXPLOSIVE_IMMUNITY=4, ABYSSAL_MASS_RESURRECTION=8, ABYSSAL_PORTAL_SUMMONING=16, ABYSSAL_PITCH_TRAIL=32, ABYSSAL_CORRUPTED_SHOT=64, ABYSSAL_CORRUPTED_BURN=128, ABYSSAL_FURY=256, ABYSSAL_INFERNAL_SHOT=512, ABYSSAL_MARINE_PLASMA=1024, ABYSSAL_MODULE_BARRAGE=2048, ABYSSAL_MODULE_REGEN=4096 };
typedef struct { int id, rarity, baseType, health, chance, activeLimit, mapLimit, abilities; const char *name; } abyssal_definition_t;
const abyssal_definition_t *P_AbyssalDefinition(int id);
/* External modules are admitted only after renderer-side resource validation. */
void P_AbyssalAzazelConfigure(int nightOnly,int explosive);
int P_AbyssalAzazelNightRequired(void);
int P_AbyssalAzazelExplosiveResistance(void);
void P_AbyssalModulesConfigure(unsigned available,int abaddonChance,int azazelChance);
int P_AbyssalModuleAvailable(int id);
int P_AbyssalModuleImplemented(int id);
void P_AbyssalModuleChance(int id,int chance);
void P_AbyssalModuleCleanup(void);
/* Negative for non-ghost/living actors; age in simulation tics otherwise. */
int P_AbyssalGhostMeltAge(const struct mobj_s *actor);
/* Simulation-tic lighting probe: >0 dark, 0 lit, <0 unavailable. */
extern int (*P_AbyssalDarkSite)(int32_t x,int32_t y,int32_t z,int night);
int P_AbyssalSupportSpeed(const struct mobj_s *actor);
int P_AbyssalSupportDamage(const struct mobj_s *actor,int damage);
int P_AbyssalModuleChase(struct mobj_s *actor);
int P_AbyssalModuleAcidHit(struct mobj_s *shot,struct mobj_s *victim,int damage);
int P_AbyssalModuleEmergence(const struct mobj_s *actor);
void P_AbyssalDeathOutcome(struct mobj_s *actor,struct mobj_s *killer,int gibbed);
int P_AbyssalModuleAssetPath(int id,char *out,size_t capacity);
int P_AbyssalModuleOriginal(const struct mobj_s *actor);
int P_AbyssalModuleAdditional(const struct mobj_s *actor);
int P_AbyssalModuleSpeciesMatch(const struct mobj_s *source,const struct mobj_s *victim,int stockMatch);
int P_AbyssalModuleAttack(struct mobj_s *actor);
const char *P_AbyssalModuleSound(const struct mobj_s *actor,int sound);
void P_AbyssalModulePain(struct mobj_s *actor);
/* Returns module artwork ID and logical frame (including projectile frames). */
int P_AbyssalModuleFrame(const struct mobj_s *actor,int *frame);

void P_AbyssalConfigure(int enabled,int chance,int activeLimit,int abilities);
void P_AbyssalReset(void);
void P_AbyssalHellConfigure(int enabled,int chanceTenths,int healthPercent,int fury,int radius,int speedPercent);
void P_AbyssalMarineConfigure(int enabled,int chance,int limit,int health,int rainPercent);
int P_AbyssalRainRequired(void);
void P_AbyssalRain(int percent);
int P_AbyssalReplacement(const struct mobj_s *actor);
int P_AbyssalFurious(const struct mobj_s *actor);
void P_AbyssalFuryTarget(struct mobj_s *actor);
int P_AbyssalStateTics(const struct mobj_s *actor,int state,int tics);
int P_AbyssalMarineAttack(struct mobj_s *actor);
int P_AbyssalMarineCanAttack(const struct mobj_s *actor);
void P_AbyssalMarineArt(struct mobj_s *actor,int state);
int P_AbyssalHellAttack(struct mobj_s *actor);
void P_AbyssalRegisterVariantShot(struct mobj_s *source,struct mobj_s *shot);

void P_AbyssalBloodyConfigure(int enabled,int chance,int limit,int speedPercent,int abilities);
void P_AbyssalNight(int night);
int P_AbyssalNightRequired(void);
void P_AbyssalEnvironment(int night,unsigned millis,int mode);
int P_AbyssalRestoredClock(unsigned *millis);
int P_AbyssalMovePercent(const struct mobj_s *actor);
int P_AbyssalBloodAttack(struct mobj_s *actor);
int P_AbyssalRegisterBloodShot(struct mobj_s *actor,struct mobj_s *shot);
int P_AbyssalBloodProjectile(const struct mobj_s *shot);
int P_AbyssalBloodHit(struct mobj_s *shot,struct mobj_s *victim);
void P_AbyssalBloodImpact(struct mobj_s *shot);
int P_AbyssalCorrupted(const struct mobj_s *actor);
unsigned P_AbyssalCorruptionSerial(const struct mobj_s *actor);

void P_AbyssalGhoulConfigure(int enabled,int chanceTenths,int healthPercent,int abilities,int raiseSeconds,int summonSeconds);
void P_AbyssalMapReady(void);
int P_AbyssalSummoned(const struct mobj_s *actor);
int P_AbyssalMaxHealth(const struct mobj_s *actor);
int P_AbyssalGhoulChase(struct mobj_s *actor);
int P_AbyssalCanRaise(const struct mobj_s *actor);
int P_AbyssalRaiseCorpse(struct mobj_s *actor);
int P_AbyssalRaiseCorpseIfClear(struct mobj_s *actor);
int P_AbyssalVisualProfile(const struct mobj_s *actor);
void P_AbyssalGhoulFire(struct mobj_s *actor,struct mobj_s *fire);
typedef void (*abyssal_pitch_visit_t)(int32_t x,int32_t y,int32_t z,int age,unsigned angle,void *data);
void P_AbyssalVisitPitch(abyssal_pitch_visit_t visit,void *data);
void P_AbyssalVisitCorruption(abyssal_pitch_visit_t visit,void *data);
int P_AbyssalId(const struct mobj_s *actor);
int P_AbyssalAbilities(const struct mobj_s *actor);
int P_AbyssalBurning(const struct mobj_s *actor);
int P_AbyssalEmerging(const struct mobj_s *actor);
int P_AbyssalImmune(const struct mobj_s *actor,int explosive);
int P_AbyssalHolding(const struct mobj_s *actor);
void P_AbyssalDied(struct mobj_s *actor);
void P_AbyssalForget(struct mobj_s *actor);
/* Called only by the native skull collision branch; no nested spatial queries. */
int P_AbyssalContact(struct mobj_s *actor,struct mobj_s *victim);
void P_AbyssalIgnite(struct mobj_s *actor,struct mobj_s *victim);
void P_AbyssalTick(void);
void P_DamageMobjAbyssal(struct mobj_s *victim,struct mobj_s *source,int damage);
int P_AbyssalDeflect(struct mobj_s *actor,int explosive);
enum { AB_VIS_SOUL=1, AB_VIS_EMERGENCE=2, AB_VIS_BURN=3, AB_VIS_DEFLECT=4, AB_VIS_GHOUL=5, AB_VIS_GHOUL_WAKE=6, AB_VIS_RITUAL=7, AB_VIS_PORTAL=8, AB_VIS_CRIMSON_FIRE=9, AB_VIS_BLOODY=10, AB_VIS_BLOODY_WAKE=11, AB_VIS_BLOOD_SHOT=12, AB_VIS_CORRUPTED=13, AB_VIS_HELL=14, AB_VIS_HELL_PORTAL=15, AB_VIS_FURY=16, AB_VIS_MARINE=17, AB_VIS_HELL_SHOT=18, AB_VIS_MARINE_SHOT=19 };
typedef void (*abyssal_visual_visit_t)(const struct mobj_s *,int kind,int ticks,void *);
/* Visit active module bodies and Abaddon projectiles; presentation only. */
void P_AbyssalVisitModuleLights(abyssal_visual_visit_t visit,void *data);
int P_AbyssalHasVisuals(void);
void P_AbyssalVisitVisuals(abyssal_visual_visit_t visit,void *data);
size_t P_AbyssalSave(unsigned char *out);
size_t P_AbyssalLoad(const unsigned char *data,size_t length);
#ifdef __cplusplus
}
#endif
#endif
