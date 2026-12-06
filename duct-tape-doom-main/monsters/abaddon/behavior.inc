/* HELLFORGE native Abaddon attack profile, included by p_abyssal_modules.inc. */
static void amAbaddonAttack(mobj_t *a,am_record_t *r){
    if((r->attack++&1u)==0){amFire(a,MT_HEADSHOT,-4);amFire(a,MT_HEADSHOT,4);}
    else{amFire(a,MT_TROOPSHOT,-8);amFire(a,MT_TROOPSHOT,0);amFire(a,MT_TROOPSHOT,8);}
}
