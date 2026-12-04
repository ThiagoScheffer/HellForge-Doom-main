#ifndef WCF_WEAPON_DEFINITION_H
#define WCF_WEAPON_DEFINITION_H
#include <stdint.h>
/* Stable module IDs 1..31; zero is the original native weapon. IDs are
   persistent, never reused. Host IDs are existing weapontype_t values. */
/* Optional presentation poses, ordered by descending remaining tics for each
   native state. A bounded per-instance timing override never edits states[]. */
typedef struct {int state,minTics; const char *sprite;} wcf_pose_t;
typedef struct {int state,tics;} wcf_timing_t;
typedef struct {
    uint8_t id,host;
    const char *name,*settingKey,*menuTitle,*help,*unlockMessage,*archive,*idle,*fire[3],*pickup,*sound;
    int attack[2];
    int pickupActor,pickupMapType;
    const char *recovery;
    int16_t flashRect[3][4]; /* source sprite pixel bounds, max exclusive */
    uint8_t firingSmoke;
    const wcf_pose_t *poses;
    unsigned poseCount;
    const wcf_timing_t *timings;
    unsigned timingCount;
    int attackStart; /* optional existing native attack state, zero = host */
    int gameDamage; /* optional fixed fictional game damage, zero = native */
    int cueState,cueTics;
    const char *cueSound;
    const char *wheelLabel; /* optional short sector label */
} wcf_definition_t;
#endif
