/* HELLFORGE native external monster modules. No external script execution.
 * Records are deliberately bounded and do not alter mobj_t or native states. */

#include <math.h>
extern boolean P_CheckMeleeRange(mobj_t *actor);
enum { AM_COUNT=2, AM_SHOTS=32, AM_PORTAL=3*TICRATE, AM_REGEN=8*TICRATE };
typedef struct { mobj_t *actor,*corpse,*portal; unsigned decided,spent,pending,attack,regen,active; fixed_t x,y,z; } am_record_t;
typedef struct { mobj_t *actor; unsigned id,profile; } am_shot_t;
static am_record_t amRecords[AM_COUNT];
static am_shot_t amShots[AM_SHOTS];
static unsigned amAvailable,amRequested[AM_COUNT],amChance[AM_COUNT];
static uint32_t amRng;
static int amAzazelNightOnly,amAzazelExplosive;
void P_AbyssalAzazelConfigure(int nightOnly,int explosive){amAzazelNightOnly=!!nightOnly;amAzazelExplosive=!!explosive;}
int P_AbyssalAzazelNightRequired(void){return amAzazelNightOnly&&P_AbyssalModuleAvailable(ABYSSAL_AZAZEL);}
int P_AbyssalAzazelExplosiveResistance(void){return amAzazelExplosive;}

static void ldReset(void),ldMapReady(void),ldTick(void),ldForget(mobj_t *a);
static int ldId(const mobj_t *a),ldAttack(mobj_t *a),ldFrame(const mobj_t *a,int *frame);
static const char *ldSound(const mobj_t *a,int sound);
static size_t amLegacySave(unsigned char *out);
static size_t amLegacyLoad(const unsigned char *data,size_t length);
int P_AbyssalModuleImplemented(int id){const hf_monster_package_t *d=HF_MonsterPackage(id);return d&&d->implemented;}

static int amSlot(int id){return id==ABYSSAL_ABADDON?0:id==ABYSSAL_AZAZEL?1:-1;}
static unsigned amBit(int id){return P_AbyssalModuleImplemented(id)?1u<<id:0;}
int P_AbyssalModuleAvailable(int id){return !!(amAvailable&amBit(id));}
int P_AbyssalModuleAssetPath(int id,char *out,size_t cap){const hf_monster_package_t *d=HF_MonsterPackage(id);int arg,len;
    if(!d||!out||!cap)return 0;arg=M_CheckParm("-monsters-root");
    if(!arg)arg=M_CheckParm("-wcf-root"); /* same parent as the bundled weapons folder */
    if(arg){if(arg+1>=myargc||myargv[arg+1][0]=='-')return 0;len=snprintf(out,cap,"%s/%s",myargv[arg+1],d->archive);}
    else len=snprintf(out,cap,"%s",d->archive);return len>=0&&(size_t)len<cap;}
