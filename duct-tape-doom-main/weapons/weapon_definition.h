#ifndef WCF_WEAPON_DEFINITION_H
#define WCF_WEAPON_DEFINITION_H
#include <stdint.h>
/* Stable module IDs 1..31; zero is the original native weapon. IDs are
   persistent, never reused. Host IDs are existing weapontype_t values. */
typedef struct {
    uint8_t id,host;
    const char *name,*settingKey,*menuTitle,*help,*unlockMessage,*archive,*idle,*fire[3],*pickup,*sound;
    int attack[2];
    int pickupActor,pickupMapType;
    const char *recovery;
    int16_t flashRect[3][4]; /* source sprite pixel bounds, max exclusive */
    uint8_t firingSmoke;
} wcf_definition_t;
#endif
