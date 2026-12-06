/* Bounded WCF 1.5 simulation. Included by p_user.c, after p_special_items.inc.
   No projectile or inventory enum expansion, no scripted actor execution.
   Gameplay never uses renderer state. Coordinates are native fixed point. */
#include "p_wcf_energy.h"
#include "r_state.h"
#include "p_weakpoints.h"
#include "p_ucas_energy_rules.h"
#include "p_solid.h"
#include "p_abyssal.h"
#include "p_hazard.h"
#include "s_sound.h"
#include "sounds.h"
#include <math.h>
#include <limits.h>
extern void P_BulletSlope(mobj_t *mo);
extern fixed_t bulletslope;
extern int P_WcfFreeAim(void);
#define WE_PAIRS 12
#define WE_FIELDS 8
#define WE_DISSOLVES 128
#define WE_HITS 64
#define WE_PAIR_TICS 48
#define WE_FIELD_TICS 18
#define WE_DISSOLVE_TICS 35
#define WE_ARC_COST 3
#include "p_arcwire_curve.h"
/* Exactly one contact damage event per actor per pair. Saturation stops
   new contacts instead of permitting repeated damage. */
typedef wcf_energy_point we_point;
typedef struct {int live,age,impact,owner,nhit;angle_t yaw;fixed_t slope;we_point origin,a,b,pa,pb;mobj_t *hit[WE_HITS];} we_pair;
typedef struct {int live,age,power,owner,contact,expanded;we_point from,center;} we_field;
typedef struct {mobj_t *actor;int age;} we_death;
typedef struct {int charge,cooldown,burst,pose,held,blocked,lastModule,expanded;} we_player;
static we_pair wePairs[WE_PAIRS];
static we_field weFields[WE_FIELDS];
static we_death weDeaths[WE_DISSOLVES];
static we_player wePlayers[MAXPLAYERS];
static mobj_t *weNullSource;
static we_field *wePendingField;
static mobj_t *weDirectHit;

static int weIndex(const player_t*p){int i;for(i=0;i<MAXPLAYERS;i++)if(p==players+i)return i;return -1;}
static int weLive(const mobj_t*a){return a&&a->thinker.function.acp1==(actionf_p1)P_MobjThinker;}
static int weMonster(const mobj_t*a){return weLive(a)&&!a->player&&a->health>0&&(a->flags&MF_SHOOTABLE)&&((a->flags&MF_COUNTKILL)||a->type==MT_SKULL);}
static fixed_t weFixed(double x){return x<INT32_MIN?INT32_MIN:x>INT32_MAX?INT32_MAX:(fixed_t)x;}
static double weU(fixed_t x){return (double)x/FRACUNIT;}
static we_point weLerp(we_point a,we_point b,double t){we_point p={weFixed(a.x+((double)b.x-a.x)*t),weFixed(a.y+((double)b.y-a.y)*t),weFixed(a.z+((double)b.z-a.z)*t)};return p;}
static we_point weCenter(const mobj_t*a){we_point p={a->x,a->y,weFixed((double)a->z+a->height*.5)};return p;}
static double weDistance(we_point a,we_point b){double x=((double)a.x-b.x)/FRACUNIT,y=((double)a.y-b.y)/FRACUNIT,z=((double)a.z-b.z)/FRACUNIT;return sqrt(x*x+y*y+z*z);}
static int weInside(we_point p){sector_t*s=R_PointInSubsector(p.x,p.y)->sector;return p.z>s->floorheight&&p.z<s->ceilingheight;}
#include "p_arcwire_thermal.inc"
#include "p_wcf_spatial.inc"
/* Short segment geometry query. Two-sided openings and floor/ceiling planes
   are evaluated at the crossing, including dynamic solid mesh if active. */
