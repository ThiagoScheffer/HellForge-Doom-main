/* Included after p_abyssal.inc in p_mobj.c. Placement runs outside collision callbacks. */
#include "p_dropitems.h"
#include "p_ammunition.h"
#include "p_dropitems_policy.h"
#define DR_CAP 64
#define DR_RETRY TICRATE
#define DR_FX (2*TICRATE)
/* One fixed slot per pending or spawned pickup. Actor identity is saved by native thinker order. */
typedef struct {mobj_t *corpse,*item;unsigned origin,type,age,ordinal;} dr_record_t;
static dr_record_t drRecords[DR_CAP];
static dr_policy_t drRequested={0,{80,100,100,100},{25,30,15,20},10,50,0},drPolicy;
static uint32_t drRng=1;
static unsigned drCount,drPending,drCursor;
static int drScanner=1;
void P_DropItemsScanner(int enabled){drScanner=!!enabled;}
int P_DropItemsScannerEnabled(void){return drScanner;}
static mobj_t drProbe;
static mobj_t *spawnMobjInternal(fixed_t x,fixed_t y,fixed_t z,mobjtype_t type,int reward);
void P_DropItemsConfigure(int enabled,int common,int rare,int unique,int legendary,int bullets,int shells,int rockets,int cells,int berserk,int mega,int infighting){
    drRequested=(dr_policy_t){!!enabled,{drPercent(common),drPercent(rare),drPercent(unique),drPercent(legendary)},
        {drPercent(bullets),drPercent(shells),drPercent(rockets),drPercent(cells)},drPercent(berserk),drPercent(mega),!!infighting};
}
void P_DropItemsReset(void){memset(drRecords,0,sizeof drRecords);drCount=drPending=drCursor=0;drPolicy=drRequested;drPolicy.enabled=drPolicy.enabled&&abCompatible();
    drRng=0xb75a4f13u^((uint32_t)gameepisode*0x45d9f3bu)^((uint32_t)gamemap*0x27d4eb2du);if(!drRng)drRng=1;}
static int drTypeIndex(int type){unsigned i;for(i=0;i<DR_ITEM_COUNT;++i)if(drTypes[i]==type)return (int)i;return -1;}
static int drTypeMatches(int rarity,int type){int i=drTypeIndex(type);if(i<0)return 0;
    switch(rarity){case ABYSSAL_COMMON:return i<=DR_BERSERK;case ABYSSAL_RARE:return i==DR_SOUL;
    case ABYSSAL_UNIQUE:return i==DR_SOUL||i==DR_INVIS;case ABYSSAL_LEGENDARY:return i==DR_MEGA||i==DR_INVULN;default:return 0;}}

