/* HELLFORGE native Azazel attack profile, included by p_abyssal_modules.inc. */
static void amAzazelAttack(mobj_t *a,am_record_t *r){
    S_StartSound(a,sfx_claw);
    if((r->attack++%3u)==2){amFire(a,MT_BRUISERSHOT,-8);amFire(a,MT_HEADSHOT,0);amFire(a,MT_BRUISERSHOT,8);}
    else amFire(a,r->attack&1u?MT_BRUISERSHOT:MT_HEADSHOT,0);
}
