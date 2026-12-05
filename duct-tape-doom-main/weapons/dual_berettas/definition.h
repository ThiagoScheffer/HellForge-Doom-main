#ifndef WCF_DUAL_BERETTAS_DEFINITION_H
#define WCF_DUAL_BERETTAS_DEFINITION_H
#define WCF_DUAL_BERETTAS_ID 5
/* Both side tables are registered for image caching. P_WcfSprite chooses
   the active side using a persisted parity, never refire or ammo parity. */
static const wcf_pose_t wcf_dual_poses[]={
 {S_PISTOL2,2,"B92LA0"},{S_PISTOL2,1,"B92LB0"},
 {S_PISTOL3,4,"B92LC0"},{S_PISTOL3,3,"B92LD0"},{S_PISTOL3,2,"B92LE0"},{S_PISTOL3,1,"B92LF0"},
 {S_PISTOL2,2,"B92RA0"},{S_PISTOL2,1,"B92RB0"},
 {S_PISTOL3,4,"B92RC0"},{S_PISTOL3,3,"B92RD0"},{S_PISTOL3,2,"B92RE0"},{S_PISTOL3,1,"B92RF0"}};
static const wcf_timing_t wcf_dual_timing[]={{S_PISTOL2,2},{S_PISTOL3,4},{S_PISTOL4,1}};
#define WCF_DUAL_BERETTAS_DEFINITION {5,wp_pistol,"DUAL 92S","wcf_dual_berettas","Dual Berettas", \
 "Alternating semi-automatic pistols; 25% backpack acquisition, shared bullets.","BACKPACK: DUAL 92S ACQUIRED","weapons/dual_berettas/assets.pk3", \
 "B92IA0",{"B92LA0","B92RA0",0},"B92GA0","wcf/dual_berettas/fire",{S_PISTOL2,S_PISTOL3},-1,-1,0,{{0,0,124,60},{124,0,248,60},{0}},0, \
 wcf_dual_poses,sizeof(wcf_dual_poses)/sizeof(wcf_dual_poses[0]),wcf_dual_timing,sizeof(wcf_dual_timing)/sizeof(wcf_dual_timing[0]),S_PISTOL2,0,0,0,0,"DUAL"}
#endif
