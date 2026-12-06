#ifndef HF_GLASS_SAVE_TAIL_H
#define HF_GLASS_SAVE_TAIL_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
static inline uint32_t HF_GlassLE32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static inline size_t HF_GlassTailSize(const unsigned char *p,size_t length){
    if(!p||length<12||memcmp(p+length-4,"GL01",4))return 0;
    uint32_t n=HF_GlassLE32(p+length-12),bytes=HF_GlassLE32(p+length-8);
    return n&&n<=65536&&bytes==(size_t)n*144+12&&bytes<=length?bytes:0;
}
#endif
