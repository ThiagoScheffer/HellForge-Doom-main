/* Included by p_mobj.c: no new translation unit or native save layout. */
#include "p_abyssal.h"
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "m_argv.h"
#include "../monsters/registry.h"

static const abyssal_definition_t abyssalDefs[] = {
    {ABYSSAL_DARK_LOST_SOUL,ABYSSAL_RARE,MT_SKULL,200,5,2,3,
     ABYSSAL_PREDATION|ABYSSAL_CONTACT_FIRE|ABYSSAL_EXPLOSIVE_IMMUNITY,"DARK LOST SOUL"},
    {ABYSSAL_GHOUL,ABYSSAL_LEGENDARY,MT_VILE,2800,1,1,1,ABYSSAL_MASS_RESURRECTION|ABYSSAL_PORTAL_SUMMONING|ABYSSAL_PITCH_TRAIL,"GHOUL"},
    {ABYSSAL_BLOODY_LOST_SOUL,ABYSSAL_COMMON,MT_SKULL,200,20,4,8,ABYSSAL_CORRUPTED_SHOT|ABYSSAL_CORRUPTED_BURN,"BLOODY LOST SOUL"},
    {ABYSSAL_HELL_REVENANT,ABYSSAL_LEGENDARY,MT_UNDEAD,1200,3,1,1,ABYSSAL_FURY|ABYSSAL_INFERNAL_SHOT,"HELL REVENANT"},
    {ABYSSAL_DEMON_MARINE,ABYSSAL_RARE,MT_SHOTGUY,240,8,2,2,ABYSSAL_MARINE_PLASMA,"DEMON MARINE"},
#include "../monsters/abaddon/definition.h"
#include "../monsters/azazel/definition.h"
#include "../monsters/blood_ghost/definition.h"
#include "../monsters/blot/definition.h"
#include "../monsters/carrionnette/definition.h"
#include "../monsters/fleshwizard/definition.h"
#include "../monsters/imptrite/definition.h"
#include "../monsters/slimeworm/definition.h"
#include "../monsters/smallrat/definition.h"
};
const abyssal_definition_t *P_AbyssalDefinition(int id) {
    size_t i;for(i=0;i<sizeof(abyssalDefs)/sizeof(abyssalDefs[0]);++i)if(abyssalDefs[i].id==id)return &abyssalDefs[i];return NULL;
}
enum { AB_RELEASES=3, AB_BURNS=64, AB_DELAY=58, AB_FEED=28, AB_COOLDOWN=210, AB_BURN=140, AB_SEARCH=18, AB_VISITS=64 };
typedef struct { mobj_t *corpse,*actor,*prey; unsigned id, pending, feed, cooldown, search, deflect; int feedHealth; } ab_release_t;
typedef struct { mobj_t *victim,*source; unsigned remaining,next; } ab_burn_t;
typedef struct { unsigned enabled,chance,limit,abilities; } ab_config_t;
static ab_config_t abRequested={0,5,2,7},abPolicy;
static ab_release_t abRelease[AB_RELEASES];
static ab_burn_t abBurn[AB_BURNS];
static unsigned abBurnCount,abReservations;
static uint32_t abRandom=1;
static int abLoadedValid;
static void amReset(void);
static void amMapReady(void);
static void amTick(void);
static void amForget(mobj_t *a);
static void amDied(mobj_t *a);
static int amId(const mobj_t *a);
static int amMaxHealth(const mobj_t *a);
static void amRegisterShot(mobj_t *source,mobj_t *shot);
static int amMovePercent(const mobj_t *a);
static void hxReset(void);
static void hxTick(void);
static void hxMapReady(void);
static void hxForget(mobj_t *a);
static void hxDied(mobj_t *a);
static int hxId(const mobj_t *a);
static int hxAbilities(const mobj_t *a);
static int hxMaxHealth(const mobj_t *a);
static int hxProfile(const mobj_t *a);
static int hxVisuals(void);
static void hxVisit(abyssal_visual_visit_t visit,void *data);
static int hxNightRequired(void);
static int hxMove(const mobj_t *a);
static void blReset(void);
static void blTick(void);
static void blForget(mobj_t *a);
static void blDied(mobj_t *a);
static int blId(const mobj_t *a);
static int blAbilities(const mobj_t *a);
static int blVisuals(void);
static void blVisit(abyssal_visual_visit_t visit,void *data);
static void blClearStatus(const mobj_t *a);
static void ghReset(void);
static void ghTick(void);
static void ghForget(mobj_t *a);
static void ghDied(mobj_t *a);
static int ghId(const mobj_t *a);
static int ghAbilities(const mobj_t *a);
static int ghHolding(const mobj_t *a);
static int ghVisuals(void);
static void ghVisit(abyssal_visual_visit_t visit,void *data);
static unsigned abClamp(int n,unsigned max){return n<0?0u:(unsigned)n>max?max:(unsigned)n;}
static int abCompatible(void){return !netgame&&!lan_session&&!deathmatch&&!demoplayback&&!demorecording&&!arcade_active;}
static int abEnabled(void){return abPolicy.enabled&&abCompatible();}
static int abLive(const mobj_t *a){return a&&a->thinker.function.acp1==(actionf_p1)P_MobjThinker&&a->health>0&&(a->flags&MF_SHOOTABLE);}
static int abMonster(const mobj_t *a){return abLive(a)&&(a->player||(a->flags&MF_COUNTKILL)||a->type==MT_SKULL);}
static ab_release_t *abFind(const mobj_t *a){unsigned i;if(!a||!abPolicy.enabled)return NULL;for(i=0;i<AB_RELEASES;++i)if(abRelease[i].actor==a)return &abRelease[i];return NULL;}
static unsigned abActive(void){unsigned i,n=0;for(i=0;i<AB_RELEASES;++i)if(abRelease[i].pending||abLive(abRelease[i].actor))++n;return n;}
static uint32_t abRoll(void){uint32_t x=abRandom;x^=x<<13;x^=x>>17;x^=x<<5;return abRandom=x?x:1;}
void P_AbyssalConfigure(int enabled,int chance,int activeLimit,int abilities){abRequested.enabled=!!enabled;abRequested.chance=abClamp(chance,20);abRequested.limit=abClamp(activeLimit,AB_RELEASES);if(!abRequested.limit)abRequested.limit=1;abRequested.abilities=(unsigned)abilities&7u;}
void P_AbyssalReset(void){memset(abRelease,0,sizeof(abRelease));memset(abBurn,0,sizeof(abBurn));abReservations=abBurnCount=0;abPolicy=abRequested;abPolicy.enabled=abPolicy.enabled&&abCompatible();abRandom=0x9e3779b9u^((uint32_t)gameepisode*0x85ebca6bu)^((uint32_t)gamemap*0xc2b2ae35u);if(!abRandom)abRandom=1;ghReset();blReset();hxReset();amReset();}
int P_AbyssalId(const mobj_t *a){ab_release_t *r=abFind(a);return r?(int)r->id:ghId(a)?ABYSSAL_GHOUL:blId(a)?ABYSSAL_BLOODY_LOST_SOUL:hxId(a)?hxId(a):amId(a);}
int P_AbyssalAbilities(const mobj_t *a){return abFind(a)?(int)abPolicy.abilities:ghId(a)?ghAbilities(a):blId(a)?blAbilities(a):hxId(a)?hxAbilities(a):amId(a)?P_AbyssalDefinition(amId(a))->abilities:0;}
int P_AbyssalImmune(const mobj_t *a,int explosive){return explosive&&abEnabled()&&((P_AbyssalAbilities(a)&ABYSSAL_EXPLOSIVE_IMMUNITY)||(P_AbyssalId(a)==ABYSSAL_AZAZEL&&P_AbyssalAzazelExplosiveResistance()));}
int P_AbyssalDeflect(mobj_t *a,int explosive){if(!P_AbyssalImmune(a,explosive))return 0;{ab_release_t *r=abFind(a);if(r)r->deflect=8;}return 1;}
int P_AbyssalHasVisuals(void){return abEnabled()&&(abReservations||abBurnCount||ghVisuals()||blVisuals()||hxVisuals());}
void P_AbyssalVisitVisuals(abyssal_visual_visit_t visit,void *data){unsigned i;if(!visit||!P_AbyssalHasVisuals())return;
    for(i=0;i<AB_RELEASES;++i){const ab_release_t *r=&abRelease[i];if(r->pending&&r->corpse)visit(r->corpse,AB_VIS_EMERGENCE,r->pending,data);
        if(abLive(r->actor)){visit(r->actor,AB_VIS_SOUL,r->feed,data);if(r->deflect)visit(r->actor,AB_VIS_DEFLECT,r->deflect,data);}}
    if(abBurnCount)for(i=0;i<AB_BURNS;++i)if(abBurn[i].victim)visit(abBurn[i].victim,AB_VIS_BURN,abBurn[i].remaining,data);
    ghVisit(visit,data);blVisit(visit,data);hxVisit(visit,data);
}
int P_AbyssalEmerging(const mobj_t *a){unsigned i;if(!a||!abEnabled())return 0;for(i=0;i<AB_RELEASES;++i)if(abRelease[i].corpse==a&&abRelease[i].pending)return abRelease[i].pending;return 0;}
int P_AbyssalBurning(const mobj_t *a){unsigned i;if(!a||!abEnabled()||!abBurnCount)return 0;for(i=0;i<AB_BURNS;++i)if(abBurn[i].victim==a)return abBurn[i].remaining;return 0;}
int P_AbyssalHolding(const mobj_t *a){ab_release_t *r=abFind(a);return abEnabled()&&((r&&r->feed&&abLive(a))||ghHolding(a));}
static void abCancel(ab_release_t *r){if(r->id){memset(r,0,sizeof(*r));--abReservations;}}
static void abDropBurn(ab_burn_t *b){if(b->victim){memset(b,0,sizeof(*b));--abBurnCount;}}
void P_AbyssalForget(mobj_t *a){unsigned i;if(!a)return;amForget(a);if(!abPolicy.enabled)return;ghForget(a);blForget(a);hxForget(a);for(i=0;i<AB_RELEASES;++i){ab_release_t *r=&abRelease[i];if(r->corpse==a){if(r->pending){abCancel(r);continue;}r->corpse=NULL;}if(r->actor==a){r->actor=NULL;r->feed=0;r->prey=NULL;}if(r->actor&&r->actor->target==a){r->actor->target=NULL;r->actor->threshold=0;}if(r->prey==a){r->prey=NULL;r->feed=0;r->cooldown=AB_COOLDOWN/3;}}
    if(abBurnCount)for(i=0;i<AB_BURNS;++i){if(abBurn[i].victim==a)abDropBurn(&abBurn[i]);else if(abBurn[i].source==a)abBurn[i].source=NULL;}
}
void P_AbyssalDied(mobj_t *a){unsigned i;if(!abEnabled()||!a)return;amDied(a);ghDied(a);blDied(a);hxDied(a);if(abBurnCount)for(i=0;i<AB_BURNS;++i)if(abBurn[i].victim==a)abDropBurn(&abBurn[i]);
    {ab_release_t *r=abFind(a);if(r){r->feed=0;r->prey=NULL;}}
    if(P_AbyssalId(a)||a->type!=MT_UNDEAD||(a->flags&MF_CORPSE)||abReservations>=AB_RELEASES||abActive()>=abPolicy.limit||!abPolicy.chance)return;
    for(i=0;i<AB_RELEASES;++i)if(abRelease[i].corpse==a)return;
    if(abRoll()%100u>=abPolicy.chance)return;
    for(i=0;i<AB_RELEASES;++i)if(!abRelease[i].id){abRelease[i].id=ABYSSAL_DARK_LOST_SOUL;abRelease[i].corpse=a;abRelease[i].pending=AB_DELAY;++abReservations;return;}
}
static int abOverlap(const mobj_t *a,const mobj_t *b){return (int64_t)a->z+a->height>b->z&&(int64_t)b->z+b->height>a->z;}
static int abPrey(const mobj_t *a){return abLive(a)&&a->type==MT_SKULL&&!P_AbyssalId(a);}
static int abNear(const mobj_t *a,const mobj_t *b,int extra){int64_t dx=(int64_t)a->x-b->x,dy=(int64_t)a->y-b->y,reach=(int64_t)a->radius+b->radius+(int64_t)extra*FRACUNIT;return llabs(dx)<reach&&llabs(dy)<reach&&abOverlap(a,b);}
int P_AbyssalContact(mobj_t *a,mobj_t *b){ab_release_t *r=abFind(a);if(!abEnabled()||!r||!abLive(a)||!(abPolicy.abilities&ABYSSAL_PREDATION)||r->cooldown||r->feed||!abPrey(b)||!abOverlap(a,b))return 0;
    r->prey=b;r->feed=AB_FEED;r->feedHealth=a->health;a->target=b;a->threshold=0;return 1;
}
void P_AbyssalIgnite(mobj_t *a,mobj_t *b){unsigned i;ab_burn_t *freeSlot=NULL;if(!abEnabled()||!(abPolicy.abilities&ABYSSAL_CONTACT_FIRE)||P_AbyssalId(a)!=ABYSSAL_DARK_LOST_SOUL||!abLive(a)||!abMonster(b)||(P_AbyssalId(b)==ABYSSAL_DARK_LOST_SOUL)||a==b||!abOverlap(a,b))return;
    if(b->player&&(b->player->cheats&CF_GODMODE||b->player->powers[pw_invulnerability]))return;
    blClearStatus(b);
    for(i=0;i<AB_BURNS;++i){ab_burn_t *s=&abBurn[i];if(s->victim==b){s->remaining=AB_BURN;s->source=a;return;}if(!s->victim&&!freeSlot)freeSlot=s;}
    if(freeSlot){*freeSlot=(ab_burn_t){b,a,AB_BURN,TICRATE};++abBurnCount;}
}
/* Query in nearest-cell rings, cap total visited actors (not just candidates). */
static mobj_t *abSearch(mobj_t *a){mobj_t *best=NULL;unsigned visited=0;int64_t bestD=(int64_t)384*384;int bx=(int)(((int64_t)a->x-bmaporgx)>>MAPBLOCKSHIFT),by=(int)(((int64_t)a->y-bmaporgy)>>MAPBLOCKSHIFT);int ring,x,y;
    for(ring=0;ring<=3&&visited<AB_VISITS;++ring)for(y=by-ring;y<=by+ring&&visited<AB_VISITS;++y)for(x=bx-ring;x<=bx+ring&&visited<AB_VISITS;++x){mobj_t *b;if(x<0||y<0||x>=bmapwidth||y>=bmapheight||(abs(x-bx)!=ring&&abs(y-by)!=ring))continue;
        for(b=blocklinks[(size_t)y*bmapwidth+x];b&&visited<AB_VISITS;b=b->bnext){int64_t dx,dy,d;++visited;if(!abPrey(b))continue;dx=((int64_t)b->x-a->x)/FRACUNIT;dy=((int64_t)b->y-a->y)/FRACUNIT;d=dx*dx+dy*dy;if(d<=bestD&&P_CheckSight(a,b)){bestD=d;best=b;}}
    }return best;
}
static void abReleasePrey(ab_release_t *r){if(r->actor&&r->actor->target==r->prey){r->actor->target=NULL;r->actor->threshold=0;}r->prey=NULL;r->feed=0;}
static int abSpawn(ab_release_t *r){mobj_t *c=r->corpse,*a;const abyssal_definition_t *def=P_AbyssalDefinition(r->id);int64_t z;if(!def||!c||c->health>0||!(c->flags&MF_CORPSE)||!c->subsector)return 0;
    {const mobjinfo_t *info=&mobjinfo[def->baseType];const unsigned required=MF_SOLID|MF_SHOOTABLE|MF_FLOAT|MF_NOGRAVITY;
    if((info->flags&required)!=required||(info->flags&(MF_NOCLIP|MF_NOSECTOR|MF_NOBLOCKMAP))||info->height<=0||info->radius<=0||info->spawnstate<=S_NULL||info->spawnstate>=NUMSTATES||info->seestate<=S_NULL||info->seestate>=NUMSTATES)return 0;}
    /* Fail closed rather than spawn inside a wall, a living actor or a low ceiling. */
    z=(int64_t)c->z+8*FRACUNIT;if(z<c->floorz)z=c->floorz;if(z>INT32_MAX||z<INT32_MIN||(int64_t)c->ceilingz-z<mobjinfo[def->baseType].height)return 0;
    a=P_SpawnMobj(c->x,c->y,(fixed_t)z,(mobjtype_t)def->baseType);
    a->flags|=MF_NOBLOOD;a->flags&=~(MF_COUNTKILL|MF_PICKUP|MF_SKULLFLY|MF_MISSILE|MF_NOCLIP);
    if(!P_TryMove(a,a->x,a->y)||a->z<a->floorz||(int64_t)a->z+a->height>a->ceilingz){P_RemoveMobj(a);return 0;}
    r->actor=a;a->health=def->health;a->angle=c->angle;a->reactiontime=0;
    /* Native look/chase logic still owns pursuit; first prey search is next tick. */
    return 1;
}
void P_AbyssalTick(void){unsigned i;if(!abEnabled())return;ghTick();blTick();hxTick();amTick();if(!abReservations&&!abBurnCount)return;
    for(i=0;i<AB_RELEASES;++i){ab_release_t *r=&abRelease[i];mobj_t *a=r->actor;
        if(r->pending){if(!r->corpse||r->corpse->health>0){abCancel(r);continue;}if(!--r->pending&&!abSpawn(r))abCancel(r);continue;}
        if(!abLive(a)){abReleasePrey(r);continue;}if(r->cooldown)--r->cooldown;if(r->deflect)--r->deflect;
        if(r->feed){mobj_t *b=r->prey;if(a->health<r->feedHealth||!abPrey(b)||!abNear(a,b,24)||!P_CheckSight(a,b)){abReleasePrey(r);r->cooldown=AB_COOLDOWN/3;continue;}
            P_FluidRemove(a);a->momx=a->momy=a->momz=0;
            if(!--r->feed){P_DamageMobj(b,a,a,b->health);if((b->health<=0||b->thinker.function.acv==(actionf_v)(-1))&&abLive(a)){const int max=P_AbyssalDefinition(ABYSSAL_DARK_LOST_SOUL)->health;a->health=a->health>max-25?max:a->health+25;}abReleasePrey(r);r->cooldown=AB_COOLDOWN;}continue;}
        if(!(abPolicy.abilities&ABYSSAL_PREDATION))continue;
        if(r->prey&&!abPrey(r->prey))abReleasePrey(r);
        if(r->search){--r->search;continue;}r->search=AB_SEARCH-1;
        if(!r->cooldown&&!(a->flags&MF_SKULLFLY)){mobj_t *b=abSearch(a);if(b){if(r->prey!=b)P_FluidRemove(a);r->prey=b;a->target=b;a->threshold=0;if(a->state==&states[a->info->spawnstate]||a->state==&states[S_SKULL_STND2])P_SetMobjState(a,(statenum_t)a->info->seestate);}else abReleasePrey(r);}
    }
    for(i=0;i<AB_BURNS;++i){ab_burn_t *s=&abBurn[i];mobj_t *v=s->victim;if(!v)continue;if(!abMonster(v)){abDropBurn(s);continue;}
        if(s->remaining)--s->remaining;if(s->next)--s->next;
        if(!s->next){s->next=TICRATE;P_DamageMobjAbyssal(v,s->source,3);}
        if(s->victim&&!s->remaining)abDropBurn(s);
    }
}

