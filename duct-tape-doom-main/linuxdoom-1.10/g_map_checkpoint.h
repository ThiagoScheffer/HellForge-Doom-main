#ifndef HF_MAP_CHECKPOINT_H
#define HF_MAP_CHECKPOINT_H
/* Original HELLFORGE map-entry checkpoint policy. Two alternating files
 * protect the previous completed write even if a new write is interrupted. */
#include <string.h>
static inline int HF_CheckpointAllowed(int enabled,int live,int user,int net,int demo,int recording,int arcade,int director){
    return enabled&&live&&user&&!net&&!demo&&!recording&&!arcade&&!director;
}
static inline unsigned HF_CheckpointNext(unsigned last){return last==1?2:1;}
static inline int HF_CheckpointMapMatches(const unsigned char *header,unsigned episode,unsigned map){
    /* Native save prefix: description[24], version[16], skill, episode, map. */
    return header[41]==episode&&header[42]==map;
}
#endif
