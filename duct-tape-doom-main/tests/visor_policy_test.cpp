#include "../platform/visor_effects.h"
#include <cassert>
#include <cstdio>
int main(){unsigned checks=0;
#define CHECK(x) do{++checks;assert(x);}while(0)
 doom_visor::Film f;f.impact(1,10,129);CHECK(f.blood==0);f.impact(2,10,32);CHECK(f.blood>0);float b=f.blood;
 f.impact(2,10,0);CHECK(f.blood==b);f.impact(3,10,0);CHECK(f.blood>b&&f.blood<=1);
 for(int i=0;i<360;++i){f.tick(0,4,1.f/35);}CHECK(f.blood<.001f);
 for(int dry=1;dry<=10;++dry){f={};for(int i=0;i<350;++i)f.tick(1,dry,1.f/35);CHECK(f.water==1);for(int i=0;i<dry*35+1;++i)f.tick(0,dry,1.f/35);CHECK(f.water<.001f);}
 f={};for(int i=0;i<350;++i)f.tick(0,4,1.f/35,1);CHECK(f.crimson==1);CHECK(f.water==1);for(int i=0;i<141;++i)f.tick(0,4,1.f/35);CHECK(f.water<.001f&&f.crimson<.001f);
 for(int i=0;i<=1000;++i){float r=i/1000.f;float s=doom_visor::radialScale(r,.04f);CHECK(s>=.96f&&s<=1);if(r<=.16f)CHECK(s==1);}
 CHECK(doom_visor::curvature(-1)==0);CHECK(doom_visor::curvature(2)==.04f);
 printf("PASS visor film, drying and curvature: %u checks\n",checks);
}
