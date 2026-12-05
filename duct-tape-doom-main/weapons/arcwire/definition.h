#ifndef WCF_ARCWIRE_DEFINITION_H
#define WCF_ARCWIRE_DEFINITION_H
#define WCF_ARCWIRE_ID 7
/* Extra visual resources are registered as non-weapon poses for cache access. */
static const wcf_pose_t wcf_arc_assets[]={
 {S_NULL,1,"HLFLA0"},{S_NULL,1,"HLFLB0"},{S_NULL,1,"HLFLC0"},{S_NULL,1,"HLFLD0"},
 {S_NULL,1,"HLFDA0"},{S_NULL,1,"HLFDB0"},{S_NULL,1,"HLFDC0"},{S_NULL,1,"HLFDD0"}};
#define WCF_ARCWIRE_DEFINITION {7,wp_plasma,"ARCWIRE","wcf_arcwire","HM1A2 ArcWire Rifle", \
 "Experimental paired orange energy nodes and a swept damaging filament; 3 cells per pair.","ARCWIRE RIFLE ACQUIRED","weapons/arcwire/assets.pk3", \
 "HLFGA0",{"HLFGB0","HLFGC0",0},"HLGPA0","wcf/arcwire/fire",{S_PLASMA1,S_PLASMA2},MT_MISC28,2004,"HLFGD0",{{0,0,104,58},{0,0,104,58},{0}},0, \
 wcf_arc_assets,sizeof(wcf_arc_assets)/sizeof(wcf_arc_assets[0]),0,0,0,0,0,0,0,"ARCWIRE"}
#endif
