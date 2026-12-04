/* Native scanner traversal callback tested with ordered synthetic intercepts.
 * P_PathTraverse and SOLID are stubs; this is not a map integration test. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "doomdef.h"
#include "doomstat.h"
#include "p_local.h"
#include "p_solid.h"
#include "r_main.h"
#include "p_inventory.h"
static int mode=2,solid,variant,loot;
static float solidFraction=1;
static sector_t a,b;
static subsector_t sub;
static side_t sideStorage[2];side_t *sides=sideStorage;
static intercept_t hits[3];static int hitCount;
int P_InventoryMode(const player_t *p){(void)p;return mode;}
int SV_Active(void){return solid;}
float SV_Trace(float x,float y,float z,float dx,float dy,float dz,float *point,int *owner){(void)x;(void)y;(void)z;(void)dx;(void)dy;(void)dz;assert(point==NULL&&owner==NULL);return solidFraction;}
fixed_t FixedMul(fixed_t x,fixed_t y){return (fixed_t)(((int64_t)x*y)>>FRACBITS);}
boolean P_PeekShotOrigin(mobj_t *m,fixed_t *x,fixed_t *y,fixed_t *z){(void)m;(void)x;(void)y;(void)z;return false;}
subsector_t *R_PointInSubsector(fixed_t x,fixed_t y){(void)x;(void)y;return &sub;}
boolean P_PathTraverse(fixed_t x,fixed_t y,fixed_t x2,fixed_t y2,int flags,traverser_t visit){(void)x;(void)y;(void)x2;(void)y2;assert(flags==(PT_ADDLINES|PT_ADDTHINGS));for(int i=0;i<hitCount;i++)if(!visit(&hits[i]))return false;return true;}
#include "p_abyssal.h"
#include "p_dropitems.h"
#include "p_ammunition.h"
int P_DropItemsScannerEnabled(void){return loot;}
int P_DropItemsOrigin(const mobj_t *m){return loot?ABYSSAL_GHOUL:0;}
int P_DropItemsHellfire(const mobj_t *m){return loot;}
int P_AbyssalId(const mobj_t *m){return variant?ABYSSAL_GHOUL:0;}
int P_AbyssalAbilities(const mobj_t *m){return variant?ABYSSAL_MASS_RESURRECTION:0;}
int P_AbyssalMaxHealth(const mobj_t *m){return variant?1400:0;}
const abyssal_definition_t *P_AbyssalDefinition(int id){static const abyssal_definition_t def={.id=ABYSSAL_GHOUL};return id==ABYSSAL_GHOUL?&def:NULL;}
int P_HellfireRemaining(const mobj_t *m){return 0;}
int P_HellfireBlind(const mobj_t *m){return 0;}
#include "p_inventory_scan.inc"
int main(void){
 mobj_t player={0},monster={0};player_t p={0};mobjinfo_t info={0};line_t wall={0};equipment_target_t out;
 a.ceilingheight=b.ceilingheight=128*FRACUNIT;sub.sector=&a;p.mo=&player;p.viewz=32*FRACUNIT;
 monster.health=42;monster.info=&info;monster.type=MT_TROOP;monster.flags=MF_COUNTKILL|MF_SHOOTABLE;monster.height=56*FRACUNIT;info.spawnhealth=60;
 hits[0]=(intercept_t){FRACUNIT/2,false,{.thing=&monster}};hitCount=1;
 assert(P_InventoryScan(&p,0,0,&out)&&out.health==42&&out.maxHealth==60&&out.type==MT_TROOP);
 monster.flags|=MF_SHADOW;assert(!P_InventoryScan(&p,0,0,&out));
 monster.type=MT_SHADOWS;assert(P_InventoryScan(&p,0,0,&out)&&out.type==MT_SHADOWS&&out.health==42);
 monster.flags&=~MF_SHOOTABLE;assert(!P_InventoryScan(&p,0,0,&out));monster.flags|=MF_SHOOTABLE;
 monster.type=MT_TROOP;monster.flags&=~MF_SHADOW;
 monster.health=0;assert(!P_InventoryScan(&p,0,0,&out));monster.health=42;
 mode=1;assert(!P_InventoryScan(&p,0,0,&out));mode=2;
 assert(!P_InventoryScan(&p,0,.3f,&out));
 hits[1]=hits[0];hits[0]=(intercept_t){FRACUNIT/4,true,{.line=&wall}};hitCount=2;
 wall.frontsector=&a;assert(!P_InventoryScan(&p,0,0,&out));
 wall.backsector=&b;wall.flags=ML_TWOSIDED;wall.sidenum[0]=0;wall.sidenum[1]=1;
 assert(P_InventoryScan(&p,0,0,&out));
 b.ceilingheight=16*FRACUNIT;assert(!P_InventoryScan(&p,0,0,&out));b.ceilingheight=128*FRACUNIT;
 sides[0].midtexture=1;assert(!P_InventoryScan(&p,0,0,&out));sides[0].midtexture=0;
 solid=1;solidFraction=.35f;assert(!P_InventoryScan(&p,0,0,&out));solidFraction=.9f;assert(P_InventoryScan(&p,0,0,&out));
 variant=1;assert(P_InventoryScan(&p,0,0,&out)&&out.abyssalId==ABYSSAL_GHOUL&&out.maxHealth==1400&&out.abyssalAbilities==ABYSSAL_MASS_RESURRECTION);variant=0;
 loot=1;monster.flags=MF_SPECIAL;monster.type=MT_MISC22;assert(P_InventoryScan(&p,0,0,&out)&&out.rewardOrigin==ABYSSAL_GHOUL&&out.rewardHellfire);loot=0;
 puts("PASS scanner traversal fixture: Spectre, Abyssal health, reward metadata, visible, hidden, dead, wrong mode, pitch, solid wall, open portal, closed portal, masked midtexture and SOLID cutoff");
}