void P_AbyssalModulesConfigure(unsigned available,int abaddonChance,int azazelChance){
    amAvailable=available&HF_MonsterImplementedMask();amRequested[0]=abClamp(abaddonChance,100);amRequested[1]=abClamp(azazelChance,100);
}
static uint32_t amRoll(void){uint32_t x=amRng;x^=x<<13;x^=x>>17;x^=x<<5;return amRng=x?x:1;}
static void amReset(void){memset(amRecords,0,sizeof amRecords);memset(amShots,0,sizeof amShots);memcpy(amChance,amRequested,sizeof amChance);amRng=abRandom^UINT32_C(0x78653ab1);if(!amRng)amRng=1;ldReset();}
static int amIndex(const mobj_t *a){int i;if(a)for(i=0;i<AM_COUNT;++i)if(amRecords[i].actor==a)return i;return -1;}
static int amId(const mobj_t *a){int i=amIndex(a);return i>=0&&amRecords[i].active?ABYSSAL_ABADDON+i:ldId(a);}
static int amMaxHealth(const mobj_t *a){const abyssal_definition_t *d=P_AbyssalDefinition(amId(a));return d?d->health:a&&a->info?a->info->spawnhealth:0;}
int P_AbyssalModuleOriginal(const mobj_t *a){return amIndex(a)==0;}
int P_AbyssalModuleAdditional(const mobj_t *a){return amIndex(a)==1||ldId(a)!=0;}
static int amMovePercent(const mobj_t *a){const hf_monster_package_t *d=HF_MonsterPackage(amId(a));return d&&a->info&&a->info->speed>0?(int)(100*d->speed/a->info->speed):100;}
int P_AbyssalModuleSpeciesMatch(const mobj_t *source,const mobj_t *victim,int stockMatch){int s=amId(source),v=amId(victim);return source==victim||(s||v?s==v:stockMatch);}
static int amHostValid(int id){const abyssal_definition_t *d=P_AbyssalDefinition(id);const mobjinfo_t *info=&mobjinfo[d->baseType];
    /* Keep stock collision dimensions and state chains, fail closed on altered state families. */
    return info->spawnhealth>0&&info->radius>0&&info->height>0&&info->speed>0&&
        (info->flags&(MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL))==(MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL)&&
        !(info->flags&(MF_NOCLIP|MF_NOSECTOR|MF_NOBLOCKMAP|MF_MISSILE|MF_SKULLFLY))&&
        (id==ABYSSAL_ABADDON?((info->flags&(MF_FLOAT|MF_NOGRAVITY))==(MF_FLOAT|MF_NOGRAVITY)&&info->spawnstate==S_HEAD_STND&&info->seestate==S_HEAD_RUN1&&info->missilestate==S_HEAD_ATK1&&info->deathstate==S_HEAD_DIE1):
         (!(info->flags&(MF_FLOAT|MF_NOGRAVITY))&&info->spawnstate==S_BOSS_STND&&info->seestate==S_BOSS_RUN1&&info->missilestate==S_BOSS_ATK1&&info->deathstate==S_BOSS_DIE1));}
static int amAllowed(int i){int id=ABYSSAL_ABADDON+i;return abEnabled()&&amChance[i]&&P_AbyssalModuleAvailable(id)&&amHostValid(id);}
static int amOriginal(const mobj_t *a,int type){return a&&a->type==type&&(a->flags&MF_COUNTKILL)&&
    (a->spawnpoint.type==mobjinfo[type].doomednum||ED_IsOriginal(a))&&!(a->flags&(MF_ARENA|MF_ARENAOLD))&&!ED_IsAdditional(a)&&!P_AbyssalId(a)&&!P_AbyssalSummoned(a);}
static void amMapReady(void){thinker_t *t;mobj_t *pick=NULL;unsigned count=0;am_record_t *r=&amRecords[0];
    ldMapReady();if(!amAllowed(0)||r->decided)return;r->decided=1;
    if(amRoll()%100>=amChance[0])return;
    for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker){mobj_t *a=(mobj_t*)t;
        if(amOriginal(a,MT_HEAD)&&abLive(a)&&!a->target&&a->health==a->info->spawnhealth&&a->z>=a->floorz&&(int64_t)a->z+a->height<=a->ceilingz){if(amRoll()%++count==0)pick=a;}}
    if(pick){r->actor=pick;r->active=r->spent=1;pick->health=amMaxHealth(pick);}
}
static void amDied(mobj_t *a){am_record_t *r=&amRecords[1];
    if(!amAllowed(1)||(amAzazelNightOnly&&!blNight)||r->decided||!amOriginal(a,MT_BRUISER)||(a->flags&MF_CORPSE))return;
    /* Episode finales and commercial MAP07 are conservatively excluded. */
    if((gamemode!=commercial&&(gamemap==8||gamemap==9))||(gamemode==commercial&&gamemap==7))return;
    r->decided=1;if(amRoll()%100>=amChance[1])return;r->corpse=a;r->pending=AM_PORTAL;
}
static void amForget(mobj_t *a){int i;if(!a)return;ldForget(a);for(i=0;i<AM_COUNT;++i){am_record_t *r=&amRecords[i];
    if(r->actor==a){r->actor=NULL;r->active=0;}if(r->corpse==a){r->corpse=NULL;r->pending=0;}if(r->portal==a)r->portal=NULL;}
    for(i=0;i<AM_SHOTS;++i){if(amShots[i].actor==a)memset(&amShots[i],0,sizeof amShots[i]);
        else if(amShots[i].actor){if(amShots[i].actor->target==a)amShots[i].actor->target=NULL;if(amShots[i].actor->tracer==a)amShots[i].actor->tracer=NULL;}}}
