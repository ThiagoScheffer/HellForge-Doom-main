#include "gore_giblets.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace hellforge::giblets;
static bool floorTrace(void*,Vec3 a,Vec3 b,float r,TraceHit &hit){
    if(b.z>=r)return false;
    hit.fraction=a.z<=r?0.f:(a.z-r)/(a.z-b.z);
    hit.center={a.x+(b.x-a.x)*hit.fraction,a.y+(b.y-a.y)*hit.fraction,r};
    hit.contact={hit.center.x,hit.center.y,0};hit.normal={0,0,1};hit.surface.type=Surface::Floor;hit.surface.sector=0;
    return true;
}
struct Check{int total=0,heated=0,cooled=0;float age=0;};
static void visit(void *opaque,const Visual &v){auto &c=*static_cast<Check*>(opaque);++c.total;if(v.thermal){++c.heated;if(v.ageSeconds>=4.f)++c.cooled;}c.age=std::max(c.age,v.ageSeconds);assert(std::isfinite(v.center.z));}
int main(){System s;Burst b;b.origin={0,0,20};b.eligible=true;b.thermal=true;b.pieces=8;b.kind=Kind::HeavyTissue;b.eventId=1;assert(s.emit(b)==8);assert(s.emit(b)==0);
    b.thermal=false;b.eventId=2;assert(s.emit(b)==8);Check c;s.forEachVisual(visit,&c);assert(c.total==16&&c.heated==8);
    Host host;host.trace=floorTrace;for(int i=0;i<147;i++)s.advance(1.f/35,host);
    c={};s.forEachVisual(visit,&c);assert(c.heated>0&&c.cooled==c.heated&&c.age>=4.f);
    for(int i=0;i<20;i++){b.eventId=100+i;b.thermal=true;s.emit(b);assert(s.activeCount()<=System::MaxPieces);}
    s.clear();assert(s.activeCount()==0);puts("Thermal giblets: distinct thermal flag, duplicate prevention, age propagation, cooling and shared 64-piece cap PASS");}
