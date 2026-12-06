#ifndef WCF_SRSG_DEFINITION_H
#define WCF_SRSG_DEFINITION_H
#define WCF_SRSG_ID 9
/* Native shotgun states; module-local 31-tic Birdshot / 62-tic Bolo cycle. */
static const wcf_pose_t wcf_srsg_poses[]={
 {S_SGUN2,1,"SRSGB0"},{S_SGUN3,1,"SRSGC0"},
 {S_SGUN4,1,"SRSGE0"},{S_SGUN5,2,"SRSGF0"},{S_SGUN5,1,"SRSGG0"},
 {S_SGUN6,2,"SRSGH0"},{S_SGUN6,1,"SRSGI0"},
 {S_SGUN7,6,"SRSGJ0"},{S_SGUN7,4,"SRSGK0"},{S_SGUN7,2,"SRSGL0"},{S_SGUN7,1,"SRSGM0"},
 {S_SGUN8,6,"SRSGL0"},{S_SGUN8,5,"SRSGJ0"},{S_SGUN8,4,"SRSGI0"},
 {S_SGUN8,3,"SRSGH0"},{S_SGUN8,2,"SRSGF0"},{S_SGUN8,1,"SRSGE0"},
 {S_NULL,1,"BOLOA0"}};
static const wcf_timing_t wcf_srsg_timing[]={
 {S_SGUN1,2},{S_SGUN2,2},{S_SGUN3,2},{S_SGUN4,2},{S_SGUN5,3},
 {S_SGUN6,3},{S_SGUN7,8},{S_SGUN8,6},{S_SGUN9,3}};
#define WCF_SRSG_DEFINITION {WCF_SRSG_ID,wp_shotgun,"SUPER RIOT SHOTGUN","wcf_srsg","Super Riot Shotgun", \
 "Fast Birdshot and optional Bolo ammunition; replaces eligible map Shotgun pickups in Doom and Doom II.","SRSG ACQUIRED","weapons/srsg/assets.pk3", \
 "SRSGA0",{"SRSGB0","SRSGC0",0},"SRSGD0","wcf/srsg/fire",{S_SGUN2,S_SGUN3},MT_SHOTGUN,2001,0,{{16,0,72,25},{10,0,77,41},{0}},1, \
 wcf_srsg_poses,sizeof(wcf_srsg_poses)/sizeof(wcf_srsg_poses[0]),wcf_srsg_timing,sizeof(wcf_srsg_timing)/sizeof(wcf_srsg_timing[0]),0,0,0,0,0,"SRSG"}
#endif
