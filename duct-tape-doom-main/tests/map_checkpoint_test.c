#include <assert.h>
#include <stdio.h>
#include "../linuxdoom-1.10/g_map_checkpoint.h"
int main(void){
    assert(HF_CheckpointAllowed(1,1,1,0,0,0,0,0));
    for(unsigned i=0;i<256;++i){int b[8];for(int j=0;j<8;++j)b[j]=(i>>j)&1;assert(!!HF_CheckpointAllowed(b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7])==(i==7));}
    unsigned last=0;for(int i=0;i<100;++i){last=HF_CheckpointNext(last);assert(last==(unsigned)(1+i%2));}
    unsigned char header[43]={0};header[41]=2;header[42]=17;
    assert(HF_CheckpointMapMatches(header,2,17));assert(!HF_CheckpointMapMatches(header,1,17));assert(!HF_CheckpointMapMatches(header,2,18));
    puts("Map checkpoint policy: 256 mode combinations, 100 alternating writes, map identity passed");
}