/* Bounded steering on the existing white-missile actor, with no new thinkers.
 * Its native momentum, angle and target/tracer are saved by the base engine. */
static void amSteer(mobj_t *shot){mobj_t *dest;uint32_t delta;const uint32_t step=ANG45/15;
    double speed,rad,dx,dy,dist,want;
    if(!shot||!(shot->flags&MF_MISSILE)||!abLive(shot->tracer))return;dest=shot->tracer;
    delta=R_PointToAngle2(shot->x,shot->y,dest->x,dest->y)-shot->angle;
    if(delta>0x80000000u)shot->angle-=((uint32_t)(0u-delta)<step?(uint32_t)(0u-delta):step);
    else shot->angle+=delta<step?delta:step;
    speed=hypot((double)shot->momx,shot->momy);if(speed<1.||speed>128.*FRACUNIT)return;
    rad=shot->angle*(6.283185307179586/4294967296.0);shot->momx=(fixed_t)(speed*cos(rad));shot->momy=(fixed_t)(speed*sin(rad));
    dx=(double)dest->x-shot->x;dy=(double)dest->y-shot->y;dist=hypot(dx,dy);if(dist<speed)dist=speed;
    want=((double)dest->z+dest->height*.5-shot->z)*speed/dist;
    if(want>speed)want=speed;if(want<-speed)want=-speed;
    if(want>shot->momz+FRACUNIT*.125)shot->momz+=FRACUNIT/8;
    else if(want<shot->momz-FRACUNIT*.125)shot->momz-=FRACUNIT/8;else shot->momz=(fixed_t)want;
}
static void amTick(void){am_record_t *r=&amRecords[1];int i;
    ldTick();for(i=0;i<AM_SHOTS;++i)if(amShots[i].id==ABYSSAL_AZAZEL&&amShots[i].actor&&amShots[i].actor->type==MT_HEADSHOT)amSteer(amShots[i].actor);for(i=0;i<AM_COUNT;++i)if(amRecords[i].regen)--amRecords[i].regen;
    if(!r->pending)return;
    if(!amAllowed(1)||(amAzazelNightOnly&&!blNight)||!ghPresent(r->corpse)||r->corpse->health>0||!(r->corpse->flags&MF_CORPSE)){r->pending=0;r->corpse=NULL;return;}
    if(r->pending==AM_PORTAL){if(!ghChoosePosition(MT_BRUISER,r->corpse,NULL,&r->x,&r->y,&r->z)){r->pending=0;r->corpse=NULL;return;}
        r->portal=P_SpawnMobj(r->x,r->y,r->z,MT_TFOG);if(r->portal)S_StartSound(r->portal,sfx_telept);}
    if(!--r->pending){mobj_t *a=ghSpawnAt(MT_BRUISER,r->x,r->y,r->z,r->corpse,NULL);r->spent=1;r->corpse=NULL;
        if(a){r->actor=a;r->active=1;a->flags&=~MF_COUNTKILL;a->health=amMaxHealth(a);a->reactiontime=0;}}
}
static int amFreeShot(void){int i;for(i=0;i<AM_SHOTS;++i)if(!amShots[i].actor)return i;return -1;}
static void amRegisterShot(mobj_t *source,mobj_t *shot){int id=amId(source),i;if(!shot||!id)return;
    if(shot->type!=MT_HEADSHOT&&shot->type!=MT_TROOPSHOT&&shot->type!=MT_BRUISERSHOT)return;
    i=amFreeShot();if(i<0)return;if(id==ABYSSAL_AZAZEL&&shot->type==MT_HEADSHOT)shot->tracer=source->target;amShots[i]=(am_shot_t){shot,(unsigned)id,shot->type==MT_TROOPSHOT?1u:0u};}
