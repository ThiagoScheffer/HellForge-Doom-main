#ifndef P_UCAS_ENERGY_RULES_H
#define P_UCAS_ENERGY_RULES_H
/* Fictional simulation balance. Ages are native 35 Hz tics. */
static inline int UcasNullMin(int expanded){return expanded?1:21;}
static inline int UcasNullMax(int expanded){return expanded?42:70;}
static inline int UcasNullLerp(int expanded,int age,int start,int end){
    int lo=UcasNullMin(expanded),span=UcasNullMax(expanded)-lo;
    if(age<lo)age=lo;if(age>lo+span)age=lo+span;
    return start+((end-start)*(age-lo)+span/2)/span;
}
static inline int UcasNullCost(int expanded,int age){return UcasNullLerp(expanded,age,8,20);}
static inline int UcasNullPower(int expanded,int age){return UcasNullLerp(expanded,age,60,expanded?240:150);}
static inline int UcasNullRadius(int expanded,int power){return expanded?64+(128*(power-60)+90)/180:64+(64*(power-60)+45)/90;}
static inline double UcasNullPull(int expanded,int power){return expanded?1.+3.*(power-60)/180.:1.;}
static inline double UcasNullRadial(int expanded,int power){return expanded?60.*power/240.:30.*power/150.;}
static inline int UcasNullAbsorb(int expanded,double distance,double step){return distance<12.||(expanded&&distance-step<=12.);}
#endif
