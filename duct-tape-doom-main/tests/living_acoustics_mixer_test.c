/* Actual bank and audio bus, no SDL device. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio/living_acoustics.h"
#include "audio/ambience_voices.h"
#include "audio/made_bank.h"
#include "audio/resample.h"
int main(void){
 MadeBank_Build();Resample_Init();
 for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k)for(int l=0;l<AMBIENCE_LAYERS;++l){
  assert(!MadeBank_Loop(k,l));
 }
 unsigned char *p=malloc(MADE_RATE);assert(p);memset(p,140,MADE_RATE);
 assert(!MadeBank_ReplaceLivingLoop(AMBIENT_ROOM,0,p,MADE_RATE));
 assert(!MadeBank_ReplaceLivingLoop(AMBIENT_CAVERN,3,p,MADE_RATE));
 assert(!MadeBank_ReplaceLivingLoop(AMBIENT_CAVERN,0,p,20));
 assert(MadeBank_ReplaceLivingLoop(AMBIENT_CAVERN,0,p,MADE_RATE));
 assert(MadeBank_Loop(AMBIENT_CAVERN,0)->data==p);
 ambience_voice_t v[AMBIENT_KINDS][AMBIENCE_LAYERS]={0};
 v[AMBIENT_CAVERN][0]=(ambience_voice_t){.35f,.15f,.2f,18000};
 AmbienceVoices_Set(v);
 float stereo[1024],send[512];double left=0,right=0;
 for(int block=0;block<100;++block){memset(stereo,0,sizeof stereo);memset(send,0,sizeof send);AmbienceVoices_Mix(stereo,send,512,44100,RESAMPLE_CLEAN,1,1);for(int i=0;i<512;++i){assert(isfinite(stereo[2*i])&&isfinite(stereo[2*i+1])&&isfinite(send[i]));if(block>50){left+=fabsf(stereo[2*i]);right+=fabsf(stereo[2*i+1]);}}}
 assert(left>right*2 && right>0);
 memset(v,0,sizeof v);AmbienceVoices_Set(v);
 for(int block=0;block<100;++block){memset(stereo,0,sizeof stereo);memset(send,0,sizeof send);AmbienceVoices_Mix(stereo,send,512,44100,RESAMPLE_CLEAN,1,1);}
 for(int i=0;i<1024;++i)assert(fabsf(stereo[i])<.0001f);
 puts("Living Acoustics bank/mixer checks passed");return 0;
}
