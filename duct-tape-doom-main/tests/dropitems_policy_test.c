#include <assert.h>
#include <stdio.h>
#include "../linuxdoom-1.10/p_dropitems_policy.h"
int main(void){
    dr_policy_t p={1,{80,100,100,100},{25,30,15,20},10,50,0};
    const unsigned all=(1u<<DR_ITEM_COUNT)-1u;uint32_t rng=123456789;int out[2];unsigned counts[5]={0},total=0;
    for(unsigned i=0;i<200000;++i){unsigned n=drSelect(&p,&rng,ABYSSAL_COMMON,all,out);assert(n<=1);if(n){int j;for(j=0;j<5;++j)if(out[0]==drTypes[j])break;assert(j<5);++counts[j];++total;}}
    assert(total>158000&&total<162000);const double expected[]={.25,.30,.15,.20,.10};
    for(int j=0;j<5;++j){double actual=(double)counts[j]/total;assert(actual>expected[j]-.005&&actual<expected[j]+.005);printf("Common item %d: %.3f%%\n",j,actual*100);}
    printf("Common drop rate %.3f%% (%u/200000)\n",total/2000.0,total);
    for(int i=0;i<1000;++i){assert(drSelect(&p,&rng,ABYSSAL_RARE,all,out)==1&&out[0]==MT_MISC12);assert(drSelect(&p,&rng,ABYSSAL_UNIQUE,all,out)==2&&out[0]==MT_MISC12&&out[1]==MT_INS);}
    unsigned megas=0;for(int i=0;i<100000;++i){assert(drSelect(&p,&rng,ABYSSAL_LEGENDARY,all,out)==1);assert(out[0]==MT_MEGA||out[0]==MT_INV);megas+=out[0]==MT_MEGA;}
    assert(megas>49000&&megas<51000);printf("Legendary Megasphere %.3f%%\n",megas/1000.0);
    p.mega=100;assert(drSelect(&p,&rng,ABYSSAL_LEGENDARY,all&~(1u<<DR_MEGA),out)==1&&out[0]==MT_INV);p.mega=0;assert(drSelect(&p,&rng,ABYSSAL_LEGENDARY,all,out)==1&&out[0]==MT_INV);
    p.chance[0]=100;p.berserk=100;assert(drSelect(&p,&rng,0,all,out)==1&&out[0]==MT_MISC13);assert(drSelect(&p,&rng,0,1u<<DR_SHELLS,out)==1&&out[0]==MT_MISC22);
    p.berserk=0;for(int j=0;j<4;++j)p.ammo[j]=0;assert(!drSelect(&p,&rng,0,all,out));
    assert(drSelect(&p,&rng,ABYSSAL_UNIQUE,1u<<DR_INVIS,out)==1&&out[0]==MT_INS);
    assert(!drSelect(&p,&rng,ABYSSAL_RARE,0,out));assert(!drSelect(&p,&rng,-1,all,out));assert(!drSelect(&p,&rng,4,all,out));
    p.chance[1]=0;uint32_t prior=rng;assert(!drSelect(&p,&rng,1,all,out)&&rng==prior);p.enabled=0;assert(!drSelect(&p,&rng,2,all,out)&&rng==prior);
    assert(drPercent(-4)==0&&drPercent(101)==100&&drPercent(35)==35);
    puts("PASS: 302,000+ selections, tier bundles, compatibility, zero weights, endpoint policy, independent RNG");return 0;
}
