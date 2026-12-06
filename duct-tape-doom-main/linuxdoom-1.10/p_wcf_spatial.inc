/* Local energy-effect broad phase. Included by p_wcf_energy.inc after the
 * native actor predicates. The index lives only within one synchronous energy
 * phase, when the native thinker list cannot free a removed actor. Candidate
 * order is the original thinker order, never hash or blocklink order. */
#include <stdlib.h>
#include <stdint.h>
#define WE_INDEX_MAX 65536u
#define WE_INDEX_HASH (WE_INDEX_MAX*2u)
#define WE_INDEX_MAX_CELLS 4096u
typedef struct {const mobj_t *actor;unsigned order,epoch;} we_index_slot;
typedef struct {mobj_t *actor;unsigned order;} we_candidate;
typedef struct {int indexed;unsigned next,count;thinker_t *cursor;mobj_t *last;} we_query;
static we_index_slot weIndexSlots[WE_INDEX_HASH];
static mobj_t *weUnlinked[WE_INDEX_MAX];
static we_candidate weCandidates[WE_INDEX_MAX];
static unsigned weSeen[WE_INDEX_MAX],weIndexEpoch,weQueryEpoch,weIndexCount,weUnlinkedCount,weCandidateCount;
static int weIndexReady;
int p_wcf_spatial_tracking;
static thinker_t *weIndexTail;
static mobj_t *weSpatialCurrent;
static int64_t weMaxRadius,weMinX,weMaxX,weMinY,weMaxY;
static unsigned weHash(const mobj_t *m){uintptr_t k=(uintptr_t)m;k^=k>>11;k^=k>>19;return (unsigned)((k>>3)*UINT32_C(2654435761))&(WE_INDEX_HASH-1u);}
static we_index_slot *weIndexFind(const mobj_t *m,int insert){
    unsigned i,h=weHash(m);for(i=0;i<WE_INDEX_HASH;++i){we_index_slot *s=&weIndexSlots[(h+i)&(WE_INDEX_HASH-1u)];
        if(s->epoch!=weIndexEpoch){if(!insert)return NULL;s->epoch=weIndexEpoch;s->actor=m;return s;}
        if(s->actor==m)return s;}
    return NULL;
}
static int weLinked(const mobj_t*m){
    int64_t x=((int64_t)m->x-bmaporgx)>>MAPBLOCKSHIFT,y=((int64_t)m->y-bmaporgy)>>MAPBLOCKSHIFT;
    return !(m->flags&MF_NOBLOCKMAP)&&x>=0&&y>=0&&x<bmapwidth&&y<bmapheight;
}
static int weIndexValid(void){return p_wcf_spatial_tracking&&weIndexReady&&weIndexTail==thinkercap.prev;}
static void weSpatialBegin(void){p_wcf_spatial_tracking=1;weIndexReady=0;weSpatialCurrent=NULL;}
static void weSpatialEnd(void){p_wcf_spatial_tracking=weIndexReady=0;weSpatialCurrent=NULL;}
/* Native relinking can move an unprocessed actor into the query. In that case
 * switch to the original traversal from the last processed thinker. A field's
 * own current actor can move within blockmap safely: it has already been seen. */
