#pragma once
#include <cstddef>
#include <vector>
namespace hd_asset {
// Each chunk is a complete group of base64 quartets; no implicit string terminators.
template<class Chunk> bool decodeBase64(const Chunk* chunks,std::size_t count,std::size_t expected,std::vector<unsigned char>& result) {
    result.clear(); result.reserve(expected);
    auto value=[](unsigned char c)->int {if(c>='A'&&c<='Z')return c-'A';if(c>='a'&&c<='z')return c-'a'+26;if(c>='0'&&c<='9')return c-'0'+52;if(c=='+')return 62;if(c=='/')return 63;return -1;};
    bool ended=false;
    for(std::size_t j=0;j<count;++j){
        if(chunks[j].size%4!=0)return false;
        for(std::size_t i=0;i<chunks[j].size;i+=4){
            if(ended)return false;
            const char* p=chunks[j].data+i;
            int a=value(p[0]),b=value(p[1]),c=value(p[2]),d=value(p[3]);
            if(a<0||b<0||(c<0&&p[2]!='=')||(d<0&&p[3]!='='))return false;
            if(c<0&&(d>=0||(b&15)))return false;
            if(d<0&&c>=0&&(c&3))return false;
            if(result.size()>=expected)return false;
            result.push_back(static_cast<unsigned char>((a<<2)|(b>>4)));
            if(c>=0){if(result.size()>=expected)return false;result.push_back(static_cast<unsigned char>((b<<4)|(c>>2)));}
            if(d>=0){if(result.size()>=expected)return false;result.push_back(static_cast<unsigned char>((c<<6)|d));}
            ended=c<0||d<0;
        }
    }
    return result.size()==expected;
}
}
