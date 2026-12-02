/* Test actual p_enemy.c acquisition integration and the actual included
 * Smart AI policy. Unused game functions are removed by the linker. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "p_enemy.c"

boolean netgame,deathmatch,demoplayback,demorecording;
int arcade_active,lan_session,leveltime;
player_t players[MAXPLAYERS];
boolean playeringame[MAXPLAYERS];
int consoleplayer;
fixed_t viewx,viewy;
mobjinfo_t mobjinfo[NUMMOBJTYPES];
static int patched,invalidations,sightCalls;
static mobj_t target;
static sector_t sector;
static subsector_t leaf;
static mobj_t group[101];

int P_SwarmDefinitionsPatched(void){return patched;}
void P_SwarmWorldChanged(void){++invalidations;}
boolean P_Unseen(mobj_t *actor){(void)actor;return false;}
int M_CheckParm(char *name){(void)name;return 0;}
int SV_MapMode(void){return 0;}
angle_t R_PointToAngle2(fixed_t x1,fixed_t y1,fixed_t x2,fixed_t y2){(void)x1;(void)y1;(void)x2;(void)y2;return 0;}
boolean P_CheckSight(mobj_t *a,mobj_t *b){(void)a;(void)b;++sightCalls;return true;}

static void actor(mobj_t *a,int type,int x,int y)
{
    memset(a,0,sizeof(*a));a->type=type;a->info=&mobjinfo[type];
    a->health=100;a->flags=MF_SHOOTABLE|MF_COUNTKILL;
    a->x=x*FRACUNIT;a->y=y*FRACUNIT;a->subsector=&leaf;
    a->spawnpoint.x=x;a->spawnpoint.y=y;a->spawnpoint.type=a->info->doomednum;
    a->target=&target;
}
static void setup(void)
{
    P_SmartAIConfigure(0,0,0);P_SmartAIReset();
    leveltime=0;netgame=deathmatch=demoplayback=demorecording=0;
    arcade_active=lan_session=patched=0;
    mobjinfo[MT_POSSESSED].flags=MF_COUNTKILL;
    mobjinfo[MT_POSSESSED].doomednum=3004;mobjinfo[MT_POSSESSED].missilestate=1;
    mobjinfo[MT_CYBORG].flags=MF_COUNTKILL;
    mobjinfo[MT_CYBORG].doomednum=16;mobjinfo[MT_CYBORG].missilestate=1;
    leaf.sector=&sector;memset(&target,0,sizeof(target));
    target.player=&players[0];target.health=100;target.flags=MF_SHOOTABLE;
    target.subsector=&leaf;players[0].mo=&target;players[0].health=100;playeringame[0]=true;
}
static void rangeTests(void)
{
    mobj_t a;int deferred=0;setup();actor(&a,MT_POSSESSED,0,0);
    target.x=513*FRACUNIT;P_SmartAIConfigure(1,0,0);
    sightCalls=0;a.lastlook=0;
    assert(!P_LookForPlayersChecked(&a,false,NULL,&deferred));
    assert(!sightCalls&&!deferred&&P_SmartAIStats().rangeRejected>0);
    /* Existing chase/reacquisition API must bypass the new sight policy. */
    a.lastlook=0;assert(P_LookForPlayers(&a,true)&&sightCalls==1);
    /* The exact radius boundary is allowed. */
    target.x=512*FRACUNIT;a.lastlook=0;
    assert(P_LookForPlayersChecked(&a,false,NULL,&deferred)&&sightCalls==2);
    target.x=400*FRACUNIT;target.y=400*FRACUNIT;
    assert(!smartVisual(&a,&target,&deferred));
    target.x=INT32_MAX;target.y=INT32_MIN;a.x=INT32_MIN;a.y=INT32_MAX;
    assert(!smartVisual(&a,&target,&deferred));
    actor(&a,MT_POSSESSED,0,0);target.y=0;
    for(int mode=1;mode<=4;++mode){
        static const int radii[]={0,512,1024,2048,4096};
        P_SmartAIConfigure(mode,0,0);target.x=radii[mode]*FRACUNIT;
        assert(smartVisual(&a,&target,&deferred));++target.x;
        assert(!smartVisual(&a,&target,&deferred));
    }
    actor(&a,MT_CYBORG,0,0);assert(smartVisual(&a,&target,&deferred));
    actor(&a,MT_POSSESSED,0,0);netgame=true;assert(smartVisual(&a,&target,&deferred));netgame=false;
    lan_session=1;assert(smartVisual(&a,&target,&deferred));lan_session=0;
    demoplayback=true;assert(smartVisual(&a,&target,&deferred));demoplayback=false;
    demorecording=true;assert(smartVisual(&a,&target,&deferred));demorecording=false;
    deathmatch=true;assert(smartVisual(&a,&target,&deferred));deathmatch=false;
    arcade_active=1;assert(smartVisual(&a,&target,&deferred));arcade_active=0;
    patched=1;assert(smartVisual(&a,&target,&deferred));patched=0;
    int old=invalidations;P_SmartAIConfigure(99,0,0);assert(invalidations==old+1&&smartVisual(&a,&target,&deferred));
    P_SmartAIConfigure(0,0,0);assert(invalidations==old+1);
}
static void adaptiveTests(void)
{
    mobj_t a;setup();actor(&a,MT_POSSESSED,0,0);
    P_SmartAIConfigure(0,1,0);target.x=5000*FRACUNIT;
    int allowed=0,previous=-100;
    for(leveltime=0;leveltime<210;++leveltime){
        int deferred=0;
        if(smartVisual(&a,&target,&deferred)){
            assert(leveltime-previous>=35);previous=leveltime;++allowed;
            assert(smartVisual(&a,&target,&deferred)); /* same-tic flashlight/ordinary check */
        } else assert(deferred);
    }
    assert(allowed==6);
    leveltime=previous+1;target.x=512*FRACUNIT;
    int deferred=0;assert(smartVisual(&a,&target,&deferred)&&!deferred);
    target.x=1024*FRACUNIT;leveltime++;
    deferred=0;assert(!smartVisual(&a,&target,&deferred)&&deferred);
    leveltime+=3;deferred=0;assert(smartVisual(&a,&target,&deferred));
    assert(smartInterval(&a,&target)==4);
    target.x=2048*FRACUNIT;assert(smartInterval(&a,&target)==8);
    target.x=4096*FRACUNIT;assert(smartInterval(&a,&target)==16);
    ++target.x;assert(smartInterval(&a,&target)==35);
    P_SmartAIForget(&a);assert(smartSight[smartBucket(&a)].actor==NULL);
    /* Actual acquisition loop must not call global LOS when deferred. */
    leveltime=0;target.x=5000*FRACUNIT;sightCalls=0;
    while(1){deferred=0;a.lastlook=0;if(P_LookForPlayersChecked(&a,false,NULL,&deferred))break;assert(deferred);++leveltime;assert(leveltime<35);}
    assert(sightCalls==1);++leveltime;deferred=0;a.lastlook=0;
    assert(!P_LookForPlayersChecked(&a,false,NULL,&deferred)&&deferred&&sightCalls==1);
    assert(P_SmartAIStats().adaptiveDeferred>0);
}
static void groupTests(void)
{
    setup();target.x=2048*FRACUNIT;
    P_SmartAIConfigure(0,0,1);
    for(int i=0;i<100;++i){actor(&group[i],MT_POSSESSED,0,0);P_SmartAICountOriginal(&group[i].spawnpoint,MT_POSSESSED);}
    actor(&group[100],MT_CYBORG,-1024,0);
    for(int i=0;i<900;++i)P_SmartAICountOriginal(&group[100].spawnpoint,MT_CYBORG);
    assert(P_SmartAIStats().originalMonsters==1000&&!smartGroupEnabled());
    assert(smartGroupStart(&group[0])&&!P_SmartAIStats().activeSlots);
    P_SmartAICountOriginal(&group[100].spawnpoint,MT_CYBORG);
    assert(smartGroupEnabled()&&P_SmartAIStats().originalMonsters==1001);
    for(int i=0;i<25;++i){assert(!smartGroupWait(&group[i]));assert(smartGroupStart(&group[i]));}
    assert(P_SmartAIStats().activeSlots==25);
    for(int i=25;i<100;++i){assert(smartGroupWait(&group[i]));assert(!smartGroupStart(&group[i]));}
    int deferred=0;assert(!smartVisual(&group[25],&target,&deferred)&&deferred);
    assert(!smartGroupWait(&group[0])&&smartGroupStart(&group[0]));
    P_SmartAIForget(&group[0]);assert(P_SmartAIStats().activeSlots==24);
    assert(smartVisual(&group[25],&target,&deferred));
    assert(!smartGroupWait(&group[25])&&smartGroupStart(&group[25]));
    assert(P_SmartAIStats().activeSlots==25);
    /* Close, directly damaged, special and infighting actors are exempt. */
    target.x=512*FRACUNIT;assert(!smartGroupWait(&group[26])&&smartGroupStart(&group[26]));
    target.x=2048*FRACUNIT;P_SmartAIRetaliate(&group[26],&target);
    assert(!smartGroupWait(&group[26])&&smartGroupStart(&group[26]));
    leveltime=SMART_RETRY;assert(smartGroupWait(&group[26]));
    assert(!smartGroupWait(&group[100])&&smartGroupStart(&group[100]));
    group[27].target=&group[28];assert(!smartGroupWait(&group[27])&&smartGroupStart(&group[27]));group[27].target=&target;
    group[27].flags|=MF_AMBUSH;assert(!smartGroupWait(&group[27]));group[27].flags&=~MF_AMBUSH;
    /* A second cell has its own independent allowance. */
    mobj_t other;actor(&other,MT_POSSESSED,-1024,0);P_SmartAICountOriginal(&other.spawnpoint,MT_POSSESSED);
    assert(!smartGroupWait(&other)&&smartGroupStart(&other));
    assert(P_SmartAIStats().activeSlots==26);
    /* Lease release and cooldown prevent a blocked shooter holding forever. */
    leveltime=SMART_LEASE;assert(smartGroupWait(&group[1]));
    assert(P_SmartAIStats().activeSlots==25);
    assert(!smartGroupWait(&group[28])&&smartGroupStart(&group[28]));
    assert(P_SmartAIStats().activeSlots==26);
    assert(smartGroupWait(&group[1]));
    group[2].target=NULL;assert(!smartGroupWait(&group[2])&&P_SmartAIStats().activeSlots==25);
    P_SmartAIConfigure(0,0,0);assert(P_SmartAIStats().activeSlots==0&&P_SmartAIStats().originalMonsters==1002);
    assert(!smartGroupWait(&group[99]));P_SmartAIReset();assert(!P_SmartAIStats().originalMonsters);
}
int main(void){rangeTests();adaptiveTests();groupTests();puts("Smart AI regression tests PASS");return 0;}
