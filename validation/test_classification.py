"""Compile the exact new CPU classification helper with stubbed engine lookups.
Tests helper routing and integer packing, not the full native renderer."""
from pathlib import Path
import tempfile, subprocess
root=Path(__file__).resolve().parent.parent/'platform'
s=(root/'scene3d/scene.cpp').read_text();a=s.index('static unsigned immersiveLiquidKind(');b=s.index('// Binds a batch texture',a)
helper=s[a:b]
pre='''#include <cassert>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include "living_surfaces.h"
enum {LIQUID_LOOK_NONE,LIQUID_LOOK_WATER,LIQUID_LOOK_THICK,LIQUID_LOOK_BLOOD,LIQUID_LOOK_HOT};
enum class BubbleMaterial {None,Other,Acid,Lava};
const char *names[]={"WFALL1","SFALL1","BFALL1","LAVAFL1","BLODGR1","BLODRIP1","ROCKRED1","SLADFAL1"};
int numtextures=sizeof(names)/sizeof(names[0]);
int firstflat=0,numflats=10;
struct Lump { char name[9]; } lumpinfo[]={{"FLAT1"},{"FWATER1"},{"NUKAGE1"},{"BLOOD1"},{"LAVA1"},{"SLIME01"},{"MUD"},{"MUD08"},{"SLIME13"},{"MUDWALL"}};
int liquidLook(int pic) {return pic>=0&&pic<=4?pic:0;}
BubbleMaterial liquidBubbleMaterial(int pic) {return pic==2?BubbleMaterial::Acid:BubbleMaterial::Other;}
void R_TextureName(int key,char *name){std::strcpy(name,names[key]);}
'''
# Use a separate stub branch for thick non-acid in a second invocation.
pre=pre.replace('pic>=0&&pic<=4?pic:0','pic==5?LIQUID_LOOK_THICK:pic>=0&&pic<=4?pic:0')
post='''
int main(){
 assert(immersiveLiquidKind(-1,1,true,8,true,false)==LM_WATER);
 assert(immersiveLiquidKind(-1,2,true,8,true,false)==LM_ACID);
 assert(immersiveLiquidKind(-1,5,true,8,true,false)==LM_SLIME);
 assert(immersiveLiquidKind(-1,3,true,8,true,false)==LM_BLOOD);
 assert(immersiveLiquidKind(-1,4,true,8,true,false)==LM_LAVA);
 assert(immersiveLiquidKind(-1,0,true,8,true,false)==0u);
 assert(immersiveLiquidKind(-1,6,true,0,true,false)==LM_MUD);
 assert(immersiveLiquidKind(-1,7,true,0,true,false)==LM_MUD);
 assert(immersiveLiquidKind(-1,8,true,0,true,false)==0u);
 assert(immersiveLiquidKind(-1,9,true,0,true,false)==0u);
 assert(immersiveLiquidKind(-1,6,true,0,false,false)==0u);
 assert(immersiveLiquidKind(-1,1,true,0,true,false)==0u);
 assert(immersiveLiquidKind(-1,1,true,8,false,false)==0u);
 assert(immersiveLiquidKind(0,0,false,8,true,true)==0u);
 unsigned expected[]={LM_FALL|LM_WATER,LM_FALL|LM_SLIME,LM_FALL|LM_BLOOD,LM_FALL|LM_LAVA,LM_FALL|LM_BLOOD,0,0,LM_FALL|LM_SLIME};
 for(int i=0;i<numtextures;++i){assert(immersiveLiquidKind(i,0,false,8,true,false)==expected[i]);assert(immersiveLiquidKind(i,0,false,0,true,false)==0u);}
 for(unsigned legacy=0;legacy<2048;++legacy)for(unsigned q=0;q<4;++q)for(unsigned m=0;m<=10;++m)for(unsigned d=0;d<=10;++d){
  unsigned n=legacy|(q<<LM_QUALITY_SHIFT)|(m<<LM_MOTION_SHIFT)|(d<<LM_DEPTH_SHIFT);
  unsigned k=unsigned(float(n));assert(k==n);assert((k&2047u)==legacy);assert(((k>>LM_QUALITY_SHIFT)&3u)==q);assert(((k>>LM_MOTION_SHIFT)&15u)==m);assert(((k>>LM_DEPTH_SHIFT)&15u)==d);
 }
 for(unsigned m=0;m<=4095;++m)for(unsigned k=0;k<=15;++k){unsigned n=m|(k<<LM_KIND_SHIFT);assert(unsigned(float(n))==n);assert((n&4095u)==m);assert(((n>>LM_KIND_SHIFT)&LM_KIND_MASK)==k);}
 puts("PASS: isolated actual C++ classification helper, fall allowlist, opaque/animation guards, 991232 camera flag and 65536 metadata packing cases.");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/'test.cpp';p.write_text(pre+helper+post);exe=Path(tmp)/'test';subprocess.run(['g++','-std=c++17','-O2','-I',str(root/'shaders'),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
