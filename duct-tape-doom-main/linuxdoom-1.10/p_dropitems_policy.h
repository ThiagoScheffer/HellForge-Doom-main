/* Pure weighted selection, separate from actor allocation and native RNG. */
#ifndef P_DROPITEMS_POLICY_H
#define P_DROPITEMS_POLICY_H
#include <stdint.h>
#include "p_abyssal.h"
#include "info.h"
enum { DR_BULLETS,DR_SHELLS,DR_ROCKETS,DR_CELLS,DR_BERSERK,DR_SOUL,DR_INVIS,DR_MEGA,DR_INVULN,DR_ITEM_COUNT };
static const int drTypes[DR_ITEM_COUNT]={MT_CLIP,MT_MISC22,MT_MISC18,MT_MISC20,MT_MISC13,MT_MISC12,MT_INS,MT_MEGA,MT_INV};
typedef struct {unsigned enabled,chance[4],ammo[4],berserk,mega,infighting;} dr_policy_t;
static unsigned drPercent(int n){return n<0?0u:n>100?100u:(unsigned)n;}
static uint32_t drRandom(uint32_t *rng){uint32_t x=*rng?*rng:1;x^=x<<13;x^=x>>17;x^=x<<5;return *rng=x;}
/* Rejection sampling avoids modulo bias. xorshift cycles over nonzero words. */
static unsigned drRoll(uint32_t *rng,unsigned bound){uint32_t x,limit;if(!bound)return 0;limit=UINT32_MAX-UINT32_MAX%bound;do{x=drRandom(rng);}while(x>limit);return (x-1u)%bound;}
static int drWeighted(uint32_t *rng,const unsigned *weight,unsigned count,unsigned available){unsigned i,sum=0,r;for(i=0;i<count;++i)if(available&(1u<<i))sum+=weight[i];if(!sum)return -1;r=drRoll(rng,sum);for(i=0;i<count;++i)if(available&(1u<<i)){if(r<weight[i])return (int)i;r-=weight[i];}return -1;}
static unsigned drSelect(const dr_policy_t *p,uint32_t *rng,int rarity,unsigned available,int out[2]){
    unsigned i,n=0,w[DR_ITEM_COUNT]={0},sum=0;int pick;
    if(!p->enabled||rarity<ABYSSAL_COMMON||rarity>ABYSSAL_LEGENDARY||!p->chance[rarity])return 0;
    if(p->chance[rarity]<100&&drRoll(rng,100)>=p->chance[rarity])return 0;
    switch(rarity){
    case ABYSSAL_COMMON:
        for(i=0;i<4;++i)sum+=p->ammo[i];
        for(i=0;i<4;++i)w[i]=p->ammo[i]*(100-p->berserk);
        w[DR_BERSERK]=p->berserk*(sum?sum:1);
        pick=drWeighted(rng,w,DR_ITEM_COUNT,available);
        /* If all positive weights are unsupported, fall back to compatible Common items. */
        if(pick<0&&(sum||p->berserk)){for(i=0;i<=DR_BERSERK;++i)w[i]=1;pick=drWeighted(rng,w,DR_BERSERK+1,available);}
        if(pick>=0)out[n++]=drTypes[pick];break;
    case ABYSSAL_RARE: if(available&(1u<<DR_SOUL))out[n++]=drTypes[DR_SOUL];break;
    case ABYSSAL_UNIQUE:
        if(available&(1u<<DR_SOUL))out[n++]=drTypes[DR_SOUL];
        if(available&(1u<<DR_INVIS))out[n++]=drTypes[DR_INVIS];break;
    case ABYSSAL_LEGENDARY:
        /* Compatibility wins over the configured weighting if just one exists. */
        if((available&((1u<<DR_MEGA)|(1u<<DR_INVULN)))==(1u<<DR_MEGA))out[n++]=drTypes[DR_MEGA];
        else if((available&((1u<<DR_MEGA)|(1u<<DR_INVULN)))==(1u<<DR_INVULN))out[n++]=drTypes[DR_INVULN];
        else if(available&(1u<<DR_MEGA))out[n++]=drTypes[drRoll(rng,100)<p->mega?DR_MEGA:DR_INVULN];break;
    }return n;
}
#endif
