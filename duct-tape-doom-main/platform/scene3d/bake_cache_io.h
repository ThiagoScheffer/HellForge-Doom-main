// Bounded scratch for the existing format-1 byte-run codec. The decoded
// payload remains staged until its checksum is verified by BakeCache.
#ifndef HELLFORGE_BAKE_CACHE_IO_H
#define HELLFORGE_BAKE_CACHE_IO_H
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <ostream>
#include <vector>
namespace doom3d::bake_cache_io {
inline constexpr size_t scratchBytes=64*1024;
inline constexpr uint64_t entryLimit=128ull*1024*1024;
// Worst-case literal packet overhead, unchanged from the format-1 reader.
inline constexpr uint64_t encodedLimit(uint64_t decoded) {
    return decoded+decoded/128+16;
}
// Visit each contiguous span in logical cache-field order. The caller has
// already validated count/stride/row/gap and the underlying field storage.
template<class Byte,class Visit> void spans(Byte *p,size_t count,size_t stride,size_t width,
                                             size_t row,size_t gap,const Visit &visit) {
    if(!count)return;
    if(!gap)row=count;
    size_t at=0;
    while(at<count) {
        const size_t n=std::min(row,count-at);
        Byte *base=p+at*stride+(gap?(at/row)*gap:0);
        if(stride==width)visit(base,n*width);
        else for(size_t i=0;i<n;++i)visit(base+i*stride,width);
        at+=n;
    }
}
// Identical packetization to the legacy vector encoder, but writes packets
// through a bounded buffer. No second payload-sized compressed allocation.
inline bool encode(const std::vector<uint8_t> &data,std::ostream &out,uint64_t &written) {
    std::array<char,scratchBytes> buffer;
    size_t used=0;written=0;
    auto flush=[&] {
        if(used) {
            out.write(buffer.data(),static_cast<std::streamsize>(used));
            if(!out)return false;
            written+=used;used=0;
        }
        return true;
    };
    auto append=[&](const uint8_t *p,size_t n) {
        if(n>buffer.size()-used&&!flush())return false;
        std::memcpy(buffer.data()+used,p,n);used+=n;return true;
    };
    for(size_t i=0;i<data.size();) {
        size_t run=1;while(run<128&&i+run<data.size()&&data[i+run]==data[i])++run;
        if(run>=3) {
            const uint8_t packet[]={uint8_t(128+run-1),data[i]};
            if(!append(packet,2))return false;
            i+=run;continue;
        }
        const size_t begin=i;i+=run;
        while(i<data.size()&&i-begin<128) {
            if(i+2<data.size()&&data[i]==data[i+1]&&data[i]==data[i+2])break;
            ++i;
        }
        const uint8_t tag=uint8_t(i-begin-1);
        if(!append(&tag,1)||!append(data.data()+begin,i-begin))return false;
    }
    return flush();
}
// Consume exactly encodedSize bytes. Reject truncated, overlong and
// overflowing packets before any caller-visible cache channels are changed.
inline bool decode(std::istream &in,uint64_t encodedSize,std::vector<uint8_t> &out,size_t expected) {
    if(expected>entryLimit||encodedSize>encodedLimit(expected))return false;
    std::array<char,scratchBytes> buffer;
    size_t at=0,end=0;uint64_t remaining=encodedSize;
    auto read=[&](uint8_t *p,size_t n) {
        while(n) {
            if(at==end) {
                if(!remaining)return false;
                end=static_cast<size_t>(std::min<uint64_t>(remaining,buffer.size()));at=0;
                in.read(buffer.data(),static_cast<std::streamsize>(end));
                if(!in)return false;
                remaining-=end;
            }
            const size_t copy=std::min(n,end-at);
            std::memcpy(p,buffer.data()+at,copy);p+=copy;at+=copy;n-=copy;
        }
        return true;
    };
    out.resize(expected);size_t used=0;
    while(remaining||at<end) {
        uint8_t tag;
        if(!read(&tag,1))return false;
        const size_t count=(tag&127)+1;
        if(count>expected-used)return false;
        if(tag&128) {
            uint8_t value;if(!read(&value,1))return false;
            std::memset(out.data()+used,value,count);
        } else if(!read(out.data()+used,count))return false;
        used+=count;
    }
    return used==expected;
}
}
#endif