static we_point weTraceA,weTraceB;
static double weTraceFrac;
static line_t *weTraceLine;
static we_block weLastBlock;
static boolean weLine(intercept_t *in){
    double t;we_point p;line_t*l;if(!in->isaline)return true;
    t=weU(in->frac);if(t<0||t>1)return true;p=weLerp(weTraceA,weTraceB,t);l=in->d.line;
    if(!l->backsector||!l->frontsector){weTraceFrac=t;weTraceLine=l;return false;}
    P_LineOpening(l);
    if(openrange<=0||p.z<=openbottom||p.z>=opentop){weTraceFrac=t;weTraceLine=l;return false;}
    return true;
}
static double weClear(we_point a,we_point b){
    double f=1;float solid[6];int owner=0;weLastBlock.line=NULL;weTraceLine=NULL;
    if(!weInside(a))return 0;
    if(a.x!=b.x||a.y!=b.y){weTraceA=a;weTraceB=b;weTraceFrac=1;P_PathTraverse(a.x,a.y,b.x,b.y,PT_ADDLINES,weLine);f=weTraceFrac;if(weTraceLine){weLastBlock.line=weTraceLine;weLastBlock.from=a;weLastBlock.at=weLerp(a,b,f);}}
    if(SV_Active()){float sf=SV_Trace((float)weU(a.x),(float)weU(a.y),(float)weU(a.z),(float)(((double)b.x-a.x)/FRACUNIT),(float)(((double)b.y-a.y)/FRACUNIT),(float)(((double)b.z-a.z)/FRACUNIT),solid,&owner);if(sf>=0&&sf<f){f=sf;weLastBlock.line=NULL;}}
    if(!weInside(weLerp(a,b,f))){double low=0,high=f;int i;for(i=0;i<12;i++){double m=(low+high)*.5;if(weInside(weLerp(a,b,m)))low=m;else high=m;}if(low+.001<f)weLastBlock.line=NULL;f=low;}
    return f;
}
static we_point weNode(const we_pair*r,int age,int sign){
    /* Keep a focused core for the first 96 units. Open to a bounded
       96-unit filament by 416 units; weave grows with the opening. */
    int fine=(int)(r->yaw>>ANGLETOFINESHIFT),phase=(age*384)&FINEMASK;
    double dx=weU(finecosine[fine]),dy=weU(finesine[fine]);
    double d=age*32.0,opening=ArcWireOpening(d);
    double spread=4.0+(28.0+16.0*weU(finesine[phase]))*opening;
    double roll=sign*4*weU(finecosine[phase])*opening;
    we_point p={weFixed(r->origin.x+FRACUNIT*(dx*d-dy*spread*sign)),weFixed(r->origin.y+FRACUNIT*(dy*d+dx*spread*sign)),weFixed(r->origin.z+d*r->slope+roll*FRACUNIT)};return p;
}
static we_point weNearest(we_point a,we_point b,we_point c){
    double x=(double)b.x-a.x,y=(double)b.y-a.y,z=(double)b.z-a.z;
    double den=x*x+y*y+z*z,t=den>0?(((double)c.x-a.x)*x+((double)c.y-a.y)*y+((double)c.z-a.z)*z)/den:0;
    return weLerp(a,b,t<0?0:t>1?1:t);
}
/* Swept filament samples every 8 forward units. Actor cylinder tolerance
   avoids a high-speed node tunnelling past a thin monster between tics. */
