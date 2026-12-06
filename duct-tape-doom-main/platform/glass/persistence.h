#ifndef HF_GLASS_PERSISTENCE_H
#define HF_GLASS_PERSISTENCE_H
#include "simulation.h"
#include "save_tail.h"
#include <cstring>
namespace hfglass {
struct Saved { uint32_t line,seed; State state; };
// GL01 tail, little endian. Damage/holes persistent; transient debris omitted.
inline constexpr size_t recordBytes=16+8*16, footerBytes=12;
inline void put32(unsigned char *p,uint32_t n){for(unsigned i=0;i<4;++i)p[i]=(unsigned char)(n>>(i*8));}
inline uint32_t get32(const unsigned char*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline void putFloat(unsigned char*p,float f){uint32_t n;std::memcpy(&n,&f,4);put32(p,n);}
inline float getFloat(const unsigned char*p){uint32_t n=get32(p);float f;std::memcpy(&f,&n,4);return f;}
inline size_t write(const std::vector<Saved>&records,unsigned char*out,uint32_t now){
    if(records.empty()||records.size()>65536)return 0;
    size_t bytes=records.size()*recordBytes+footerBytes;if(!out)return bytes;
    for(const auto&r:records){const auto&s=r.state;put32(out,r.line);put32(out+4,r.seed);put32(out+8,s.damage);out[12]=(unsigned char)s.count;out[13]=s.broken;out[14]=s.detached;out[15]=0;
        for(unsigned i=0;i<8;++i){auto*p=out+16+i*16;const auto&m=s.marks[i];putFloat(p,m.x);putFloat(p+4,m.y);p[8]=m.radius;p[9]=m.thermal;p[10]=p[11]=0;put32(p+12,now>=m.born?std::min(105u,now-m.born):105u);}out+=recordBytes;
    }
    put32(out,(uint32_t)records.size());put32(out+4,(uint32_t)bytes);std::memcpy(out+8,"GL01",4);return bytes;
}
inline size_t read(const unsigned char*data,size_t length,std::vector<Saved>&out,uint32_t now){
    out.clear();if(!HF_GlassTailSize(data,length))return 0;
    const unsigned char*f=data+length-footerBytes;uint32_t n=get32(f),bytes=get32(f+4);
    if(!n||n>65536||bytes!=size_t(n)*recordBytes+footerBytes||bytes>length)return 0;
    const unsigned char*p=data+length-bytes;
    for(uint32_t j=0;j<n;++j,p+=recordBytes){Saved r{};r.line=get32(p);r.seed=get32(p+4);auto&s=r.state;s.damage=get32(p+8);s.count=p[12];s.broken=p[13]!=0;s.detached=p[14]!=0;
        if(s.damage>32||s.count>8||p[13]>1||p[14]>1||(s.detached&&!s.broken))continue;
        bool ok=true;unsigned hot=0;for(unsigned i=0;i<s.count;++i){auto*q=p+16+i*16;auto&m=s.marks[i];m.x=getFloat(q);m.y=getFloat(q+4);m.radius=q[8];m.thermal=q[9];uint32_t age=get32(q+12);m.born=now>=age?now-age:0;
            if(!std::isfinite(m.x)||!std::isfinite(m.y)||m.x<0||m.y<0||m.x>65536||m.y>65536||!m.radius||m.radius>15||m.thermal>4||age>105)ok=false;
            hot+=m.thermal!=0;
        }if(ok&&hot<=4)out.push_back(r);
    }return bytes;
}
}
#endif
