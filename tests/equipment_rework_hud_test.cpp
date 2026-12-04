#include <initializer_list>
#include "equipment_hud_policy.h"
#include <cassert>
#include <cstdio>
using namespace doom_equipment;
int main(){
 assert(stackStart(false)==28&&stackStart(true)==34);
 assert(noticeAdvance(76)==8&&noticeAdvance(77)==15);
 int cases=0,visible=0;
 for(int rw:{320,640,1280,1920,2560,3440,720})for(int rh:{200,480,720,1080,1440,1600})
 for(bool wide:{false,true})for(bool visor:{false,true})for(int block=3;block<=11;++block){
  int vw=block==11?320:block*32,vh=block==11?200:(block*168/10)&~7;
  int vx=(320-vw)/2,vy=block==11?0:(168-vh)/2;
  int one=scannerY(vx,vy,vw,vh,rw,rh,wide,visor,1),two=scannerY(vx,vy,vw,vh,rw,rh,wide,visor,2);
  ++cases;
  if(one<0){assert(two<0);continue;}
  ++visible;assert(one>=vy+vh/2+12);assert(one+9<=vy+vh-4);
  if(two>=0){assert(two+11==one);assert(two>=vy+vh/2+12);}
  if(visor){
   float uw=std::min(float(rw),rh*4.f/3),uh=uw*.75f,uy=wide?rh-uh:(rh-uh)*.5f;
   float wh=uh*vh/200.f,wy=uy+uh*vy/200.f,ww=uw*vw/320.f;
   if(wide&&vw==320){wh=rh-uh*(1-vh/200.f);wy=0;ww=rw;}
   const float sill=wy+wh-149.f*std::min(wh/959.f,ww/1537.f*1.35f);
   assert(uy+uh*(one+9)/200.f<=sill-uh*4/200.f+.001f);
  }else assert(one+9<=172);
 }
 for(bool wide:{false,true}){
  int one=scannerY(0,0,320,200,1920,1080,wide,true,1);
  assert(one>=150&&one<=160);
  assert(scannerY(0,0,320,200,1920,1080,wide,true,2)==one-11);
 }
 assert(scannerY(0,0,320,200,0,1080,true,true,1)==-1);
 printf("PASS %d viewport/visor combinations (%d visible), lower-center placement, row separation and notice layout\n",cases,visible);
}