static int weArcContact(const we_pair*r,const mobj_t*m,we_point *contact){
    int k;we_point c=weCenter(m);double radius=weU(m->radius)+6,half=weU(m->height)*.5+6;
    if(weDistance(weLerp(r->a,r->b,.5),c)>110+radius+half)return 0;
    for(k=0;k<=4;k++){
        we_point a=weLerp(r->pa,r->a,k*.25),b=weLerp(r->pb,r->b,k*.25),n=weNearest(a,b,c);
        double dx=((double)c.x-n.x)/FRACUNIT,dy=((double)c.y-n.y)/FRACUNIT,dz=fabs(((double)c.z-n.z)/FRACUNIT);
        if(dx*dx+dy*dy<=radius*radius&&dz<=half&&weClear(a,b)>=.999&&weClear(n,c)>=.999){*contact=n;return 1;}
    }return 0;
}
static void weArcTick(we_pair*r){
    we_point na,nb;we_block ba,bb,block={0};double fa,fb,f=1;mobj_t*owner,*m;we_query query;int j,k;
    if(r->impact){if(++r->impact>4)r->live=0;return;}
    if(++r->age>WE_PAIR_TICS){r->live=0;return;}
    r->pa=r->a;r->pb=r->b;na=weNode(r,r->age,-1);nb=weNode(r,r->age,1);
    fa=weClear(r->a,na);ba=weLastBlock;fb=weClear(r->b,nb);bb=weLastBlock;f=fa<fb?fa:fb;block=fa<fb?ba:bb;
    /* Also sweep the interior of the filament, not just the two nodes.
       Clip to the last clear sample; no damage beyond a blocking surface. */
    for(k=1;k<=4;k++){
        double q=f*k*.25;
        if(weClear(weLerp(r->pa,na,q),weLerp(r->pb,nb,q))<.999){
            double lo=f*(k-1)*.25,hi=q;int it;block=weLastBlock;
            for(it=0;it<8;it++){double mid=(lo+hi)*.5;
                if(weClear(weLerp(r->pa,na,mid),weLerp(r->pb,nb,mid))<.999){hi=mid;block=weLastBlock;}else lo=mid;}
            f=lo;break;
        }
    }
    if(f<.999){
        /* A line decal uses the actual blocking linedef contact. On a flat
           wall shared by the two nodes, extend the mark between their hits. */
        weArcWallMark(block,ba,bb,fa,fb);r->impact=1;f*=.98;
    }
    r->a=weLerp(r->pa,na,f);r->b=weLerp(r->pb,nb,f);owner=players[r->owner].mo;
    if(!weLive(owner))return;
    if(R_GlassArc){uint64_t id=(UINT64_C(1)<<63)|((uint64_t)(unsigned)leveltime<<8)|(unsigned)(r-wePairs+1);
        we_point old=weLerp(r->pa,r->pb,.5),cur=weLerp(r->a,r->b,.5);
        R_GlassArc(old.x,old.y,old.z,cur.x,cur.y,cur.z,id);
        R_GlassArc(r->pa.x,r->pa.y,r->pa.z,r->a.x,r->a.y,r->a.z,id);
        R_GlassArc(r->pb.x,r->pb.y,r->pb.z,r->b.x,r->b.y,r->b.z,id);
    }
    {int64_t minx=r->a.x,maxx=r->a.x,miny=r->a.y,maxy=r->a.y;we_point p[3]={r->b,r->pa,r->pb};
        for(k=0;k<3;++k){if(p[k].x<minx)minx=p[k].x;if(p[k].x>maxx)maxx=p[k].x;if(p[k].y<miny)miny=p[k].y;if(p[k].y>maxy)maxy=p[k].y;}
        query=weQuery(minx,maxx,miny,maxy,1);}
    while(r->nhit<WE_HITS&&(m=weQueryNext(&query))){we_point contact;
        if(!weMonster(m))continue;
        for(j=0;j<r->nhit;j++)if(r->hit[j]==m)break;if(j<r->nhit)continue;
        if(!weArcContact(r,m,&contact))continue;r->hit[r->nhit++]=m;
        weArcDamage(m,owner,contact,ArcWireDamage(weDistance(r->origin,contact)));
    }
}

static int weStartPair(player_t*p){
    int i=weIndex(p),j;we_pair*r=NULL;if(i<0||p->ammo[am_cell]<WE_ARC_COST)return 0;
    for(j=0;j<WE_PAIRS;j++)if(!wePairs[j].live){r=&wePairs[j];break;}if(!r)return 0;
    memset(r,0,sizeof *r);r->origin.x=p->mo->x;r->origin.y=p->mo->y;
    P_BulletSlope(p->mo);r->slope=bulletslope;r->origin.z=P_HellfireShotZ(p->mo);
    P_PeekShotOrigin(p->mo,&r->origin.x,&r->origin.y,&r->origin.z);
    if(!weInside(r->origin))return 0;
    r->a=r->b=r->pa=r->pb=r->origin;r->owner=i;r->yaw=p->mo->angle;r->live=1;
    p->ammo[am_cell]-=WE_ARC_COST;return 1;
}
static int weRadius(const we_field*r){return UcasNullRadius(r->expanded,r->power);}
static int weAffordable(int cells,int expanded){int age;if(cells<8)return 0;for(age=UcasNullMax(expanded);age>=UcasNullMin(expanded);--age)if(UcasNullCost(expanded,age)<=cells)return age;return 0;}
static int weBoss(const mobj_t*m){return m->type==MT_CYBORG||m->type==MT_SPIDER;}
static int weHostileMissile(const mobj_t*m){thinker_t*t;if(!weLive(m)||!(m->flags&MF_MISSILE)||!m->target)return 0;
    if(weIndexValid())return weIndexFind(m->target,0)&&weLive(m->target)&&!m->target->player&&((m->target->info->flags&MF_COUNTKILL)||m->target->type==MT_SKULL);
    for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t==(thinker_t*)m->target)return weLive(m->target)&&!m->target->player&&((m->target->info->flags&MF_COUNTKILL)||m->target->type==MT_SKULL);return 0;}
