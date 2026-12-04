#ifndef WCF_BOLT_RIFLE_DEFINITION_H
#define WCF_BOLT_RIFLE_DEFINITION_H
#define WCF_BOLT_RIFLE_ID 2
/* Existing pistol action + per-instance recovery using the stock state chain.
   The host remains Chaingun (category 4, clip reserve). No new native states. */
static const wcf_pose_t wcf_bolt_poses[]={
    {S_PISTOL2,1,"SAKOB0"},
    {S_PISTOL3,39,"SAKOC0"},{S_PISTOL3,36,"SAKOD0"},
    {S_PISTOL3,33,"SAKOE0"},{S_PISTOL3,30,"SAKOF0"},
    {S_PISTOL3,25,"SAKOG0"},{S_PISTOL3,20,"SAKOH0"},
    {S_PISTOL3,15,"SAKOI0"},{S_PISTOL3,12,"SAKOJ0"},
    {S_PISTOL3,9,"SAKOK0"},{S_PISTOL3,6,"SAKOL0"},
    {S_PISTOL3,4,"SAKOM0"},{S_PISTOL3,1,"SAKOA0"}
};
static const wcf_timing_t wcf_bolt_timing[]={ {S_PISTOL2,2},{S_PISTOL3,41},{S_PISTOL4,1} };
#define WCF_BOLT_RIFLE_DEFINITION {WCF_BOLT_RIFLE_ID,wp_chaingun,"BOLT RIFLE","wcf_bolt_rifle","Bolt Rifle", \
    "Native single-shot controller and bolt animation; shared bullets.","BOLT RIFLE ACQUIRED","weapons/bolt_rifle/assets.pk3", \
    "SAKOA0",{"SAKOB0",0,0},"SAKPA0","wcf/bolt_rifle/fire",{S_PISTOL2,S_PISTOL3},MT_CHAINGUN,2002,0,{{48,40,112,76},{0},{0}},1, \
    wcf_bolt_poses,sizeof(wcf_bolt_poses)/sizeof(wcf_bolt_poses[0]),wcf_bolt_timing,sizeof(wcf_bolt_timing)/sizeof(wcf_bolt_timing[0]),S_PISTOL2,75,S_PISTOL3,32,"wcf/bolt_rifle/bolt","BOLT"}
#endif
