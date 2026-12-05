#ifndef WCF_NULLPOINT_DEFINITION_H
#define WCF_NULLPOINT_DEFINITION_H
#define WCF_NULLPOINT_ID 8
static const wcf_pose_t wcf_null_assets[]={ {S_NULL,1,"STPOB0"},{S_NULL,1,"STPOC0"},{S_NULL,1,"STPOD0"},{S_NULL,1,"STPOE0"},{S_NULL,1,"STPRA0"} };
#define WCF_NULLPOINT_DEFINITION {8,wp_plasma,"NULLPOINT","wcf_nullpoint","NullPoint Rifle", \
 "Charged violet lance with a short implosion; 8-20 cells.","NULLPOINT RIFLE ACQUIRED","weapons/nullpoint/assets.pk3", \
 "STPOA0",{"STPOF0","STPOG0","STPOH0"},"STPPA0","wcf/nullpoint/fire",{S_PLASMA1,S_PLASMA2},MT_MISC28,2004,0,{{0},{0},{0}},0, \
 wcf_null_assets,sizeof(wcf_null_assets)/sizeof(wcf_null_assets[0]),0,0,0,0,0,0,0,"NULLPOINT"}
#endif