static void weFieldTick(we_field*r){
    int radius=weRadius(r);int64_t reach=(int64_t)radius*FRACUNIT;we_query query;mobj_t*m;
    if(r->age>=(r->contact?WE_FIELD_TICS:4)){r->live=0;return;}++r->age;if(!r->contact){if(r->age>=4)r->live=0;return;}
    query=weQuery((int64_t)r->center.x-reach,(int64_t)r->center.x+reach,(int64_t)r->center.y-reach,(int64_t)r->center.y+reach,0);
    while((m=weQueryNext(&query))){we_point c;double dist,step,dx,dy,dz;int missile;
        if(!(m->flags&MF_MISSILE)&&(!weMonster(m)||(!r->expanded&&weBoss(m))||P_ProtonHeld(m)||P_AbyssalHolding(m)))continue;
        c=weCenter(m);dist=weDistance(c,r->center);if(dist>radius)continue;
        missile=weHostileMissile(m);
        if(!missile&&(!weMonster(m)||(!r->expanded&&weBoss(m))||P_ProtonHeld(m)||P_AbyssalHolding(m)))continue;
        if(weClear(r->center,c)<.999)continue;
        if(missile&&dist<12){P_RemoveMobj(m);continue;}if(dist<1)continue;
        step=(missile?12.:4.)*UcasNullPull(r->expanded,r->power)*(1.-dist/radius*.65);if(!missile&&m->info->mass>200)step*=200./m->info->mass;if(step>dist)step=dist;
        if(missile&&UcasNullAbsorb(r->expanded,dist,step)){P_RemoveMobj(m);continue;}
        dx=((double)r->center.x-c.x)*step/dist;dy=((double)r->center.y-c.y)*step/dist;dz=((double)r->center.z-c.z)*step/dist;
        if(missile){m->momx=weFixed(dx);m->momy=weFixed(dy);m->momz=weFixed(dz);}
        else{m->flags&=~MF_SKULLFLY;P_TryMove(m,weFixed(m->x+dx),weFixed(m->y+dy));
            if(m->flags&MF_FLOAT){fixed_t z=weFixed(m->z+dz);if(z>=m->floorz&&(int64_t)z+m->height<=m->ceilingz)m->z=z;}}
    }if(r->age>=WE_FIELD_TICS)r->live=0;
}
/* Hooked at the end of native P_LineAttack. No replacement of the global
   shot callback, native hits, map triggers and damage remain authoritative. */
