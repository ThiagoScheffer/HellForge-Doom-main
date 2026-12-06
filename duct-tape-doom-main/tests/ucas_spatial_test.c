/* Exercise the actual energy broadphase with an isolated native-style thinker
   list and blockmap. This is not a full game simulation. */
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "p_local.h"
#define N 1500
#define W 32
#define H 32
thinker_t thinkercap;
int bmapwidth=W,bmapheight=H;
fixed_t bmaporgx=0,bmaporgy=0;
static mobj_t *links[W*H];
mobj_t **blocklinks=links;
static mobj_t actors[N+1];
void P_MobjThinker(mobj_t *m){(void)m;}
static int weLive(const mobj_t*a){return a&&a->thinker.function.acp1==(actionf_p1)P_MobjThinker;}
static int weMonster(const mobj_t*a){return weLive(a)&&!a->player&&a->health>0&&(a->flags&MF_SHOOTABLE)&&((a->flags&MF_COUNTKILL)||a->type==MT_SKULL);}
boolean P_BlockThingsIterator(int x,int y,boolean(*f)(mobj_t*)){mobj_t*m;if(x<0||y<0||x>=W||y>=H)return true;for(m=links[y*W+x];m;m=m->bnext)if(!f(m))return false;return true;}
#include "p_wcf_spatial.inc"
static uint32_t seed=123456789;
static unsigned rnd(unsigned n){seed=seed*1664525u+1013904223u;return (seed>>8)%n;}
static void add(mobj_t*m){m->thinker.prev=thinkercap.prev;m->thinker.next=&thinkercap;thinkercap.prev->next=&m->thinker;thinkercap.prev=&m->thinker;m->thinker.function.acp1=(actionf_p1)P_MobjThinker;}
static void relink(void){int i;memset(links,0,sizeof links);for(i=0;i<N+1;++i){mobj_t*m=actors+i;int x=m->x>>MAPBLOCKSHIFT,y=m->y>>MAPBLOCKSHIFT;m->bnext=NULL;if(weLive(m)&&weLinked(m)){m->bnext=links[y*W+x];links[y*W+x]=m;}}}
int main(void){int i,j,comparisons=0;int64_t maxRadius=0;thinkercap.next=thinkercap.prev=&thinkercap;
    for(i=0;i<N;++i){mobj_t*m=actors+i;m->x=((int)rnd(4608)-256)*FRACUNIT;m->y=((int)rnd(4608)-256)*FRACUNIT;m->radius=(1+rnd(128))*FRACUNIT;m->health=100;m->flags=MF_SHOOTABLE|MF_COUNTKILL;if(i%7==0)m->flags|=MF_NOBLOCKMAP;if(i%11==0)m->flags=MF_MISSILE;if(i%13==0)m->health=0;if(i%19==0)m->flags=0;add(m);if(m->radius>maxRadius)maxRadius=m->radius;}
    relink();weSpatialBegin();
    for(j=0;j<2000;++j){int64_t x=((int)rnd(5000)-500)*FRACUNIT,y=((int)rnd(5000)-500)*FRACUNIT,r=(1+rnd(320))*FRACUNIT;int swept=j&1;int64_t pad=swept?maxRadius+6*FRACUNIT:0;
        we_query q=weQuery(x-r,x+r,y-r,y+r,swept);assert(q.indexed);for(i=0;i<N;++i){mobj_t*m=actors+i;if((weMonster(m)||(m->flags&MF_MISSILE))&&m->x>=x-r-pad&&m->x<=x+r+pad&&m->y>=y-r-pad&&m->y<=y+r+pad){assert(weQueryNext(&q)==m);++comparisons;}}assert(!weQueryNext(&q));}
    /* Mutating an unprocessed actor invalidates the snapshot and resumes in
       original thinker order. Appending a thinker does the same. */
    {we_query q=weQuery(INT32_MIN,INT32_MAX,INT32_MIN,INT32_MAX,0);mobj_t*m=weQueryNext(&q);assert(m);actors[N-1].x=0;P_WcfSpatialMoved(actors+N-1);relink();assert(!weIndexValid());assert(weQueryNext(&q)==m+1);}
    {we_query q=weQuery(INT32_MIN,INT32_MAX,INT32_MIN,INT32_MAX,0);mobj_t*m=weQueryNext(&q);assert(m);add(actors+N);assert(!weIndexValid());assert(weQueryNext(&q)==m+1);while(weQueryNext(&q));assert(q.last==actors+N);}
    weSpatialEnd();{we_query q=weQuery(0,0,0,0,0);assert(!q.indexed&&weQueryNext(&q)==actors);}
    printf("UCAS spatial broadphase: %d ordered matches across 2000 queries; mutation/append fallback PASS\n",comparisons);return 0;
}
