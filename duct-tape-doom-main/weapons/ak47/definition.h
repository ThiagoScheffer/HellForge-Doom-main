#ifndef WCF_AK47_DEFINITION_H
#define WCF_AK47_DEFINITION_H
#define WCF_AK47_ID 4
static const wcf_pose_t wcf_ak_poses[]={
 {S_CHAIN1,3,"AK4FA0"},{S_CHAIN1,1,"AK47A0"},
 {S_CHAIN2,3,"AK4FB0"},{S_CHAIN2,1,"AK47B0"}};
static const wcf_timing_t wcf_ak_timing[]={{S_CHAIN1,3},{S_CHAIN2,3}};
#define WCF_AK47_DEFINITION {4,wp_chaingun,"AK47","wcf_ak47","AK47 Assault Rifle", \
 "Native automatic rifle; 1 bullet per discharge, shared pickup conversion.","AK47 ACQUIRED","weapons/ak47/assets.pk3", \
 "AK47A0",{"AK4FA0","AK4FB0",0},"AK4IA0","wcf/ak47/fire",{S_CHAIN1,S_CHAIN2},MT_CHAINGUN,2002,0,{{0,0,88,50},{0,0,93,60},{0}},1, \
 wcf_ak_poses,sizeof(wcf_ak_poses)/sizeof(wcf_ak_poses[0]),wcf_ak_timing,sizeof(wcf_ak_timing)/sizeof(wcf_ak_timing[0]),0,0,0,0,0,"AK47"}
#endif