void P_WcfEnergyTrace(mobj_t*source,mobj_t*hit,fixed_t x,fixed_t y,fixed_t z,fixed_t ex,fixed_t ey,fixed_t ez,int contact){
    we_field*r=wePendingField;we_point end={ex,ey,ez};double dist;
    if(!r||source!=weNullSource)return;wePendingField=NULL;
    r->from=(we_point){x,y,z};r->center=end;r->contact=!!contact;r->live=1;weDirectHit=hit;
    /* Place the field just inside the reachable room instead of in a wall. */
    dist=weDistance(r->from,end);if(contact&&dist>4)r->center=weLerp(r->from,end,(dist-3)/dist);
    if(!weInside(r->center))r->contact=0;
}
static int weNullDamage(const mobj_t *target,int damage){
    const abyssal_definition_t *def;
    if(damage<=0||!target||!(def=P_AbyssalDefinition(P_AbyssalId(target)))||def->rarity!=ABYSSAL_LEGENDARY)return damage;
    return damage>INT_MAX/2?INT_MAX:damage*2;
}
int P_WcfNullTraceActive(const mobj_t *source){return wePendingField&&weNullSource&&source==weNullSource;}
int P_WcfNullTraceDamage(const mobj_t *source,const mobj_t *target,int damage){
    return P_WcfNullTraceActive(source)&&!P_UcasEnabled()?weNullDamage(target,damage):damage;
}
static int weFireNull(player_t*p,int age,int expanded){
    int i=weIndex(p),j,cost=UcasNullCost(expanded,age);we_field*r=NULL;
    if(i<0||age<UcasNullMin(expanded)||age>UcasNullMax(expanded)||p->ammo[am_cell]<cost)return 0;
    for(j=0;j<WE_FIELDS;j++)if(!weFields[j].live){r=&weFields[j];break;}if(!r)return 0;
    memset(r,0,sizeof *r);r->owner=i;r->expanded=expanded;r->power=UcasNullPower(expanded,age);wePendingField=r;weNullSource=p->mo;weDirectHit=NULL;
    p->ammo[am_cell]-=cost;P_BulletSlope(p->mo);la_freeaim=P_WcfFreeAim();
    P_LineAttack(p->mo,p->mo->angle,MISSILERANGE,bulletslope,r->power);wePendingField=NULL;
    if(r->live&&r->contact){int radius=weRadius(r);int64_t reach=(int64_t)radius*FRACUNIT;we_query query;mobj_t*m;
        if(expanded)weSpatialBegin();
        query=weQuery((int64_t)r->center.x-reach,(int64_t)r->center.x+reach,(int64_t)r->center.y-reach,(int64_t)r->center.y+reach,0);
        while((m=weQueryNext(&query))){we_point c;double d;int damage;
        if(!weMonster(m)||m==weDirectHit)continue;
        c=weCenter(m);d=weDistance(c,r->center);if(d>=radius||weClear(r->center,c)<.999)continue;
        damage=(int)(UcasNullRadial(r->expanded,r->power)*(1.-d/radius));if(damage>0){if(P_UcasEnabled())P_UcasDealSpecial(p->mo,m,WP_NULLPOINT_RADIAL,damage);else P_DamageMobj(m,p->mo,p->mo,weNullDamage(m,damage));}
    }weSpatialEnd();}weNullSource=NULL;weDirectHit=NULL;return 1;
}
static void weShot(player_t*p){
    if(!P_WcfPlaySound(p))S_StartSound(p->mo,sfx_plasma);
    P_SetMobjState(p->mo,S_PLAY_ATK1);P_PhotoEvent(1,p->mo);P_NoiseAlert(p->mo,p->mo);
    if(R_WeaponAttack)R_WeaponAttack(p);
}
int P_WcfEnergySelected(const player_t*p){unsigned id=P_WcfActive(p);return id==7||id==8;}
void P_WcfEnergyCancelInput(void){we_player*s=wePlayers+consoleplayer;s->charge=s->burst=0;s->held=0;s->blocked=1;}
void P_WcfEnergyPlayerTick(player_t*p){
    int i=weIndex(p),module=(int)P_WcfActive(p),down=(p->cmd.buttons&BT_ATTACK)!=0,ready,maxage,expanded=P_UcasEnabled();we_player*s;
    if(i<0)return;s=&wePlayers[i];
    if(s->lastModule!=module||s->expanded!=expanded){memset(s,0,sizeof *s);s->lastModule=module;s->expanded=expanded;s->blocked=down;}
    if((module!=7&&module!=8)||p->health<=0||p->playerstate!=PST_LIVE||p->pendingweapon!=wp_nochange||!p->mo||!P_FluidAmmoInputAllowed()){
        s->charge=s->burst=s->pose=0;s->held=down;s->blocked=down;return;}
    if(!down)s->blocked=0;
    if(s->pose>0)--s->pose;if(s->cooldown>0)--s->cooldown;
    ready=p->psprites[ps_weapon].state==&states[weaponinfo[p->readyweapon].readystate];
    if(!ready){s->charge=s->burst=0;s->held=down;s->blocked=down;return;}
    if(module==7){
        if(!s->cooldown&&(s->burst||(!s->blocked&&down))){
            if(!s->burst)s->burst=3;
            if(weStartPair(p)){--s->burst;s->pose=3;weShot(p);s->cooldown=s->burst?3:12;}
            else{s->burst=0;s->cooldown=12;if(p->ammo[am_cell]<WE_ARC_COST)p->message="INSUFFICIENT CELLS";}
        }
    }else{
        maxage=weAffordable(p->ammo[am_cell],expanded);
        if(!s->cooldown&&!s->blocked&&down&&maxage){if(s->charge<maxage)++s->charge;}
        else if(!down&&s->held&&s->charge){if(s->charge>=UcasNullMin(expanded)&&weFireNull(p,s->charge,expanded)){s->pose=8;s->cooldown=expanded?8:21;weShot(p);}s->charge=0;}
        else if(down&&!maxage){s->charge=0;if(!s->held)p->message="INSUFFICIENT CELLS";}
    }s->held=down;
}
int P_WcfEnergyCharge(const player_t*p){int i=weIndex(p);return i>=0&&p->health>0&&P_WcfActive(p)==8?wePlayers[i].charge*100/UcasNullMax(wePlayers[i].expanded):0;}
int P_WcfNullLight(const player_t*p){
    int i=weIndex(p);const we_player*s;
    if(i<0||P_WcfActive(p)!=8||p->health<=0||p->playerstate!=PST_LIVE||!p->mo||p->pendingweapon!=wp_nochange||
       p->psprites[ps_weapon].state!=&states[weaponinfo[wp_plasma].readystate])return -1;
    s=&wePlayers[i];
    if(s->lastModule!=8)return 0;
    return s->pose>0?100+s->pose:P_WcfEnergyCharge(p);
}
const char *P_WcfEnergySprite(const player_t*p){int i=weIndex(p);unsigned id=P_WcfActive(p);we_player*s;if(i<0||!P_WcfEnergySelected(p))return NULL;s=wePlayers+i;
    if(id==7)return s->pose>=3?"HLFGB0":s->pose==2?"HLFGC0":"HLFGA0";
    if(s->pose>0)return s->pose>=6?"STPOF0":s->pose>=3?"STPOG0":"STPOH0";
    return s->charge>=UcasNullMax(s->expanded)?"STPOD0":s->charge>=UcasNullMax(s->expanded)*3/5?"STPOC0":s->charge>=UcasNullMin(s->expanded)?"STPOB0":"STPOA0";
}
void P_WcfEnergyDeath(mobj_t*source,mobj_t*target){int i;if(!weNullSource||source!=weNullSource||!target||target->player||(!(target->flags&MF_COUNTKILL)&&target->type!=MT_SKULL))return;
    for(i=0;i<WE_DISSOLVES;i++)if(weDeaths[i].actor==target)return;
    for(i=0;i<WE_DISSOLVES;i++)if(!weDeaths[i].actor){weDeaths[i].actor=target;weDeaths[i].age=0;return;}
}
int P_WcfEnergyDissolving(const mobj_t*a){int i;if(!a)return 0;for(i=0;i<WE_DISSOLVES;i++)if(weDeaths[i].actor==a)return 1;return 0;}
float P_WcfEnergyDissolve(const mobj_t*a){int i;if(!a)return 0;for(i=0;i<WE_DISSOLVES;i++)if(weDeaths[i].actor==a)return (float)(weDeaths[i].age+1)/WE_DISSOLVE_TICS;return 0;}
void P_WcfEnergyForget(mobj_t*a){int i,j;if(!a)return;for(i=0;i<WE_DISSOLVES;i++)if(weDeaths[i].actor==a)memset(weDeaths+i,0,sizeof weDeaths[i]);
    for(i=0;i<WE_PAIRS;i++)if(wePairs[i].live)for(j=0;j<wePairs[i].nhit;j++)if(wePairs[i].hit[j]==a)wePairs[i].hit[j]=NULL;
    if(weDirectHit==a)weDirectHit=NULL;P_WcfArcForgetBody(a);}