const char *P_DropItemsName(int type){static const char *names[]={"BULLETS","SHELLS","ROCKET","ENERGY CELL","BERSERK","SOUL SPHERE","INVISIBILITY","MEGASPHERE","INVULNERABILITY"};int i=drTypeIndex(type);return i<0?"REWARD":names[i];}
/* Verify the native pickup family and all frames of the effective animation. */
static int drSupported(int type){static const int expected[]={SPR_CLIP,SPR_SHEL,SPR_ROCK,SPR_CELL,SPR_PSTR,SPR_SOUL,SPR_PINS,SPR_MEGA,SPR_PINV};
    int index=drTypeIndex(type),s,start,n;if(index<0||(type==MT_MEGA&&gamemode!=commercial))return 0;
    const mobjinfo_t *info=&mobjinfo[type];
    if(!(info->flags&MF_SPECIAL)||(info->flags&(MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL|MF_NOSECTOR|MF_NOBLOCKMAP|MF_NOCLIP|MF_MISSILE|MF_NOGRAVITY|MF_FLOAT))||info->spawnhealth<=0||info->radius<=0||info->radius>64*FRACUNIT||info->height<=0||info->height>128*FRACUNIT)return 0;
    start=s=info->spawnstate;
    for(n=0;n<64;++n){int frame,rot;const state_t *st;const spriteframe_t *sf;
        if(s<=S_NULL||s>=NUMSTATES)return 0;st=&states[s];
        if(st->sprite!=expected[index]||st->sprite>=numsprites||!sprites||st->action.acv||st->tics==0||st->tics<-1)return 0;
        frame=st->frame&FF_FRAMEMASK;
        if(frame>=sprites[st->sprite].numframes||!sprites[st->sprite].spriteframes)return 0;
        sf=&sprites[st->sprite].spriteframes[frame];for(rot=0;rot<(sf->rotate?8:1);++rot)if(sf->lump[rot]<0||sf->lump[rot]>lastspritelump-firstspritelump)return 0;
        if(st->tics<0||st->nextstate==start)return 1;s=st->nextstate;
    }return 0;
}
static void drClear(dr_record_t *r){if(r->corpse)--drPending;if(r->corpse||r->item)--drCount;memset(r,0,sizeof *r);}
void P_DropItemsForget(mobj_t *actor){unsigned i;if(!actor||!drCount)return;for(i=0;i<DR_CAP;++i)if(drRecords[i].item==actor||drRecords[i].corpse==actor)drClear(&drRecords[i]);}
int P_DropItemsDeath(mobj_t *source,mobj_t *target){unsigned i,j,n,mask=0;int types[2];const abyssal_definition_t *def;
    if(!drPolicy.enabled||!abCompatible()||!target||(def=P_AbyssalDefinition(P_AbyssalId(target)))==NULL||P_AbyssalSummoned(target))return 0;
    if((target->flags&MF_CORPSE)||!(target->flags&MF_SHOOTABLE)||!source||source==target||(!source->player&&(!drPolicy.infighting||(!(source->flags&MF_COUNTKILL)&&source->type!=MT_SKULL&&!P_AbyssalId(source)))))return 1;
    for(i=0;i<DR_CAP;++i)if(drRecords[i].corpse==target)return 1;
    for(i=0;i<DR_ITEM_COUNT;++i)if(drSupported(drTypes[i]))mask|=1u<<i;
    n=drSelect(&drPolicy,&drRng,def->rarity,mask,types);
    for(j=0;j<n;++j)for(i=0;i<DR_CAP;++i)if(!drRecords[i].corpse&&!drRecords[i].item){drRecords[i]=(dr_record_t){target,NULL,(unsigned)def->id,(unsigned)types[j],0,(def->rarity==ABYSSAL_COMMON&&types[j]==MT_MISC22&&p_hellfire_drop&&P_HellfireEnabled())?2u:j};++drCount;++drPending;break;}
    return 1;
}
/* LOS alone can see across an invisible blocking line. Reject those paths too. */
static boolean drClearLine(intercept_t *in){line_t *l=in->d.line;return in->isaline&&l->frontsector&&l->backsector&&
    (l->flags&ML_TWOSIDED)&&!(l->flags&(ML_BLOCKING|ML_BLOCKMONSTERS));}
/* Probe an unlinked actor; no MF_PICKUP or attack flags, so no collision side effects.
 * Stay in the source sector and within a reachable-height step for lateral offsets. */
