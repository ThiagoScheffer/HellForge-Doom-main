#include "abyssal_health_balance.h"
#include "nullpoint_light.h"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){
    doom3d::AbyssalHealthMigration m;
    float gh=2,hr=2,marine=120;
    m.observe("abyssal_ghoul_health",2);m.observe("abyssal_hellrevenant_health",2);m.observe("abyssal_marine_health",120);
    m.finish(gh,hr,marine);assert(gh==4&&hr==4&&marine==240);
    // A newly written cfg with the marker can read the marker after values, too.
    m.observe("abyssal_ghoul_health",4);m.observe("abyssal_hellrevenant_health",4);m.observe("abyssal_marine_health",240);
    assert(m.observe("abyssal_health_balance_version",2));m.finish(gh,hr,marine);assert(gh==4&&hr==4&&marine==240);
    // Fresh defaults and incomplete old cfg do not double missing keys.
    m.finish(gh,hr,marine);assert(gh==4&&hr==4&&marine==240);
    gh=3; m.observe("abyssal_ghoul_health",3);m.finish(gh,hr,marine);assert(gh==6&&hr==4&&marine==240);
    marine=200; m.observe("abyssal_marine_health",200);m.finish(gh,hr,marine);assert(marine==400);
    auto a=doom_wcf::nullLight(-1),b=doom_wcf::nullLight(0),c=doom_wcf::nullLight(100),d=doom_wcf::nullLight(108);
    assert(a.radius==0&&a.strength==0&&b.radius==72&&c.radius==144&&d.radius==160);
    assert(std::abs(b.strength-.18f)<1e-5f&&std::abs(c.strength-.85f)<1e-5f&&std::abs(d.strength-1.4f)<1e-5f);
    for(int i=0;i<=255;++i){assert(doom_wcf::nullEmission(0,i,true)==0);assert(doom_wcf::nullEmission(i,0,true)==0);assert(doom_wcf::nullEmission(i,255,true)>=i);assert(doom_wcf::nullEmission(i,255,false)==i);}
    puts("C++ presentation: legacy configuration migration, marker ordering, partial config, fresh defaults, light limits and authored alpha/brightmap support PASS");
}
