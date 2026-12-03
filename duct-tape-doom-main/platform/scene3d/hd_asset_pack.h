#pragma once
// HFHDART v1: little-endian fixed 72-byte header, then one or two zlib streams.
// No native struct casts or unbounded allocations. Metadata must match the
// compiled shader layout. CRC32 detects accidental corruption, not authenticity.
#include <miniz.h>
#include <array>
#include <vector>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <algorithm>
namespace hd_asset {
constexpr size_t headerSize=72, maxPackBytes=14000000;
struct Spec {uint32_t id,width,height,levels,count,materialChannels; const char *name;};
struct Stream {uint32_t channels,packed,decoded,packedCRC,decodedCRC; size_t offset;};
struct Pack {std::array<Stream,2> streams{};};
inline uint32_t u32(const unsigned char *p) {
    return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
}
inline bool parse(const std::vector<unsigned char> &data,const Spec &spec,Pack &out) {
    if(data.size()<headerSize||data.size()>maxPackBytes||spec.count<1||spec.count>2||
       !spec.width||!spec.height||spec.width>4096||spec.height>4096||!spec.levels||spec.levels>13)return false;
    const auto *p=data.data();
    if(std::memcmp(p,"HFHDART\0",8)||u32(p+8)!=1||u32(p+12)!=spec.id||u32(p+16)!=spec.width||
       u32(p+20)!=spec.height||u32(p+24)!=spec.levels||u32(p+28)!=spec.count)return false;
    size_t offset=headerSize; Pack candidate{};
    for(uint32_t i=0;i<2;++i) {
        const auto *q=p+32+i*20;
        if(i>=spec.count) {for(int k=0;k<5;++k)if(u32(q+4*k))return false;continue;}
        Stream st{u32(q),u32(q+4),u32(q+8),u32(q+12),u32(q+16),offset};
        if(st.channels!=(i==0?4u:spec.materialChannels)||!st.packed||st.packed>data.size()-offset)return false;
        uint64_t bytes=0;
        for(uint32_t l=0;l<spec.levels;++l)
            bytes+=uint64_t(std::max(1u,spec.width>>l))*std::max(1u,spec.height>>l)*st.channels;
        if(bytes!=st.decoded||bytes>90000000u||uint32_t(mz_crc32(0,p+offset,st.packed))!=st.packedCRC)return false;
        candidate.streams[i]=st;offset+=st.packed;
    }
    if(offset!=data.size())return false;
    out=candidate;return true;
}
inline bool decode(const std::vector<unsigned char> &data,const Stream &st,std::vector<unsigned char> &pixels) {
    if(st.offset>data.size()||st.packed>data.size()-st.offset||!st.decoded||st.decoded>90000000u)return false;
    pixels.resize(st.decoded);mz_ulong bytes=static_cast<mz_ulong>(pixels.size());
    if(mz_uncompress(pixels.data(),&bytes,data.data()+st.offset,static_cast<mz_ulong>(st.packed))!=MZ_OK||
       bytes!=pixels.size()||uint32_t(mz_crc32(0,pixels.data(),pixels.size()))!=st.decodedCRC) {pixels.clear();return false;}
    return true;
}
inline constexpr Spec specs[]={
    {2,2240,3120,5,2,4,"phobos"}, {3,2208,1856,5,2,4,"deimos"},
    {4,2400,1648,5,2,4,"megacity"}, {5,2464,1504,5,2,4,"industrial"},
    {7,2624,2768,5,2,1,"inferno"}, {8,1024,1024,11,1,0,"mars"}
};
inline const Spec *specFor(int id) {for(const auto &s:specs)if(int(s.id)==id)return &s;return nullptr;}
}