static int drPlace(dr_record_t *r){static const int dirs[9][2]={{0,0},{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1}};
    unsigned i,j;const mobjinfo_t *info=&mobjinfo[r->type];mobj_t *source=r->corpse;
    if(!source||!source->subsector||!source->subsector->sector)return 0;
    for(i=0;i<9;++i){unsigned d=(i+(r->ordinal==2?0:r->ordinal))%9;int64_t xx=(int64_t)source->x+dirs[d][0]*48*FRACUNIT,yy=(int64_t)source->y+dirs[d][1]*48*FRACUNIT;fixed_t x,y,z,ceiling;int blocked=0;subsector_t *sub;
        if(xx<INT32_MIN+info->radius||xx>INT32_MAX-info->radius||yy<INT32_MIN+info->radius||yy>INT32_MAX-info->radius)continue;
        x=(fixed_t)xx;y=(fixed_t)yy;sub=R_PointInSubsector(x,y);if(!sub||sub->sector!=source->subsector->sector)continue;
        memset(&drProbe,0,sizeof drProbe);drProbe.type=(mobjtype_t)r->type;drProbe.info=&mobjinfo[r->type];drProbe.subsector=sub;drProbe.x=x;drProbe.y=y;drProbe.z=drProbe.floorz=source->floorz;drProbe.ceilingz=sub->sector->ceilingheight;drProbe.radius=info->radius;drProbe.height=info->height;drProbe.flags=MF_SOLID;
        if(!P_CheckPosition(&drProbe,x,y)||(int64_t)tmceilingz-tmfloorz<info->height)continue;
        z=tmfloorz;ceiling=tmceilingz;drProbe.z=drProbe.floorz=z;drProbe.ceilingz=ceiling;
        if(llabs((int64_t)z-source->floorz)>24*FRACUNIT||(d&&(!P_CheckSight(source,&drProbe)||!P_PathTraverse(source->x,source->y,x,y,PT_ADDLINES,drClearLine))))continue;
        for(j=0;j<DR_CAP;++j)if(drRecords[j].item&&llabs((int64_t)drRecords[j].item->x-x)<32*FRACUNIT&&llabs((int64_t)drRecords[j].item->y-y)<32*FRACUNIT&&llabs((int64_t)drRecords[j].item->z-z)<16*FRACUNIT){blocked=1;break;}
        if(blocked)continue;
        r->item=spawnMobjInternal(x,y,z,(mobjtype_t)r->type,1);r->item->floorz=z;r->item->ceilingz=ceiling;
        r->item->flags=(r->item->flags|MF_DROPPED)&~MF_COUNTITEM;r->corpse=NULL;r->age=0;--drPending;return 1;
    }return 0;
}
void P_DropItemsTick(void){unsigned i,visited=0,attempts=0;if(!drCount)return;
    for(i=0;i<DR_CAP;++i){dr_record_t *r=&drRecords[i];if(r->corpse){if(++r->age>DR_RETRY)drClear(r);}else if(r->item&&r->age<DR_FX)++r->age;}
    while(drPending&&visited<DR_CAP&&attempts<4){dr_record_t *r=&drRecords[drCursor];drCursor=(drCursor+1)%DR_CAP;++visited;if(!r->corpse)continue;
        ++attempts;if(!drSupported(r->type)||!(r->corpse->flags&MF_CORPSE)||P_AbyssalId(r->corpse)!=(int)r->origin){drClear(r);continue;}
        if(!drPlace(r)&&r->age>=DR_RETRY)drClear(r);
    }
}
int P_DropItemsOrigin(const mobj_t *item){unsigned i;if(!item||!drCount||!(item->flags&MF_DROPPED))return 0;for(i=0;i<DR_CAP;++i)if(drRecords[i].item==item)return (int)drRecords[i].origin;return 0;}
int P_DropItemsHellfire(const mobj_t *item){unsigned i;if(!item||!drCount||item->type!=MT_MISC22||!(item->flags&MF_DROPPED))return 0;for(i=0;i<DR_CAP;++i)if(drRecords[i].item==item&&drRecords[i].ordinal==2)return 1;return 0;}
void P_DropItemsVisit(dropitems_visit_t visit,void *data){unsigned i;if(!visit||!drCount)return;for(i=0;i<DR_CAP;++i){const dr_record_t *r=&drRecords[i];if(r->item&&r->age<DR_FX){const abyssal_definition_t *def=P_AbyssalDefinition(r->origin);if(def)visit(r->item,def->rarity,r->age,data);}}}
/* DR01 independent tail: 16 policy/header words, 64 x 6 records, size and magic. */
enum {DR_BYTES=(16+DR_CAP*6)*4+8};
size_t P_DropItemsSave(unsigned char *out){unsigned i,version=1;unsigned char *p=out;if(!drPolicy.enabled&&!drCount&&!abPolicy.enabled)return 0;if(!out)return DR_BYTES;
    for(i=0;i<DR_CAP;++i)if(drRecords[i].ordinal==2){version=2;break;}
    abPut(&p,version);abPut(&p,drPolicy.enabled);abPut(&p,drRng);abPut(&p,drCount);
    for(i=0;i<4;++i)abPut(&p,drPolicy.chance[i]);for(i=0;i<4;++i)abPut(&p,drPolicy.ammo[i]);abPut(&p,drPolicy.berserk);abPut(&p,drPolicy.mega);abPut(&p,drPolicy.infighting);abPut(&p,drCursor);
    for(i=0;i<DR_CAP;++i){const dr_record_t *r=&drRecords[i];abPut(&p,abActorIndex(r->corpse));abPut(&p,abActorIndex(r->item));abPut(&p,r->origin);abPut(&p,r->type);abPut(&p,r->age);abPut(&p,r->ordinal);}
    abPut(&p,DR_BYTES);memcpy(p,version==2?"DR02":"DR01",4);return DR_BYTES;
}
size_t P_DropItemsLoad(const unsigned char *data,size_t length){const unsigned char *p;dr_policy_t cfg;dr_record_t next[DR_CAP]={0};unsigned i,j,count=0,pending=0,n,rng,cursor,version;
    P_DropItemsReset();if(!data||length<8||(memcmp(data+length-4,"DR01",4)&&memcmp(data+length-4,"DR02",4)))return 0;
    version=!memcmp(data+length-4,"DR02",4)?2:1;
    p=data+length-8;if(abGet(&p)!=DR_BYTES||length<DR_BYTES)return 0;p=data+length-DR_BYTES;
    if(abGet(&p)!=version)return DR_BYTES;cfg.enabled=abGet(&p);rng=abGet(&p);n=abGet(&p);
    if(cfg.enabled>1||!rng||n>DR_CAP||(!cfg.enabled&&n)||!abCompatible())return DR_BYTES;
    for(i=0;i<4;++i){cfg.chance[i]=abGet(&p);if(cfg.chance[i]>100)return DR_BYTES;}for(i=0;i<4;++i){cfg.ammo[i]=abGet(&p);if(cfg.ammo[i]>100)return DR_BYTES;}
    cfg.berserk=abGet(&p);cfg.mega=abGet(&p);cfg.infighting=abGet(&p);cursor=abGet(&p);if(cursor>=DR_CAP||cfg.berserk>100||cfg.mega>100||cfg.infighting>1)return DR_BYTES;
    for(i=0;i<DR_CAP;++i){dr_record_t *r=&next[i];unsigned c=abGet(&p),a=abGet(&p);const abyssal_definition_t *def;r->origin=abGet(&p);r->type=abGet(&p);r->age=abGet(&p);r->ordinal=abGet(&p);
        if(!c&&!a){if(r->origin||r->type||r->age||r->ordinal)return DR_BYTES;continue;}
        def=P_AbyssalDefinition(r->origin);if(!def||!drTypeMatches(def->rarity,r->type)||(r->ordinal==2?(version!=2||def->rarity!=ABYSSAL_COMMON||r->type!=MT_MISC22):(r->ordinal>1||(r->ordinal&&def->rarity!=ABYSSAL_UNIQUE)))||(c&&a))return DR_BYTES;
        r->corpse=abActorAt(c);r->item=abActorAt(a);
        if(c){if(!r->corpse||r->corpse->type!=def->baseType||!(r->corpse->flags&MF_CORPSE)||r->age>DR_RETRY)return DR_BYTES;++pending;}
        if(a&&(!r->item||r->item->type!=(int)r->type||(r->item->flags&(MF_SPECIAL|MF_DROPPED|MF_COUNTITEM))!=(MF_SPECIAL|MF_DROPPED)||r->age>DR_FX))return DR_BYTES;
        for(j=0;j<i;++j)if((r->item&&r->item==next[j].item)||(r->corpse&&r->corpse==next[j].corpse&&r->ordinal==next[j].ordinal))return DR_BYTES;++count;
    }
    if(count!=n)return DR_BYTES;drPolicy=cfg;drRng=rng;drCount=count;drPending=pending;drCursor=cursor;memcpy(drRecords,next,sizeof next);return DR_BYTES;
}