static void amFire(mobj_t *a,mobjtype_t type,int spread){
    if(amFreeShot()<0||!abLive(a)||!abLive(a->target))return;
    if(!spread){if(P_MonsterFireLaunchAllowed(a,type,0,0,0,0,0,0))P_SpawnMissile(a,a->target,type);return;}
    {int64_t dx=(int64_t)a->target->x-a->x,dy=(int64_t)a->target->y-a->y,dz=(int64_t)a->target->z-a->z;
     uint64_t ax=(uint64_t)llabs(dx),ay=(uint64_t)llabs(dy),dist=(ax>ay?ax+ay/2:ay+ax/2);int64_t slope;
     if(dist<FRACUNIT)dist=FRACUNIT;slope=dz*FRACUNIT/(int64_t)dist;if(slope>FRACUNIT)slope=FRACUNIT;if(slope<-FRACUNIT)slope=-FRACUNIT;
     angle_t yaw=a->angle+(angle_t)((int64_t)spread*ANG45/45);
     if(P_MonsterFireLaunchAllowed(a,type,0,0,1,yaw,(fixed_t)slope,0))P_SpawnMissileDirectional(a,type,yaw,(fixed_t)slope);}
}
#include "../monsters/abaddon/behavior.inc"
#include "../monsters/azazel/behavior.inc"
/* A native attack action is the sole discharge authority. Each combination
 * is bounded by the common shot budget, with no script-spawned trail actors. */
int P_AbyssalModuleAttack(mobj_t *a){int id=amId(a),i=amSlot(id);am_record_t *r;
    if(i<0)return ldAttack(a);if(!abLive(a)||!abLive(a->target)||P_HellfireBlind(a)||P_Unseen(a->target)||!P_CheckSight(a,a->target))return 1;
    r=&amRecords[i];if(P_CheckMeleeRange(a)){P_DamageMobj(a->target,a,a,i?60:35);return 1;}
    a->angle=R_PointToAngle2(a->x,a->y,a->target->x,a->target->y);
    if(i==0)amAbaddonAttack(a,r);else amAzazelAttack(a,r);
    return 1;
}
const char *P_AbyssalModuleSound(const mobj_t *a,int sound){
    int id=amId(a);if(!id)return NULL; /* origin can be a positional-only door pointer */
    if(amSlot(id)<0)return ldSound(a,sound);
    if(id==ABYSSAL_ABADDON){if(sound==a->info->seesound)return "abyssal/abaddon/sight";
        if(sound==a->info->activesound)return "abyssal/abaddon/active";
        if(sound==a->info->painsound)return "abyssal/abaddon/pain";
        if(sound==a->info->deathsound)return "abyssal/abaddon/death";}
    else {if(sound==a->info->seesound)return "abyssal/azazel/sight";
        if(sound==a->info->activesound)return "abyssal/azazel/active";
        if(sound==a->info->deathsound)return "abyssal/azazel/death";
        if(sound==sfx_claw)return "abyssal/azazel/attack";}
    return NULL;
}
void P_AbyssalModulePain(mobj_t *a){am_record_t *r=&amRecords[1];if(amId(a)!=ABYSSAL_AZAZEL||!abLive(a)||r->regen)return;
    if(a->health<amMaxHealth(a)){int missing=amMaxHealth(a)-a->health;a->health+=missing<60?missing:60;r->regen=AM_REGEN;}}
/* Logical sprite frames: Abaddon 0..14 = HED3 A..O, Azazel
 * 0..3 walk, 4..9 attack, 10 pain, 11..17 death. Shots 32+. */
