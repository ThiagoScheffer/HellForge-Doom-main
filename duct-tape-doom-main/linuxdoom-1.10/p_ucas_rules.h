#ifndef P_UCAS_RULES_H
#define P_UCAS_RULES_H
/* HELLFORGE fictional combat balance. No real-world weapon model. */
#include <array>
#include <cstdint>
#include <algorithm>
extern "C" {
#include "info.h"
}
namespace ucas {
enum Attack { Fist,Saw,Pistol,Shotgun,SuperShotgun,Chaingun,Rocket,Plasma,Bfg,
    Dual,M16,Ak,Bolt,Sniper,Srsg,Arc,Null,Count,Unknown=-1 };
using Row=std::array<unsigned short,Count>;
struct Profile { Row values{}; bool combat=false; };
inline constexpr auto profiles=[] {
    std::array<Profile,NUMMOBJTYPES> table{};
    auto set=[&](int type,Row row){table[type]={row,true};};
    set(MT_POSSESSED, {100,100,125,125,125,100,100,100,100,150,125,125,125,100,300,250,100});
    set(MT_SHOTGUY, {100,100,125,125,125,100,100,100,100,150,125,125,125,100,300,250,100});
    set(MT_CHAINGUY, {100,100,125,125,125,125,100,100,100,150,125,125,125,100,300,250,100});
    set(MT_WOLFSS, {100,100,125,125,125,100,100,100,100,150,125,125,125,100,300,250,100});
    set(MT_TROOP, {125,125,100,125,150,100,100,100,100,125,100,125,125,100,300,250,100});
    set(MT_SERGEANT, {125,200,100,125,150,100,100,100,100,100,100,100,150,100,300,200,100});
    set(MT_SHADOWS, {125,200,100,125,150,100,100,100,100,100,100,100,150,100,300,200,100});
    set(MT_SKULL, {150,100,100,125,125,125,100,100,100,100,100,100,100,100,100,100,100});
    set(MT_HEAD, {100,100,100,100,125,100,100,200,100,100,100,100,150,100,250,200,175});
    set(MT_PAIN, {100,100,100,125,125,100,100,200,100,100,100,100,150,100,250,200,175});
    set(MT_UNDEAD, {150,100,100,125,125,100,150,125,100,100,65,60,65,70,100,150,150});
    set(MT_KNIGHT, {100,125,100,100,150,100,100,100,100,100,100,125,150,100,250,150,100});
    set(MT_BRUISER, {100,125,100,100,150,100,100,100,100,100,100,125,150,100,250,150,100});
    set(MT_FATSO, {100,100,100,100,150,100,150,175,100,100,125,125,175,100,300,200,125});
    set(MT_BABY, {100,100,100,100,100,100,100,300,100,100,125,150,125,100,100,300,100});
    set(MT_VILE, {100,100,125,100,125,125,100,125,100,100,125,125,150,100,200,150,150});
    set(MT_CYBORG, {100,100,100,100,100,100,150,150,100,100,100,125,150,100,100,250,100});
    set(MT_SPIDER, {100,100,100,100,100,100,100,300,100,100,125,150,150,100,100,300,100});
    return table;
}();
inline constexpr bool combat(int type) {return type>=0&&type<NUMMOBJTYPES&&profiles[type].combat;}
inline constexpr int affinity(int type,Attack attack) {
    return combat(type)&&attack>=0&&attack<Count?profiles[type].values[attack]:100;
}
inline constexpr Attack module(unsigned id) {
    switch(id){case 1:return M16;case 2:return Bolt;case 4:return Ak;case 5:return Dual;
    case 6:return Sniper;case 7:return Arc;case 8:return Null;case 9:return Srsg;default:return Unknown;}
}
inline constexpr int rarity(Attack a,int r) {
    if(r<1||r>3)return 100;
    switch(a){case Ak:case Srsg:return 125;case Bolt:return r==1?175:r==2?200:250;
    case Sniper:return r==1?125:150;case Arc:return r==1?175:250;
    case Null:return r==1?150:r==2?175:200;default:return 100;}
}
inline constexpr bool sniperExecution(int t) {
    return t==MT_POSSESSED||t==MT_SHOTGUY||t==MT_CHAINGUY||t==MT_WOLFSS||t==MT_TROOP||t==MT_SERGEANT||t==MT_SHADOWS;
}
inline constexpr int skeletalResistance(Attack a) {
    switch(a){case M16:case Bolt:return 65;case Ak:return 60;case Sniper:return 70;default:return 100;}
}
inline constexpr int resistantDamage(int damage,int percent){
    return damage<=0?damage:int(std::max<int64_t>(1,(int64_t(damage)*percent+50)/100));
}
inline constexpr int sniperCritical(int t) {
    switch(t){case MT_FATSO:case MT_HEAD:case MT_PAIN:case MT_SPIDER:return 250;
    case MT_BRUISER:case MT_KNIGHT:case MT_VILE:case MT_BABY:return 300;
    case MT_CYBORG:return 200;default:return 300;}
}
inline constexpr int birdshot(int peak,int distance) {
    // Piecewise linear interpolation of the approved close-range curve.
    constexpr int x[]={64,96,128,192,256,320};
    constexpr int y[]={300,275,250,175,125,100};
    if(distance<=x[0])return peak;
    if(distance>=x[5])return 100;
    for(int i=1;i<6;++i)if(distance<=x[i]){
        int curve=y[i-1]+(y[i]-y[i-1])*(distance-x[i-1])/(x[i]-x[i-1]);
        return 100+(peak-100)*(curve-100)/200;
    }return 100;
}
inline constexpr int penetration(unsigned id,int hit) {
    constexpr int ak[]={100,75,50},bolt[]={100,90,80,65,50,35};
    return hit<0?0:id==4&&hit<3?ak[hit]:id==2&&hit<6?bolt[hit]:0;
}
}
#endif
