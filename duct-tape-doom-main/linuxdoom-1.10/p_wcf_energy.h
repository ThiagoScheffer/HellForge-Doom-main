#ifndef P_WCF_ENERGY_H
#define P_WCF_ENERGY_H
#include "p_weapon_categories.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { WCF_ARC_LIVE=1,WCF_ARC_IMPACT,WCF_NULL_FIELD,WCF_NULL_MISS };
typedef struct {fixed_t x,y,z;} wcf_energy_point;
typedef struct {int kind,age,power,radius;wcf_energy_point a,b,previousA,previousB;} wcf_energy_visual;
int P_WcfEnergySelected(const player_t *p);
void P_WcfEnergyCancelInput(void);
void P_WcfEnergyPlayerTick(player_t *p);
void P_WcfEnergyTick(void);
extern int p_wcf_spatial_tracking;
void P_WcfSpatialMoved(mobj_t *actor);
const char *P_WcfEnergySprite(const player_t *p);
int P_WcfEnergyCharge(const player_t *p);
/* -1: holstered/inactive; 0..100: charge; 101..108: discharge fade. */
int P_WcfNullLight(const player_t *p);
/* Direct hit only during the scoped native NullPoint trace. */
int P_WcfNullTraceDamage(const mobj_t *source,const mobj_t *target,int damage);
int P_WcfNullTraceActive(const mobj_t *source);
void P_WcfEnergyVisit(void (*visit)(const wcf_energy_visual *,void *),void *opaque);
void P_WcfEnergyTrace(mobj_t *source,mobj_t *hit,fixed_t x,fixed_t y,fixed_t z,fixed_t ex,fixed_t ey,fixed_t ez,int contact);
void P_WcfEnergyDeath(mobj_t *source,mobj_t *target);
int P_WcfEnergyDissolving(const mobj_t *a);
float P_WcfEnergyDissolve(const mobj_t *a);
/* ArcWire thermal contacts are native bounded records, independent of Hellfire. */
typedef struct {float localX,localY,height;int age,gib;} wcf_arc_body;
typedef struct {int line,side,section,age;fixed_t x,y,relativeZ,halfWidth;} wcf_arc_wall;
int P_WcfArcBody(const mobj_t *a,wcf_arc_body *out);
int P_WcfArcThermalContact(const mobj_t *source,const mobj_t *target);
int P_WcfArcGibDeath(const mobj_t *source,const mobj_t *target);
void P_WcfArcForgetBody(const mobj_t *a);
void P_WcfArcVisitWalls(void (*visit)(const wcf_arc_wall *,void *),void *opaque);
void P_WcfArcVisitBodies(void (*visit)(const mobj_t *,const wcf_arc_body *,void *),void *opaque);
extern void (*R_ArcWireGib)(const mobj_t *,fixed_t,fixed_t,fixed_t);
void P_WcfEnergyForget(mobj_t *a);
void P_WcfEnergyReset(void);
size_t P_WcfEnergySave(unsigned char *out);
size_t P_WcfEnergyLoad(const unsigned char *data,size_t len);
#ifdef __cplusplus
}
#endif
#endif
