#include "../platform/glass/simulation.h"
#include "../platform/glass/persistence.h"
#include "../platform/glass/audio_pcm.h"
#include "../platform/glass_fracture.h"
#include "../linuxdoom-1.10/p_ucas_rules.h"
#include <cassert>
#include <cstdio>
#include <limits>
int main(){using namespace hfglass;using K=Impact;
 for(unsigned seed=0;seed<2;++seed){State s;for(unsigned i=1;i<=4+seed;++i){auto r=hit(s,K::Rifle,i,10*i,20,0,seed);assert(r.changed&&r.shatter==(i==4+seed));}assert(s.broken&&!s.detached);assert(hit(s,K::Blast,99,20,20,0,seed).destroy);assert(!hit(s,K::Blast,100,20,20,0,seed).changed);}
 State s;assert(hit(s,K::Bolo,5,20,20,0,1).changed);assert(hit(s,K::Bolo,5,40,20,0,1).changed);assert(s.count==2&&s.damage==1);assert(!hit(s,K::Rifle,5,50,20,0,1).changed);
 for(auto k:{K::Shotgun,K::Hellfire,K::Blast}){State z;assert(hit(z,k,1,1,1,0,0).shatter);assert(z.detached==(k==K::Blast));}
 for(auto k:{K::Plasma,K::Ion,K::Thermal,K::Arc}){State z;assert(hit(z,k,1,32,24,100,1).thermal);assert(z.count==1&&z.marks[0].radius==radius(k));assert(heat(z.marks[0],100)==15&&heat(z.marks[0],205)==0);auto p=pack(z.marks[0],64,48,100);assert((p[1]&15)==radius(k));assert((p[0]&65535)==32768);}
 State z;assert(hit(z,K::Slug,1,20,20,0,1).changed&&z.damage==2);assert(!hit(z,K::Rifle,2,NAN,0,0,1).changed);assert(openness(z)==18);assert(strength(0,Profile::Screen)==2&&strength(0,Profile::Fixture)==2&&strength(0,Profile::Visor)==6&&strength(0,Profile::Reinforced)==8);
 State t;hit(t,K::Ion,1,30,20,100,1);std::vector<Saved> a{{4,1,t},{5,0,s}},b;std::vector<unsigned char> bytes(write(a,nullptr,120)+17,0);auto n=write(a,bytes.data()+17,120);assert(HF_GlassTailSize(bytes.data(),bytes.size())==n);assert(read(bytes.data(),bytes.size(),b,120)==n&&b.size()==2&&b[0].state.marks[0].born==100&&b[1].state.count==2);bytes.back()='X';assert(!read(bytes.data(),bytes.size(),b,120));
 for(int q=0;q<4;++q){auto f=doom_glass::fracture(256,128,60,40,17,shardLimit(q));assert(!f.empty()&&f.size()<=shardLimit(q));double area=0;for(auto &x:f){area+=x.area;assert(!doom_glass::raster(x.points).bands.empty());}assert(std::abs(area-32768)<5);}
 assert(ucas::affinity(MT_UNDEAD,ucas::M16)==65&&!ucas::sniperExecution(MT_UNDEAD));assert(ucas::sniperExecution(MT_TROOP));for(auto w:{ucas::M16,ucas::Ak,ucas::Bolt,ucas::Sniper})assert(ucas::resistantDamage(100,ucas::skeletalResistance(w))==ucas::affinity(MT_UNDEAD,w));assert(ucas::resistantDamage(1,60)==1);assert(ucas::resistantDamage(300,70)==210);
 for(int rate:{4000,11025,22050,44100,192000})for(int ch:{1,2}){doommod::Audio audio;audio.rate=rate;audio.channels=ch;audio.pcm.resize(rate/10*ch);for(size_t i=0;i<audio.pcm.size();++i)audio.pcm[i]=.5f*std::sin(i*.05);int len;auto *p=convert(audio,&len);assert(p&&std::abs(len-2205)<6&&p[len-1]==128);free(p);audio.pcm[0]=NAN;assert(!convert(audio,&len));}
 puts("glass simulation, save tail, fracture, skeletal balance, PCM tests passed");}