void P_WcfSpatialMoved(mobj_t*m){
    if(p_wcf_spatial_tracking&&weIndexReady&&(m!=weSpatialCurrent||!weLinked(m)))weIndexReady=0;
}
static int weBuildIndex(void){
    thinker_t*t;weIndexReady=0;if(!p_wcf_spatial_tracking||!blocklinks||bmapwidth<=0||bmapheight<=0||(int64_t)bmapwidth*bmapheight>INT_MAX)return 0;
    if(++weIndexEpoch==0){memset(weIndexSlots,0,sizeof weIndexSlots);++weIndexEpoch;}
    weIndexCount=weUnlinkedCount=0;weMaxRadius=0;
    for(t=thinkercap.next;t!=&thinkercap;t=t->next){mobj_t*m;we_index_slot*s;
        if(t->function.acp1!=(actionf_p1)P_MobjThinker)continue;
        m=(mobj_t*)t;if(weIndexCount>=WE_INDEX_MAX)return 0;
        s=weIndexFind(m,1);if(!s)return 0;s->order=weIndexCount++;
        if(m->radius>weMaxRadius)weMaxRadius=m->radius;
        if(!weLinked(m))weUnlinked[weUnlinkedCount++]=m;
    }
    weIndexTail=thinkercap.prev;weIndexReady=1;return 1;
}
static boolean weCollectCandidate(mobj_t*m){
    we_index_slot*s;if(!weLive(m)||m->x<weMinX||m->x>weMaxX||m->y<weMinY||m->y>weMaxY)return true;
    if(!(m->flags&MF_MISSILE)&&!weMonster(m))return true;
    s=weIndexFind(m,0);if(!s||s->order>=weIndexCount){weIndexReady=0;return false;}
    if(weSeen[s->order]==weQueryEpoch)return true;
    if(weCandidateCount>=WE_INDEX_MAX){weIndexReady=0;return false;}
    weSeen[s->order]=weQueryEpoch;weCandidates[weCandidateCount++]=(we_candidate){m,s->order};return true;
}
static int weCandidateCompare(const void*a,const void*b){unsigned x=((const we_candidate*)a)->order,y=((const we_candidate*)b)->order;return x<y?-1:x>y?1:0;}
static we_query weQuery(int64_t minx,int64_t maxx,int64_t miny,int64_t maxy,int swept){
    we_query q={0,0,0,thinkercap.next,NULL};int64_t xl,xh,yl,yh,x,y;unsigned i;
    weSpatialCurrent=NULL;
    if(!weIndexValid()&&!weBuildIndex())return q;
    if(swept){int64_t pad=weMaxRadius+6*FRACUNIT;minx-=pad;maxx+=pad;miny-=pad;maxy+=pad;}
    weMinX=minx;weMaxX=maxx;weMinY=miny;weMaxY=maxy;
    xl=(minx-bmaporgx)>>MAPBLOCKSHIFT;xh=(maxx-bmaporgx)>>MAPBLOCKSHIFT;yl=(miny-bmaporgy)>>MAPBLOCKSHIFT;yh=(maxy-bmaporgy)>>MAPBLOCKSHIFT;
    if(xl<0)xl=0;if(yl<0)yl=0;if(xh>=bmapwidth)xh=bmapwidth-1;if(yh>=bmapheight)yh=bmapheight-1;
    if(xl<=xh&&yl<=yh&&(xh-xl+1)*(yh-yl+1)>WE_INDEX_MAX_CELLS)return q;
    if(++weQueryEpoch==0){memset(weSeen,0,sizeof weSeen);++weQueryEpoch;}weCandidateCount=0;
    if(xl<=xh&&yl<=yh)for(y=yl;y<=yh;++y)for(x=xl;x<=xh;++x)if(!P_BlockThingsIterator((int)x,(int)y,weCollectCandidate))return q;
    for(i=0;i<weUnlinkedCount;++i)if(!weCollectCandidate(weUnlinked[i]))return q;
    qsort(weCandidates,weCandidateCount,sizeof weCandidates[0],weCandidateCompare);
    q.indexed=1;q.count=weCandidateCount;return q;
}
static mobj_t *weQueryNext(we_query*q){
    mobj_t*m;weSpatialCurrent=NULL;
    if(q->indexed&&!weIndexValid()){q->indexed=0;q->cursor=q->last?q->last->thinker.next:thinkercap.next;}
    if(q->indexed){while(q->next<q->count){m=weCandidates[q->next++].actor;q->last=m;if(weLive(m)){weSpatialCurrent=m;return m;}}return NULL;}
    if(q->last)q->cursor=q->last->thinker.next;
    while(q->cursor!=&thinkercap){thinker_t*t=q->cursor;q->cursor=t->next;if(t->function.acp1==(actionf_p1)P_MobjThinker){m=(mobj_t*)t;q->last=m;weSpatialCurrent=m;return m;}}
    return NULL;
}