/* AB01 footer: fixed length, little endian fields; actor indices follow the
 * native thinker archive. Save policy is restored with a saved encounter. */
enum { AB_HEADER_WORDS=7, AB_RELEASE_WORDS=9, AB_BURN_WORDS=4,
       AB_BYTES=4*(AB_HEADER_WORDS+AB_RELEASES*AB_RELEASE_WORDS+AB_BURNS*AB_BURN_WORDS)+8 };
static void abPut(unsigned char **p,uint32_t n){int k;for(k=0;k<4;++k)*(*p)++=(unsigned char)(n>>(8*k));}
static uint32_t abGet(const unsigned char **p){const unsigned char *s=*p;*p+=4;return (uint32_t)s[0]|(uint32_t)s[1]<<8|(uint32_t)s[2]<<16|(uint32_t)s[3]<<24;}
static uint32_t abActorIndex(const mobj_t *a){thinker_t *t;uint32_t n=0;if(!a)return 0;for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker){++n;if((const mobj_t*)t==a)return n;}return 0;}
static mobj_t *abActorAt(uint32_t n){thinker_t *t;if(!n)return NULL;for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker&&!--n)return (mobj_t*)t;return NULL;}
static size_t abSaveLegacy(unsigned char *out){unsigned i;unsigned char *p=out;if(!abPolicy.enabled)return 0;if(!out)return AB_BYTES;abPut(&p,1);abPut(&p,abPolicy.enabled);abPut(&p,abPolicy.chance);abPut(&p,abPolicy.limit);abPut(&p,abPolicy.abilities);abPut(&p,abRandom);abPut(&p,abReservations);
    for(i=0;i<AB_RELEASES;++i){ab_release_t *r=&abRelease[i];abPut(&p,r->id);abPut(&p,abActorIndex(r->corpse));abPut(&p,abActorIndex(r->actor));abPut(&p,abActorIndex(r->prey));abPut(&p,r->pending);abPut(&p,r->feed);abPut(&p,r->cooldown);abPut(&p,r->search);abPut(&p,r->feed?(uint32_t)r->feedHealth:0);}
    for(i=0;i<AB_BURNS;++i){ab_burn_t *s=&abBurn[i];abPut(&p,abActorIndex(s->victim));abPut(&p,abActorIndex(s->source));abPut(&p,s->remaining);abPut(&p,s->next);}
    abPut(&p,AB_BYTES);memcpy(p,"AB01",4);return AB_BYTES;
}
static size_t abLoadLegacy(const unsigned char *data,size_t length){const unsigned char *p;unsigned i,j,reservations=0,burns=0;ab_config_t cfg;uint32_t rng,count;ab_release_t releases[AB_RELEASES]={0};ab_burn_t fire[AB_BURNS]={0};P_AbyssalReset();abLoadedValid=0;if(!data||length<8||memcmp(data+length-4,"AB01",4))return 0;
    p=data+length-8;if(abGet(&p)!=AB_BYTES||length<AB_BYTES)return 0;p=data+length-AB_BYTES;if(abGet(&p)!=1)return AB_BYTES;
    cfg.enabled=abGet(&p);cfg.chance=abGet(&p);cfg.limit=abGet(&p);cfg.abilities=abGet(&p);rng=abGet(&p);count=abGet(&p);
    if(cfg.enabled>1||cfg.chance>20||cfg.limit<1||cfg.limit>AB_RELEASES||cfg.abilities>7||!rng||count>AB_RELEASES)return AB_BYTES;
    for(i=0;i<AB_RELEASES;++i){ab_release_t *r=&releases[i];uint32_t c,a,b,h;r->id=abGet(&p);c=abGet(&p);a=abGet(&p);b=abGet(&p);r->pending=abGet(&p);r->feed=abGet(&p);r->cooldown=abGet(&p);r->search=abGet(&p);h=abGet(&p);r->feedHealth=(int32_t)h;
        r->corpse=abActorAt(c);r->actor=abActorAt(a);r->prey=abActorAt(b);
        if((r->id&&r->id!=ABYSSAL_DARK_LOST_SOUL)||r->pending>AB_DELAY||r->feed>AB_FEED||r->cooldown>AB_COOLDOWN||r->search>=AB_SEARCH||(c&&!r->corpse)||(a&&!r->actor)||(b&&!r->prey)||(!r->id&&(c||a||b||r->pending||r->feed||r->cooldown||r->search||h))||(r->corpse&&r->corpse->type!=MT_UNDEAD)||(r->actor&&r->actor->type!=MT_SKULL)||(r->prey&&r->prey->type!=MT_SKULL)||(r->pending&&(!r->corpse||r->actor))||(r->feed&&(!r->actor||!r->prey||h>(unsigned)abyssalDefs[0].health||!h)))return AB_BYTES;
        for(j=0;j<i;++j)if((r->actor&&r->actor==releases[j].actor)||(r->corpse&&r->corpse==releases[j].corpse))return AB_BYTES;reservations+=r->id!=0;
    }
    for(i=0;i<AB_BURNS;++i){ab_burn_t *s=&fire[i];uint32_t v=abGet(&p),a=abGet(&p);s->remaining=abGet(&p);s->next=abGet(&p);s->victim=abActorAt(v);s->source=abActorAt(a);
        if((v&&!s->victim)||(a&&!s->source)||s->remaining>AB_BURN||s->next>TICRATE||(v&&(!s->remaining||!s->next))||(!v&&(a||s->remaining||s->next)))return AB_BYTES;
        if(s->victim){if(!abMonster(s->victim))return AB_BYTES;for(j=0;j<i;++j)if(fire[j].victim==s->victim)return AB_BYTES;++burns;}
    }
    if(count!=reservations||(!cfg.enabled&&(count||burns))||!abCompatible())return AB_BYTES;
    {unsigned active=0;for(i=0;i<AB_RELEASES;++i){ab_release_t *r=&releases[i];if(r->pending||abLive(r->actor))++active;
        if(r->feed&&(!abLive(r->actor)||!abLive(r->prey)))return AB_BYTES;
        for(j=0;j<AB_RELEASES;++j)if(r->prey&&r->prey==releases[j].actor)return AB_BYTES;
    }if(active>cfg.limit)return AB_BYTES;}
    for(i=0;i<AB_BURNS;++i)if(fire[i].victim){int sourceOK=fire[i].source==NULL;
        for(j=0;j<AB_RELEASES;++j){if(fire[i].source&&fire[i].source==releases[j].actor)sourceOK=1;if(fire[i].victim==releases[j].actor)return AB_BYTES;}
        if(!sourceOK)return AB_BYTES;
    }
    abLoadedValid=1;abPolicy=cfg;abRandom=rng;abReservations=count;abBurnCount=burns;memcpy(abRelease,releases,sizeof(releases));memcpy(abBurn,fire,sizeof(fire));return AB_BYTES;
}

#include "p_abyssal_ghoul.inc"
#include "p_abyssal_bloody.inc"

#include "p_abyssal_harbingers.inc"
/* Existing supernatural reservations retain precedence over new corpse events. */
static int ldLegacyReserved(const mobj_t *a){unsigned i;
    for(i=0;i<AB_RELEASES;++i)if(abRelease[i].corpse==a)return 1;
    for(i=0;i<BL_RELEASES;++i)if(blRelease[i].corpse==a)return 1;
    return gh.decoration==a||(hx.corpse==a&&hx.decision==1&&!hx.spent);
}
#include "p_abyssal_modules.inc"