int P_AbyssalModuleFrame(const mobj_t *a,int *frame){int id=amId(a),s,i;if(!a||!frame)return 0;
    {int newId=ldFrame(a,frame);if(newId)return newId;}
    if(id&&a->state){s=(int)(a->state-states);
        if(id==ABYSSAL_ABADDON){if(s==S_HEAD_STND||s==S_HEAD_RUN1)*frame=0;
            else if(s>=S_HEAD_ATK1&&s<=S_HEAD_ATK3)*frame=1+s-S_HEAD_ATK1;
            else if(s>=S_HEAD_PAIN&&s<=S_HEAD_PAIN3)*frame=s==S_HEAD_PAIN3?5:4;
            else if(s>=S_HEAD_DIE1&&s<=S_HEAD_DIE6){static const int f[]={6,7,8,10,12,14};*frame=f[s-S_HEAD_DIE1];if(s>=S_HEAD_DIE3&&s<=S_HEAD_DIE5&&a->tics<=4)++*frame;}
            else *frame=a->health>0?0:14;}
        else{if(s>=S_BOSS_STND&&s<=S_BOSS_STND2)*frame=s-S_BOSS_STND;
            else if(s>=S_BOSS_RUN1&&s<=S_BOSS_RUN8)*frame=(s-S_BOSS_RUN1)/2;
            else if(s>=S_BOSS_ATK1&&s<=S_BOSS_ATK3)*frame=4+s-S_BOSS_ATK1+(((amRecords[1].attack-(s==S_BOSS_ATK3&&amRecords[1].attack?1u:0u))&1)?3:0);
            else if(s>=S_BOSS_PAIN&&s<=S_BOSS_PAIN2)*frame=10;
            else if(s>=S_BOSS_DIE1&&s<=S_BOSS_DIE7)*frame=11+s-S_BOSS_DIE1;
            else *frame=a->health>0?0:17;}
        return id;}
    if(!amRecords[0].spent&&!amRecords[1].spent)return 0;
    for(i=0;i<AM_SHOTS;++i)if(amShots[i].actor==a){unsigned f=(unsigned)a->frame&FF_FRAMEMASK;
        /* Native projectile frames provide deterministic animation phase. */
        if(amShots[i].id==ABYSSAL_ABADDON){
            if(amShots[i].profile)*frame=(a->flags&MF_MISSILE)?37+(int)(f%3):40+(int)(f%5);
            else *frame=(a->flags&MF_MISSILE)?32+(int)(f%2):34+(int)(f%3);
        }else if(a->type==MT_HEADSHOT)*frame=(a->flags&MF_MISSILE)?39+(int)(f%6):45+(int)(f%7);
        else *frame=(a->flags&MF_MISSILE)?32+(int)(f%3):35+(int)(f%4);return (int)amShots[i].id;}
    return 0;
}
/* AB05 appends module records after the unchanged AB01..04 payload. */
enum { AM_WORDS=13, AM_BYTES=4*(3+AM_COUNT*AM_WORDS+AM_SHOTS*3)+8 };
static size_t amLegacySave(unsigned char *out){size_t base=amBaseSave(out);unsigned i;unsigned char *p;if(!base)return 0;
    if(!amRecords[0].decided&&!amRecords[1].decided)return base;if(!out)return base+AM_BYTES;p=out+base;
    abPut(&p,5);abPut(&p,(uint32_t)base);abPut(&p,amRng);
    for(i=0;i<AM_COUNT;++i){am_record_t *r=&amRecords[i];abPut(&p,abActorIndex(r->actor));abPut(&p,abActorIndex(r->corpse));abPut(&p,abActorIndex(r->portal));abPut(&p,r->decided);abPut(&p,r->spent);abPut(&p,r->pending);abPut(&p,r->attack);abPut(&p,r->regen);abPut(&p,r->active);abPut(&p,(uint32_t)r->x);abPut(&p,(uint32_t)r->y);abPut(&p,(uint32_t)r->z);abPut(&p,amChance[i]);}
    for(i=0;i<AM_SHOTS;++i){const am_shot_t *s=&amShots[i];int old=amSlot(s->id)>=0;abPut(&p,old?abActorIndex(s->actor):0);abPut(&p,old?s->id:0);abPut(&p,old?s->profile:0);}
    abPut(&p,(uint32_t)(base+AM_BYTES));memcpy(p,"AB05",4);return base+AM_BYTES;
}
static size_t amLegacyLoad(const unsigned char *data,size_t length){const unsigned char *p;uint32_t total,base,rng;unsigned i,j,chance[AM_COUNT];am_record_t r[AM_COUNT]={{0}};am_shot_t shots[AM_SHOTS]={{0}};
    if(!data||length<8||memcmp(data+length-4,"AB05",4))return amBaseLoad(data,length);
    p=data+length-8;total=abGet(&p);if(total>length||total<=AM_BYTES)return 0;p=data+length-AM_BYTES;
    if(abGet(&p)!=5)return total;base=abGet(&p);rng=abGet(&p);if(base!=total-AM_BYTES||!rng)return total;
    if(amBaseLoad(data,length-AM_BYTES)!=base||!abLoadedValid)return total;
    for(i=0;i<AM_COUNT;++i){uint32_t ai=abGet(&p),ci=abGet(&p),pi=abGet(&p);r[i].actor=abActorAt(ai);r[i].corpse=abActorAt(ci);r[i].portal=abActorAt(pi);
        r[i].decided=abGet(&p);r[i].spent=abGet(&p);r[i].pending=abGet(&p);r[i].attack=abGet(&p);r[i].regen=abGet(&p);r[i].active=abGet(&p);r[i].x=(int32_t)abGet(&p);r[i].y=(int32_t)abGet(&p);r[i].z=(int32_t)abGet(&p);chance[i]=abGet(&p);
        if((ai&&(!r[i].actor||r[i].actor->type!=(i?MT_BRUISER:MT_HEAD)||P_AbyssalId(r[i].actor)))||(ci&&(!i||!r[i].corpse||r[i].corpse->type!=MT_BRUISER))||(pi&&(!i||!r[i].portal||r[i].portal->type!=MT_TFOG))||r[i].decided>1||r[i].spent>1||r[i].active>1||r[i].pending>AM_PORTAL||r[i].regen>AM_REGEN||chance[i]>100||(r[i].active&&!ai)||(r[i].pending&&(!ci||ai||!i))||(ai&&!r[i].spent))return total;
    }
    for(i=0;i<AM_SHOTS;++i){uint32_t ai=abGet(&p);shots[i].actor=abActorAt(ai);shots[i].id=abGet(&p);shots[i].profile=abGet(&p);
        if(ai){if(!shots[i].actor||amSlot((int)shots[i].id)<0||shots[i].profile>1||(shots[i].actor->type!=MT_HEADSHOT&&shots[i].actor->type!=MT_TROOPSHOT&&shots[i].actor->type!=MT_BRUISERSHOT))return total;for(j=0;j<i;++j)if(shots[j].actor==shots[i].actor)return total;}else if(shots[i].id||shots[i].profile)return total;}
    amRng=rng;memcpy(amRecords,r,sizeof r);memcpy(amChance,chance,sizeof chance);memcpy(amShots,shots,sizeof shots);
    for(i=0;i<AM_COUNT;++i)if(!P_AbyssalModuleAvailable(ABYSSAL_ABADDON+i)||!amHostValid(ABYSSAL_ABADDON+i)||!abEnabled()){
        am_record_t *rec=&amRecords[i];mobj_t *a=rec->actor;if(rec->active&&a&&a->health>0){int64_t h=(int64_t)a->health*a->info->spawnhealth/P_AbyssalDefinition(ABYSSAL_ABADDON+i)->health;a->health=h<1?1:h>a->info->spawnhealth?a->info->spawnhealth:(int)h;}
        /* Keep the additional-actor marker for progression even without art;
         * normalize the replacement to its stock host, never reroll this map. */
        rec->active=rec->pending=0;rec->corpse=NULL;if(!i)rec->actor=NULL;
        for(j=0;j<AM_SHOTS;++j)if(amShots[j].id==ABYSSAL_ABADDON+i)memset(&amShots[j],0,sizeof amShots[j]);}
    return total;
}

#include "p_abyssal_living.inc"
