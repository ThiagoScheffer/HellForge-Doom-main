#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "doomstat.h"
#include "p_local.h"
#include "r_state.h"
#include "game_profile.h"
#include "audio/ambience_spots.h"
#include "audio/acoustic_graph.h"
#include "audio/sound_options.h"
#include "audio/wind_ambience_rules.h"
#include "audio/occlusion.h"
/* Only the pre-1.3 ambience engine/acoustic interface is provided. */
int consoleplayer, gametic, numsectors=1, skyflatnum=7;
gamestate_t gamestate=GS_LEVEL;
player_t players[MAXPLAYERS];
unsigned r_levelserial=1, ambience_built=1;
static sector_t room;
sector_t *sectors=&room;
static subsector_t sub;
static mobj_t listener;
spots_t ambience_spots[AMBIENT_KINDS];
const reach_t ambience_reach[AMBIENT_KINDS]={{0}};
void Ambience_Build(void){ambience_built=r_levelserial;}
float Ambience_LampLight(const spot_t *s,int *living){(void)s;*living=0;return 1.f;}
float Ambient_Level(int k){(void)k;return 1.f;}
int Game_HasEffect(game_effect e){return e==GAME_EFFECT_WIND;}
void Acoustic_Follow(void){}
void Acoustic_Glass(int l,int w){(void)l;(void)w;}
void Acoustic_ShowGlass(int s){(void)s;}
int Acoustic_GlassWhole(int l){(void)l;return 1;}
int Acoustic_Heard(float x,float y,int s,float(*f)(float,const void*),const void*d,acoustic_heard_t*out){(void)x;(void)y;(void)s;(void)f;(void)d;(void)out;return 0;}
float Occlusion_Cutoff(fixed_t x,fixed_t y,fixed_t z,int w,int d){(void)x;(void)y;(void)z;(void)w;(void)d;return 20000.f;}
static float update(float *rain){ambience_voice_t v[AMBIENT_KINDS][AMBIENCE_LAYERS],body;ambience_strike_t strike;Ambience_Update(v,1.f,0,0,&strike,&body);*rain=v[AMBIENT_RAIN][0].left;return v[AMBIENT_WIND][0].left;}
int main(void){
  room.ceilingpic=skyflatnum; sub.sector=&room;listener.subsector=&sub;players[0].mo=&listener;
  float rain,base,actual,oldrain;
  I_AmbienceDynamicWind(0);Ambience_Rain(0.f);
  for(int i=0;i<350;++i){gametic=i;update(&rain);}
  base=update(&rain);assert(base>.79f&&base<.81f&&rain==0.f);
  unsigned cases=0;
  for(unsigned map=1;map<=32;++map){r_levelserial=map;for(int t=0;t<35*180;t+=7){gametic=t;
    for(int r=0;r<=4;++r){float wet=r*.25f;Ambience_Rain(wet);
      I_AmbienceDynamicWind(0);base=update(&oldrain);
      I_AmbienceDynamicWind(1);actual=update(&rain);
      float expected=WindAmbience_Gain(1,map*0x9e3779b9u,t,TICRATE,wet);
      assert(fabsf(actual/base-expected)<2e-6f);
      assert(fabsf(rain-oldrain)<2e-6f);++cases;
    }
  }}
  printf("%u linked production wind/rain cases passed\n",cases);return 0;
}