void P_WcfEnergyTick(void){int i;
    /* Existing paid shots are allowed to finish after a weapon switch. Disable
       simulation altogether in unsupported network/demo/Arcade modes. */
    if(netgame||lan_session||deathmatch||demoplayback||demorecording||arcade_active){P_WcfEnergyReset();return;}
    weThermalTick();
    if(P_UcasEnabled())weSpatialBegin();
    for(i=0;i<WE_PAIRS;i++)if(wePairs[i].live)weArcTick(wePairs+i);
    for(i=0;i<WE_FIELDS;i++)if(weFields[i].live)weFieldTick(weFields+i);
    weSpatialEnd();
    for(i=0;i<WE_DISSOLVES;i++)if(weDeaths[i].actor){mobj_t*m=weDeaths[i].actor;
        if(!weLive(m)||m->health>0){memset(weDeaths+i,0,sizeof weDeaths[i]);continue;}
        if(weDeaths[i].age<WE_DISSOLVE_TICS)++weDeaths[i].age;
        /* Retain native death actions and boss events until the terminal state. */
        if(weDeaths[i].age>=WE_DISSOLVE_TICS&&m->tics==-1)P_RemoveMobj(m);
    }
}
void P_WcfEnergyVisit(void(*visit)(const wcf_energy_visual*,void*),void*opaque){int i;if(!visit)return;
    for(i=0;i<WE_PAIRS;i++)if(wePairs[i].live){we_pair*r=wePairs+i;wcf_energy_visual v={r->impact?WCF_ARC_IMPACT:WCF_ARC_LIVE,r->impact?r->impact-1:r->age,0,0,r->a,r->b,r->pa,r->pb};visit(&v,opaque);}
    for(i=0;i<WE_FIELDS;i++)if(weFields[i].live){we_field*r=weFields+i;wcf_energy_visual v={r->contact?WCF_NULL_FIELD:WCF_NULL_MISS,r->age,r->power,weRadius(r),r->from,r->center,r->from,r->center};visit(&v,opaque);}
}
void P_WcfEnergyReset(void){weSpatialEnd();memset(wePairs,0,sizeof wePairs);memset(weFields,0,sizeof weFields);memset(weDeaths,0,sizeof weDeaths);memset(wePlayers,0,sizeof wePlayers);weNullSource=weDirectHit=NULL;wePendingField=NULL;weThermalReset();}
/* WE01 footer. Fixed-width explicit fields; only paid in-flight effects and
   terminal death records persist. Held charge/burst input is cancelled on load.
   Uses existing actor-index helpers from p_special_items.inc. */
