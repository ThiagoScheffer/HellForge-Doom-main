#include "../platform/kinetic_impact_pcm.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static void check(int valid,const char *message){if(!valid){fprintf(stderr,"FAIL: %s\n",message);exit(1);}}
int main(void){
    KineticPCM_Init();
    check(KINETIC_PCM_RATE==44100&&KINETIC_PCM_COUNT==3,"three 44.1kHz samples");
    for(int k=0;k<KINETIC_PCM_COUNT;++k){
        const int n=kinetic_pcm_lengths[k];double energy=0,tail=0;float peak=0;
        check(n>KINETIC_PCM_RATE/2&&n<KINETIC_PCM_RATE,"short samples");
        check(kinetic_pcm_float[k][0]==0&&kinetic_pcm_float[k][n-1]==0,"fade endpoints");
        for(int i=0;i<n;++i){float v=kinetic_pcm_float[k][i];
            check(isfinite(v)&&fabsf(v)<=.8501f,"PCM finite and headroom");
            check(v==kinetic_pcm_src[k][i]/32768.f,"lossless decode of prepared PCM16");
            energy+=v*v;if(i>=n-KINETIC_PCM_RATE/20)tail+=v*v;
            if(fabsf(v)>peak)peak=fabsf(v);
        }
        check(peak>.2f&&energy/n>.001&&energy/n<.04,"non-silent, normalized sample");
        check(tail/(KINETIC_PCM_RATE/20)<energy/n,"preserved decaying tail");
        printf("Sample %d: %d frames, peak %.3f, RMS %.3f\n",k,n,peak,sqrt(energy/n));
    }
    for(int a=0;a<KINETIC_PCM_COUNT;++a)for(int b=a+1;b<KINETIC_PCM_COUNT;++b){
        int n=kinetic_pcm_lengths[a]<kinetic_pcm_lengths[b]?kinetic_pcm_lengths[a]:kinetic_pcm_lengths[b],different=0;
        for(int i=0;i<n;++i)if(kinetic_pcm_src[a][i]!=kinetic_pcm_src[b][i])++different;
        check(different>n/2,"three distinct sound assets");
    }
    puts("All PCM checks passed");return 0;
}
