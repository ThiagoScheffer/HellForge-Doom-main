#include "../platform/infernal_fx_atlas.h"
#include "../platform/infernal_microfire.h"
#include <cassert>
#include <cstdio>
#include <fstream>
using namespace doom_infernal_fx;
int main(int argc,char **argv){
    auto data=atlas(),copy=atlas();assert(data==copy&&data.size()==524288);
    for(int tile=0;tile<16;++tile){int nonzero=0,levels[256]={},peak=0;
        for(int y=0;y<128;++y)for(int x=0;x<128;++x){size_t i=((tile/4*128+y)*512+tile%4*128+x)*2;int a=data[i+1];assert(data[i]==0);if(x<2||x>=126||y<2||y>=126)assert(a==0);nonzero+=a>0;++levels[a];peak=std::max(peak,a);}
        int distinct=0;for(auto n:levels)distinct+=n>0;assert(nonzero>5000&&distinct>80&&peak>80);
    }
    // Each of the eight animated density frames in each bank must differ.
    for(int bank=0;bank<2;++bank)for(int frame=0;frame<8;++frame){int diff=0,a=bank*8+frame,b=frameIndex(bank!=0,frame+1);
        for(int y=0;y<128;++y)for(int x=0;x<128;++x){int i=((a/4*128+y)*512+a%4*128+x)*2+1,j=((b/4*128+y)*512+b%4*128+x)*2+1;diff+=data[i]!=data[j];}assert(diff>1000);}
    if(argc==2){std::ofstream out(argv[1],std::ios::binary);out.write(reinterpret_cast<const char*>(data.data()),data.size());}
    Particle p;p.size=12;p.life=1;p.layer=Layer::Flame;auto early=sample(p,.2f),late=sample(p,.8f);assert(late.size>early.size&&late.emission<early.emission&&late.color[1]<early.color[1]);assert(sample(p,1).alpha==0);
    for(auto layer:{Layer::Smoke,Layer::Steam}){p.layer=layer;for(int i=0;i<=100;++i){auto v=sample(p,i*.01f);assert(v.emission==0&&!v.additive&&std::isfinite(v.alpha));}}
    // Actual staged budgets, deterministic trajectory, independent fixed-capacity pool.
    for(int q=0;q<3;++q){Config c;c.quality=q;c.density=1;c.smoke=1;c.surface=false;Pool a,b;a.reset(10);b.reset(10);
        a.burst({0,0,20},{1,0,0},c);b.burst({0,0,20},{1,0,0},c);
        auto open=[](Vec x,Vec d){return Contact{false,x+d,{},false};};
        a.tick(c,open);b.tick(c,open);a.tick(c,open);b.tick(c,open);
        auto quality_=quality(q);assert(a.particles.size()==size_t(1+quality_.core+quality_.flame+quality_.ember+quality_.smoke));assert(a.emitters.empty());
        for(size_t i=0;i<a.particles.size();++i){auto &x=a.particles[i];auto &y=b.particles[i];assert(x.seed==y.seed&&x.pos.x==y.pos.x&&x.pos.y==y.pos.y&&x.age==y.age);}
        for(int i=0;i<300;++i){if(i%3==0)a.burst({0,0,20},{1,0,0},c);a.tick(c,open);assert(a.particles.size()<=size_t(quality_.capacity)&&a.lastTraces<=quality_.capacity/2&&a.emitters.size()<=4);}
        for(int i=0;i<120;++i)a.tick(c,open);assert(a.particles.empty()&&a.emitters.empty());
        a.reset(11);assert(a.particles.empty()&&a.serial==11&&a.lastTraces==0);
    }
    for(bool wet:{false,true}){Config c;c.surface=true;c.steam=true;c.smoke=1;Pool a;a.reset(1);a.burst({0,0,20},{1,0,0},c);
        auto wall=[&](Vec x,Vec d){if(x.x+d.x>8&&d.x>0)return Contact{true,{7.8f,x.y,x.z},{-1,0,0},wet};return Contact{false,x+d,{},false};};
        bool found=false;for(int i=0;i<18;++i){a.tick(c,wall);assert(a.lastContacts<=6);for(auto &p:a.particles){assert(p.pos.x<=8.f);found|=p.layer==(wet?Layer::Steam:Layer::Surface);}}assert(found);
    }
    // Confirmed trace playback: no invented directions, bounded lifetime and pool.
    MicroFirePool micro;int terminal=0,contacts=0;
    auto open=[](Vec x,Vec d){return Contact{false,x+d,{},false};};
    auto emit=[&](const MicroFire &p,bool arrived,bool contact,bool){assert(p.pos.x<=384.001f);if(arrived){++terminal;contacts+=contact;}};
    for(int i=0;i<5;++i)micro.add({0,0,24},{384.f,float(i*4),24},i==0,i);
    assert(micro.items.size()==5);for(int n=0;n<20;++n)micro.tick(open,emit);
    assert(micro.items.empty()&&terminal==5&&contacts==1);
    for(int i=0;i<200;++i)micro.add({0,0,24},{192,0,24},false,i);
    assert(micro.items.size()==MicroFirePool::capacity);
    auto wall=[](Vec x,Vec d){return x.x+d.x>32?Contact{true,{31.8f,x.y,x.z},{-1,0,0},true}:Contact{false,x+d,{},false};};
    terminal=contacts=0;for(int n=0;n<20;++n){micro.tick(wall,emit);for(auto &p:micro.items)assert(p.pos.x<=32.f);}
    assert(micro.items.empty()&&terminal==20&&contacts==20);
    puts("PASS: bounded micro-fireball trace playback, terminal contact, dynamic obstruction and expiration");
    puts("PASS: deterministic 16-frame density atlas, padded borders, smooth lifetime curves, non-emissive vapor, staged Low/High/Ultra budgets, stress/expiry, contact cap and wet surface response");
}
