#ifndef WCF_UAC_SNIPER_DEFINITION_H
#define WCF_UAC_SNIPER_DEFINITION_H
#define WCF_UAC_SNIPER_ID 6
static const wcf_pose_t wcf_sniper_poses[]={
 {S_PISTOL2,1,"SRIFA0"}, {S_PISTOL3,44,"SRIFB0"},
 {S_PISTOL3,41,"SPRFA0"},{S_PISTOL3,38,"SPRFB0"},
 {S_PISTOL3,35,"SPRFC0"},{S_PISTOL3,31,"SPRFD0"},
 {S_PISTOL3,27,"SPRFE0"},{S_PISTOL3,22,"SPRFF0"},
 {S_PISTOL3,18,"SPRFE0"},{S_PISTOL3,14,"SPRFD0"},
 {S_PISTOL3,10,"SPRFG0"},{S_PISTOL3,7,"SPRFC0"},
 {S_PISTOL3,4,"SPRFB0"},{S_PISTOL3,1,"SPRFA0"}};
static const wcf_timing_t wcf_sniper_timing[]={{S_PISTOL2,3},{S_PISTOL3,46},{S_PISTOL4,1}};
#define WCF_UAC_SNIPER_DEFINITION {6,wp_chaingun,"UAC SNIPER","wcf_uac_sniper","UAC Sniper Rifle", \
 "105 base damage, bolt recovery and optional scope; shared bullets.","UAC SNIPER ACQUIRED","weapons/uac_sniper/assets.pk3", \
 "SPRFA0",{"SRIFA0","SRIFB0",0},"SRILA0","wcf/uac_sniper/fire",{S_PISTOL2,S_PISTOL3},MT_CHAINGUN,2002,"SNPSA0",{{0,0,119,65},{0,0,119,65},{0}},1, \
 wcf_sniper_poses,sizeof(wcf_sniper_poses)/sizeof(wcf_sniper_poses[0]),wcf_sniper_timing,sizeof(wcf_sniper_timing)/sizeof(wcf_sniper_timing[0]),S_PISTOL2,105,S_PISTOL3,35,"wcf/uac_sniper/bolt","SNIPER"}
#endif
