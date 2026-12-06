#include "../platform/audio/impact_synth.h"
#include <math.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(void){int kinds[]={IMPACT_GLASS_IMPACT,IMPACT_GLASS_CRACK,IMPACT_GLASS_MELT,IMPACT_GLASS_EXPLOSION};for(int i=0;i<4;i++){int n=44100;float *a=calloc(n,sizeof(float));assert(a);Fracture_Render(kinds[i],42,22050,a,n);double energy=0;for(int j=0;j<n;j++){assert(isfinite(a[j]));energy+=a[j]*a[j];}assert(energy>0);free(a);}puts("four original glass synthesis events passed");}