static void wePutPoint(unsigned char **p,we_point v){spPut(p,(uint32_t)v.x);spPut(p,(uint32_t)v.y);spPut(p,(uint32_t)v.z);}
static we_point weGetPoint(const unsigned char **p){we_point v;v.x=(fixed_t)spGet(p);v.y=(fixed_t)spGet(p);v.z=(fixed_t)spGet(p);return v;}
enum{WE_PAIR_WORDS=6+15+WE_HITS,WE_FIELD_WORDS=5+6,WE_DEATH_WORDS=2,WE_BODY_WORDS=6,WE_WALL_WORDS=8};
size_t P_WcfEnergySave(unsigned char*out){unsigned n=0,f=0,d=0,h=0,w=0,i,j;size_t len;unsigned char*p=out;
    for(i=0;i<WE_PAIRS;i++)if(wePairs[i].live)n++;for(i=0;i<WE_FIELDS;i++)if(weFields[i].live)f++;for(i=0;i<WE_DISSOLVES;i++)if(weDeaths[i].actor)d++;
    for(i=0;i<WE_BODIES;i++)if(weBodies[i].actor)h++;for(i=0;i<WE_WALLS;i++)if(weWalls[i].used)w++;
    len=28+4*(n*WE_PAIR_WORDS+f*WE_FIELD_WORDS+d*WE_DEATH_WORDS+h*WE_BODY_WORDS+w*WE_WALL_WORDS);if(!out)return len;
    spPut(&p,n);spPut(&p,f);spPut(&p,d);spPut(&p,h);spPut(&p,w);
    for(i=0;i<WE_PAIRS;i++)if(wePairs[i].live){we_pair*r=wePairs+i;spPut(&p,r->age);spPut(&p,r->impact);spPut(&p,r->owner);spPut(&p,r->nhit);spPut(&p,r->yaw);spPut(&p,(uint32_t)r->slope);
        wePutPoint(&p,r->origin);wePutPoint(&p,r->a);wePutPoint(&p,r->b);wePutPoint(&p,r->pa);wePutPoint(&p,r->pb);for(j=0;j<WE_HITS;j++)spPut(&p,j<(unsigned)r->nhit?ptIndex(r->hit[j]):0);}
    for(i=0;i<WE_FIELDS;i++)if(weFields[i].live){we_field*r=weFields+i;spPut(&p,r->age);spPut(&p,r->power);spPut(&p,r->owner);spPut(&p,r->contact);spPut(&p,r->expanded);wePutPoint(&p,r->from);wePutPoint(&p,r->center);}
    for(i=0;i<WE_DISSOLVES;i++)if(weDeaths[i].actor){spPut(&p,ptIndex(weDeaths[i].actor));spPut(&p,weDeaths[i].age);}
    for(i=0;i<WE_BODIES;i++)if(weBodies[i].actor){we_body*r=weBodies+i;spPut(&p,ptIndex(r->actor));spPut(&p,r->age);spPut(&p,(uint32_t)r->x);spPut(&p,(uint32_t)r->y);spPut(&p,(uint32_t)r->z);spPut(&p,r->gib);}
    for(i=0;i<WE_WALLS;i++)if(weWalls[i].used){wcf_arc_wall*r=&weWalls[i].mark;spPut(&p,r->line);spPut(&p,r->side);spPut(&p,r->section);spPut(&p,r->age);spPut(&p,(uint32_t)r->x);spPut(&p,(uint32_t)r->y);spPut(&p,(uint32_t)r->relativeZ);spPut(&p,(uint32_t)r->halfWidth);}
    spPut(&p,(uint32_t)len);memcpy(p,"WE02",4);return len;
}
size_t P_WcfEnergyLoad(const unsigned char*data,size_t len){const unsigned char*p,*tail;uint32_t bytes,n,f,d,h=0,w=0,i,j;int v2;P_WcfEnergyReset();
    if(!data||len<20)return 0;v2=!memcmp(data+len-4,"WE02",4);if(!v2&&memcmp(data+len-4,"WE01",4))return 0;tail=data+len-8;bytes=spGet(&tail);if(bytes<(v2?28u:20u)||bytes>len)return 0;
    p=data+len-bytes;n=spGet(&p);f=spGet(&p);d=spGet(&p);if(v2){h=spGet(&p);w=spGet(&p);}
    if(n>WE_PAIRS||f>WE_FIELDS||d>WE_DISSOLVES||h>WE_BODIES||w>WE_WALLS||bytes!=(v2?28u:20u)+4*(n*WE_PAIR_WORDS+f*WE_FIELD_WORDS+d*WE_DEATH_WORDS+h*WE_BODY_WORDS+w*WE_WALL_WORDS))return bytes;
    for(i=0;i<n;i++){we_pair*r=wePairs+i;r->age=(int)spGet(&p);r->impact=(int)spGet(&p);r->owner=(int)spGet(&p);r->nhit=(int)spGet(&p);r->yaw=spGet(&p);r->slope=(fixed_t)spGet(&p);
        r->origin=weGetPoint(&p);r->a=weGetPoint(&p);r->b=weGetPoint(&p);r->pa=weGetPoint(&p);r->pb=weGetPoint(&p);
        if(r->age<0||r->age>WE_PAIR_TICS||r->impact<0||r->impact>4||r->owner<0||r->owner>=MAXPLAYERS||r->nhit<0||r->nhit>WE_HITS)goto invalid;
        for(j=0;j<WE_HITS;j++){unsigned k=spGet(&p);if(j<(unsigned)r->nhit)r->hit[j]=ptAt(k);}r->live=1;}
    for(i=0;i<f;i++){we_field*r=weFields+i;r->age=(int)spGet(&p);r->power=(int)spGet(&p);r->owner=(int)spGet(&p);r->contact=(int)spGet(&p);r->expanded=(int)spGet(&p);r->from=weGetPoint(&p);r->center=weGetPoint(&p);
        if(r->age<0||r->age>=WE_FIELD_TICS||(r->expanded!=0&&r->expanded!=1)||r->power<60||r->power>(r->expanded?240:150)||r->owner<0||r->owner>=MAXPLAYERS||(r->contact!=0&&r->contact!=1))goto invalid;r->live=1;}
    for(i=0;i<d;i++){mobj_t*m=ptAt(spGet(&p));unsigned age=spGet(&p);if(age>WE_DISSOLVE_TICS)goto invalid;if(m&&m->health<=0&&!m->player){weDeaths[i].actor=m;weDeaths[i].age=(int)age;}}
    for(i=0;i<h;i++){we_body*r=weBodies+i;unsigned index=spGet(&p);r->actor=ptAt(index);r->age=(int)spGet(&p);r->x=(fixed_t)spGet(&p);r->y=(fixed_t)spGet(&p);r->z=(fixed_t)spGet(&p);r->gib=(int)spGet(&p);
        if(!r->actor||r->actor->player||r->age<0||r->age>WE_BODY_LIFE||r->x<-FRACUNIT||r->x>FRACUNIT||r->y<-FRACUNIT||r->y>FRACUNIT||r->z<0||r->z>FRACUNIT||r->gib<0||r->gib>1||(r->gib&&r->actor->health>0))goto invalid;
        for(j=0;j<i;j++)if(weBodies[j].actor==r->actor)goto invalid;++weBodyCount;}
    for(i=0;i<w;i++){wcf_arc_wall*r=&weWalls[i].mark;r->line=(int)spGet(&p);r->side=(int)spGet(&p);r->section=(int)spGet(&p);r->age=(int)spGet(&p);r->x=(fixed_t)spGet(&p);r->y=(fixed_t)spGet(&p);r->relativeZ=(fixed_t)spGet(&p);r->halfWidth=(fixed_t)spGet(&p);
        if(r->line<0||r->line>=numlines||r->side<0||r->side>1||r->section<0||r->section>2||r->age<0||r->age>WE_WALL_AGE||r->halfWidth<0||r->halfWidth>48*FRACUNIT||lines[r->line].sidenum[r->side]<0)goto invalid;weWalls[i].used=1;}
    return bytes;
invalid:P_WcfEnergyReset();return bytes;
}
