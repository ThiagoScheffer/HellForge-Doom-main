#include "registry.h"
#include <stdio.h>
int main(void){unsigned i,j;for(i=0;i<WCF_COUNT;i++){const wcf_definition_t*d=wcf_definitions+i;printf("%u %s %s %s\n",d->id,d->archive,d->pickup,d->sound);printf("FRAME %s\n",d->idle);for(j=0;j<3;j++)if(d->fire[j])printf("FRAME %s\n",d->fire[j]);if(d->recovery)printf("FRAME %s\n",d->recovery);for(j=0;j<d->poseCount;j++)printf("FRAME %s\n",d->poses[j].sprite);if(d->cueSound)printf("SOUND %s\n",d->cueSound);}return 0;}
