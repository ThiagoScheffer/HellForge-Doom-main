#include "../platform/kinetic_feedback.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace doom_kinetic;
static unsigned checks;
static void check(bool ok,const char *description) {
    ++checks;if(!ok){std::fprintf(stderr,"FAIL: %s\n",description);std::exit(1);}
}
static bool close(float a,float b,float eps=1e-5f){return std::abs(a-b)<=eps;}
static Contact hit(std::uintptr_t id,int lost,float distance,Material m=Material::Organic,bool punch=false) {
    return {id,0,0,20,distance,lost,m,punch};
}
int main() {
    const Weapon weapons[]={Weapon::Chaingun,Weapon::Shotgun,Weapon::SuperShotgun,Weapon::Rocket,Weapon::BFG};
    const float degrees[]={.22f,.65f,1.2f,.9f,1.5f},seconds[]={.120f,.160f,.240f,.220f,.320f};
    for(unsigned w=0;w<5;++w){
        const auto p=profile(weapons[w]);check(close(p.degrees,degrees[w])&&close(p.seconds,seconds[w]),"approved profile");
        check(envelope(-.001f,p.seconds)==0&&envelope(0,p.seconds)==0&&envelope(p.seconds,p.seconds)==0,"pulse endpoints");
        check(close(envelope(p.seconds*.12f,p.seconds),1),"peak");
        float previous=0;
        for(int i=0;i<=1200;++i){
            const float t=p.seconds*float(i)/1200.f,v=envelope(t,p.seconds);
            check(v>=0&&v<=1&&std::isfinite(v),"bounded envelope");
            check(i<=144?v>=previous-1e-5f:v<=previous+1e-5f,"single rise and recovery");previous=v;
        }
        Kick k;k.fire(weapons[w],42.0);
        check(close(k.degrees(42.+p.seconds*.12,1),p.degrees),"peak from event timestamp");
        check(k.degrees(42.+p.seconds+.001,1)==0&&k.degrees(42.05,0)==0,"zero on completion/disable");
        // Different render cadences sample the same time function, with no frame-dependent integration.
        for(int fps: {30,60,144,240}){
            Kick other;other.fire(weapons[w],42.0);
            for(int f=0;f<fps;++f){const double time=42.+double(f)/fps;
                check(close(other.degrees(time,1),k.degrees(time,1)),"frame cadence independent");}
        }
    }
    Kick k;k.fire(Weapon::None,1);check(k.degrees(1.05,2)==0,"excluded weapon");
    for(int i=0;i<20;++i)k.fire(Weapon::BFG,1);
    check(close(k.degrees(1.+.32*.12,2),3),"stacked impulse limit");
    k.clear();check(k.degrees(1.05,1)==0,"lifecycle reset");
    check(k.degrees(std::numeric_limits<double>::infinity(),1)==0,"invalid time");
    for(int i=-30;i<=30;++i){
        const float a=i*.001f,look=.4f;
        float f[4]={std::cos(look),0,std::sin(look),123},u[4]={-std::sin(look),0,std::cos(look),456};
        const float orig[3]={f[0],f[1],f[2]};rotatePitch(f,u,a);
        float dot=0,ff=0,uu=0,oldF=0,oldU=0;
        for(int j=0;j<3;++j){dot+=f[j]*u[j];ff+=f[j]*f[j];uu+=u[j]*u[j];oldF+=orig[j]*f[j];oldU+=orig[j]*u[j];}
        check(close(dot,0)&&close(ff,1)&&close(uu,1),"orthonormal camera basis");
        check(close(oldU/oldF*1.45f,aimOffset(a,1.45f)),"crosshair reprojects original aim");
        check(f[3]==123&&u[3]==456,"preserve packed camera components");
        rotatePitch(f,u,-a);check(close(f[0],orig[0])&&close(f[2],orig[2]),"flashlight inverse rotation");
    }
    check(bodyResponse(0,100,1)==0&&bodyResponse(10,100,0)==0,"body response disabled");
    for(int health:{1,20,100,1000,4000})for(int lost=1;lost<500;++lost){
        const float a=bodyResponse(lost,health,1),b=bodyResponse(lost+1,health,1);
        check(a>=0&&a<=1&&b>=a-1e-5f,"bounded monotonic body response");
        check(bodyResponse(lost,health,2)<=1,"body strength cap");
    }
    Batch batch;
    check(!batch.add(hit(0,10,10)),"invalid identity rejected");
    check(!batch.add(hit(1,0,10)),"no confirmed loss rejected");
    check(!batch.add(hit(1,10,1200)),"inaudible rejected");
    check(!batch.add(hit(1,10,10,Material::Native)),"native material retained");
    for(int i=0;i<20;++i)check(batch.add(hit(5,5,100)),"aggregate one target");
    check(batch.count==1&&batch.items[0].lost==100,"pellet aggregation");
    check(batch.add(hit(5,15,100,Material::Metal,true))&&batch.items[0].material==Material::Metal&&batch.items[0].punch,"strongest verified material and punch marker");
    check(batch.contains(5)&&!batch.contains(6),"legacy cue coordination lookup");
    batch.clear();
    for(unsigned i=1;i<=maxContacts;++i)check(batch.add(hit(i,1,1100)),"bounded buffer fill");
    check(batch.count==maxContacts&&batch.add(hit(1000,100,5))&&batch.count==maxContacts,"replace weak contact when full");
    batch.prioritize();check(batch.items[0].actor==1000,"strong nearby contact prioritized");
    check(maxSoundsPerTic==3,"playback budget");
    for(unsigned i=1;i<batch.count;++i)check(batch.items[i-1].priority()>=batch.items[i].priority(),"stable priority ordering");
    for(int lost=1;lost<=1000;++lost){
        check(soundLevel(lost,false,.75f)>=0&&soundLevel(lost,false,.75f)<=.5251f,"bounded volume");
        check(soundLevel(lost,true,.75f)<soundLevel(lost,false,.75f),"restrained punch supplement");
    }
    check(soundLevel(10,false,0)==0&&soundLevel(0,false,1)==0,"mute and no loss");
    std::printf("Kinetic feedback: %u checks passed\n",checks);
}
