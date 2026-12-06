/* Actual map discovery, material policy, synthesis dispatch and voice targets.
 * Engine globals and the acoustic propagation boundary are fixture-owned. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomstat.h"
#include "p_local.h"
#include "r_state.h"
#include "w_wad.h"
#include "game_profile.h"
#include "wad_probe.h"
#include "audio/living_acoustics.h"
#include "audio/ambience_spots.h"
#include "audio/acoustic_graph.h"
#include "audio/made_bank.h"

int consoleplayer,gameepisode=1,gamemap=1,leveltime,gametic,skyflatnum=7;
unsigned r_levelserial=1;
gamestate_t gamestate=GS_LEVEL;
player_t players[MAXPLAYERS];
thinker_t thinkercap;
int numsectors,numsubsectors,numlines,firstflat;
sector_t *sectors;subsector_t *subsectors;seg_t *segs;line_t *lines;side_t *sides;
lumpinfo_t *lumpinfo;
static int game=DOOM_WAD_DOOM, rays, heard;
int Game_WadKind(void){return game;}
int Game_HasEffect(game_effect e){(void)e;return 1;}
int Game_ThinkerIsMobj(const thinker_t *t){(void)t;return 0;}
game_decoration Game_Decoration(int s){(void)s;return GAME_DECORATION_NONE;}
void Game_LightSwings(game_swing_visit v,void *d){(void)v;(void)d;}
void R_TextureName(int t,char n[9]){(void)t;memcpy(n,"COMPTALL",9);}
void Acoustic_Follow(void){}
int Acoustic_GlassWhole(int l){(void)l;return 1;}
int Acoustic_Heard(float x,float y,int s,float (*fade)(float,const void*),const void *d,acoustic_heard_t *out){(void)s;++heard;float distance=hypotf(x-64,y-64);*out=(acoustic_heard_t){fade(distance,d)*.5f,2000,x,y,distance};return 1;}
float Occlusion_Cutoff(fixed_t x,fixed_t y,fixed_t z,int w,int d){(void)x;(void)y;(void)z;(void)w;(void)d;++rays;return 20000;}
static sector_t sec[8];static subsector_t ss[8];static seg_t sg[32];static vertex_t verts[32];static lumpinfo_t lumps[8];static line_t ln[1];static side_t sd[1];static mobj_t player;
static void square(int i,int x,int y,int floor,int ceil){
    sec[i].floorpic=floor;sec[i].ceilingpic=ceil;sec[i].ceilingheight=128*FRACUNIT;
    ss[i]=(subsector_t){&sec[i],4,4*i};
    int dx[]={0,128,128,0},dy[]={0,0,128,128};
    for(int j=0;j<4;++j){verts[i*4+j]=(vertex_t){(x+dx[j])*FRACUNIT,(y+dy[j])*FRACUNIT};sg[i*4+j].v1=&verts[i*4+j];}
}
static float gain(const ambience_voice_t *v){float e=0;for(int l=0;l<AMBIENCE_LAYERS;++l)e+=v[l].left*v[l].left+v[l].right*v[l].right;return e;}
int main(void){
    const char *names[]={"GRNROCK","SKIN2","MARBLE1","NUKAGE1","FLOOR0_1","SLIME13","ROCK4","F_SKY1"};
    for(int i=0;i<8;++i)memcpy(lumps[i].name,names[i],strlen(names[i]));
    lumpinfo=lumps;sectors=sec;subsectors=ss;segs=sg;lines=ln;sides=sd;numsectors=numsubsectors=8;numlines=1;
    thinkercap.next=&thinkercap;thinkercap.prev=&thinkercap;
    square(0,0,0,0,6);square(1,128,0,1,4);square(2,0,128,2,4);square(3,-128,0,3,4);square(4,10000,0,0,6);square(5,128,128,5,4);square(6,-128,128,6,7);square(7,0,0,0,6);
    ln[0].v1=&verts[0];ln[0].v2=&verts[1];ln[0].frontsector=&sec[0];ln[0].sidenum[0]=0;ln[0].sidenum[1]=-1;sd[0].sector=&sec[0];sd[0].midtexture=1;
    player.x=player.y=64*FRACUNIT;player.subsector=&ss[0];players[0].mo=&player;
    assert(HF_LivingMaterial("slime13",1,0,0,AMBIENT_NUKAGE)==-1);
    assert(HF_LivingMaterial("NUKAGE1",1,0,0,AMBIENT_NUKAGE)==AMBIENT_RADIOACTIVE);
    assert(HF_LivingMaterial("rock4",1,1,1,-1)==-1);
    assert(HF_LivingMaterial("SKIN2",0,0,0,AMBIENT_FIRE)==-1);
    Ambience_Build();
    for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k)assert(ambience_spots[k].count>0);
    assert(ambience_spots[AMBIENT_CAVERN].count==6); /* overlapping sectors must not merge through walls */
    assert(ambience_spots[AMBIENT_RADIOACTIVE].count==1);
    for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k)for(int i=1;i<ambience_spots[k].count;++i)assert(ambience_spots[k].spot[i-1].x<=ambience_spots[k].spot[i].x);
    ambience_voice_t a[AMBIENT_KINDS][AMBIENCE_LAYERS],b[AMBIENT_KINDS][AMBIENCE_LAYERS],body;ambience_strike_t strike;
    Ambience_Living(31,.65f);Ambience_Update(a,1,0,1,&strike,&body);
    float energy=0;for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k){assert(gain(a[k])>0);energy+=gain(a[k])*.5f;}
    assert(energy<=.65f*.85f*.65f*.85f+1e-6f);
    Ambience_Living(0,.65f);Ambience_Update(b,1,0,1,&strike,&body);
    for(int k=0;k<HF_LIVING_FIRST;++k)assert(!memcmp(a[k],b[k],sizeof a[k]));
    for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k)assert(gain(b[k])==0);
    Ambience_Living(1,.65f);Ambience_Update(b,1,1,1,&strike,&body);assert(gain(b[AMBIENT_CAVERN])>0);assert(rays>0);assert(heard>0); /* same cell merges and largest sector owns it */
    for(int k=HF_LIVING_FIRST+1;k<AMBIENT_KINDS;++k)assert(gain(b[k])==0);
    Ambience_Living(31,.65f);Ambience_Silence(64,0,64,128);Ambience_Update(b,1,0,1,&strike,&body);assert(gain(b[AMBIENT_ELECTRICAL])==0);
    ++r_levelserial;game=DOOM_WAD_HERETIC;Ambience_Update(b,1,0,1,&strike,&body);for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k)assert(ambience_spots[k].count==0);
    ++r_levelserial;game=DOOM_WAD_DOOM;Ambience_Update(b,0,0,1,&strike,&body);for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k)assert(gain(b[k])==0);
    int n=MADE_RATE*4;float *x=calloc(n,sizeof(float)),*y=calloc(n,sizeof(float));assert(x&&y);
    for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k){memset(x,0,n*sizeof(float));memset(y,0,n*sizeof(float));Ambient_Render(k,42,MADE_RATE,x,n,NULL,0);Ambient_Render(k,42,MADE_RATE,y,n,NULL,0);assert(!memcmp(x,y,n*sizeof(float)));double e=0;for(int i=0;i<n;++i){assert(isfinite(x[i]));e+=x[i]*x[i];}assert(e/n>.000001);memset(y,0,n*sizeof(float));Ambient_Render(k,43,MADE_RATE,y,n,NULL,0);assert(memcmp(x,y,n*sizeof(float)));}
    free(x);free(y);
    /* Dense artificial map: distinct sectors share a single geometric cell.
       Source cap must not hang, and graph/ray evaluations must stay bounded. */
    enum { MANY=9000 };
    sector_t *dense=calloc(MANY,sizeof *dense);subsector_t *dense_ss=calloc(MANY,sizeof *dense_ss);assert(dense&&dense_ss);
    for(int i=0;i<MANY;++i){dense[i].floorpic=0;dense[i].ceilingpic=4;dense[i].ceilingheight=128*FRACUNIT;dense_ss[i]=(subsector_t){&dense[i],4,0};}
    sectors=dense;subsectors=dense_ss;numsectors=numsubsectors=MANY;numlines=0;player.subsector=&dense_ss[0];
    ++r_levelserial;rays=heard=0;Ambience_Living(31,.65f);Ambience_Update(b,1,1,1,&strike,&body);
    assert(ambience_spots[AMBIENT_CAVERN].count==HF_LIVING_MAX_SPOTS);assert(rays+heard==HF_LIVING_AUDIBLE_SPOTS);
    rays=heard=0;Ambience_Living(0,.65f);Ambience_Update(b,1,1,1,&strike,&body);assert(rays+heard==0);
    free(dense);free(dense_ss);puts("Living Acoustics map/voice/synthesis checks passed");return 0;
}
