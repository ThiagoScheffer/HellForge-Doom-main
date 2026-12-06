/* Optional elemental feedback and injury reactions. Included by p_weakpoints.cpp
   to share actor lifecycle/save records; periodic damage uses the normal damage boundary. */
int p_wp_elemental=0,p_wp_reactions=0,p_wp_dot=0,p_wp_dot_damage=0;
void (*P_CombatVisual)(mobj_t*,int)=nullptr;
void (*R_FluidIonArc)(const mobj_t*,const mobj_t*)=nullptr;
int (*P_CombatCompatible)(mobj_t*)=nullptr;
void (*P_CombatStagger)(mobj_t*)=nullptr;
mobj_t *(*P_CombatDonor)(mobj_t*,int)=nullptr;
namespace {
mobj_t *fireSource=nullptr,*fireInflictor=nullptr;
std::vector<mobj_t*> fireVictims;
uint32_t cosmeticSerial=0;
int siphonBudgetTic=-1,siphonBudget=0;
bool elementalEligible(mobj_t *m) {
    if(!m||!P_WeakpointActive()||(P_WeakpointTargetAllowed&&!P_WeakpointTargetAllowed(m)))return false;
    return m->player||m->type==MT_POSSESSED||m->type==MT_SHOTGUY||m->type==MT_CHAINGUY||m->type==MT_TROOP||m->type==MT_SERGEANT||m->type==MT_HEAD;
}
bool dotEligible(mobj_t *m){return allowed(m)&&m->info&&((m->flags&MF_COUNTKILL)||m->type==MT_SKULL)&&!(m->flags&(MF_MISSILE|MF_ARENA|MF_ARENAOLD));}
void clearDot(Runtime &r){r.dotUntil=r.dotNext=r.dotKind=r.dotDamage=0;r.dotSource=nullptr;r.dotPlayer=-1;}
constexpr int thermalDuration = FP_THERMAL_TICS, thermalDamage = 12;
bool thermalVoiceActive(const Runtime &r) {
    return (p_wp_elemental&&r.burnKind==COMBAT_THERMAL&&r.burnUntil>leveltime)||
        (p_wp_dot&&r.dotKind==COMBAT_THERMAL&&r.dotUntil>leveltime);
}
// Cosmetic timing only; never draw from P_Random or change actor states.
unsigned thermalVoiceJitter(const mobj_t *actor) {
    uint32_t h=uint32_t(actor->spawnpoint.x)*0x9e3779b9u ^
        uint32_t(actor->spawnpoint.y)*0x85ebca6bu ^ uint32_t(actor->type)*0x27d4eb2du ^ uint32_t(leveltime);
    h^=h>>16;h*=0x7feb352du;h^=h>>15;return h;
}
void tickThermalVoice(mobj_t *actor,Runtime &r) {
    if(!thermalVoiceActive(r)||!P_WeakpointThermalVoice||!P_FluidPlasmaEnabled()||!dotEligible(actor)||
       !actor->info->painsound||(actor->flags&MF_CORPSE)) {r.thermalVoiceNext=0;return;}
    if(!r.thermalVoiceNext){r.thermalVoiceNext=leveltime+12+int(thermalVoiceJitter(actor)%7u);return;}
    if(leveltime<r.thermalVoiceNext)return;
    // An existing bleeding voice is about to play; do not interrupt it.
    if(P_WeakpointPainVoice&&r.bleedTier>=2&&P_WeakpointBleeding(actor)&&r.bleedVoiceNext<=leveltime+12) {
        r.thermalVoiceNext=leveltime+18;return;
    }
    r.thermalVoiceNext=leveltime+30+int(thermalVoiceJitter(actor)%16u);
    if(!P_WeakpointThermalVoice(actor)) r.thermalVoiceNext=0;
}
void applyElementStatus(mobj_t *actor,mobj_t *source,int element,int duration,int damage) {
    auto &r=runtime[actor];
    const bool active=r.dotKind && r.dotUntil>=leveltime;
    const bool thermal=element==COMBAT_THERMAL || r.dotKind==COMBAT_THERMAL;
    if (active && thermal && r.dotKind!=element &&
        (r.dotDamage>damage || (r.dotDamage==damage && r.dotKind==COMBAT_THERMAL))) return;
    if (!active || r.dotKind!=element) r.dotNext=leveltime+TICRATE;
    r.dotUntil=leveltime+duration;
    r.dotKind=element;r.dotDamage=damage;r.dotSource=source;r.dotPlayer=-1;
    if(source&&source->player)
        for(int i=0;i<MAXPLAYERS;++i)
            if(source->player==&players[i]){r.dotPlayer=i;break;}
}
void applyThermal(mobj_t *actor,mobj_t *source) {
    if(!p_wp_dot&&!p_wp_elemental)return;
    auto &status=runtime[actor];
    const bool alreadyBurning=thermalVoiceActive(status);
    if (p_wp_dot) applyElementStatus(actor,source,COMBAT_THERMAL,thermalDuration,thermalDamage);
    if (p_wp_elemental) {
        auto &r=runtime[actor];
        r.burnKind=COMBAT_THERMAL;
        r.burnUntil=leveltime+thermalDuration;
    }
    if(!alreadyBurning&&thermalVoiceActive(status))
        status.thermalVoiceNext=std::max(status.thermalVoiceNext,leveltime+12+int(thermalVoiceJitter(actor)%7u));
}
void applyIonChain(mobj_t *actor) {
    // Follow the nearest new contact on each hop. Cooldown prevents revisits.
    for (int hop=0;actor && hop<8;++hop) {
        if (!ionEligible(actor)) break;
        auto &r=runtime[actor];
        if (leveltime<r.ionCooldownUntil) break;
        r.ionUntil=leveltime+ionMaxDuration;
        r.ionCooldownUntil=r.ionUntil+ionCooldown;
        if (hop==7) break;
        struct Contact {mobj_t *from,*nearest=nullptr;double distance=0;};
        Contact contact{actor};
        queryLocalThings(actor,128,[](mobj_t *other,void *data) {
            auto &c=*static_cast<Contact *>(data);
            if (other==c.from || !ionEligible(other)) return;
            const auto found=runtime.find(other);
            if (found!=runtime.end() && found->second.ionCooldownUntil>leveltime) return;
            if (int64_t(other->z)+other->height<=c.from->z ||
                int64_t(c.from->z)+c.from->height<=other->z) return;
            const double reach=double(c.from->radius)+other->radius+FRACUNIT;
            const double dx=double(other->x)-c.from->x,dy=double(other->y)-c.from->y;
            const double distance=dx*dx+dy*dy;
            if (distance>reach*reach || (c.nearest && distance>=c.distance) ||
                !P_CheckSight(c.from,other)) return;
            c.nearest=other;c.distance=distance;
        },&contact);
        if (contact.nearest && R_FluidIonArc && p_fluid_plasma_fx) R_FluidIonArc(actor,contact.nearest);
        actor=contact.nearest;
    }
}
bool compatible(mobj_t *m){return P_CombatCompatible&&P_CombatCompatible(m);}
}

void P_WeakpointThermalPainOccurred(mobj_t *actor) {
    const auto it=runtime.find(actor);
    if(it!=runtime.end()&&thermalVoiceActive(it->second))
        it->second.thermalVoiceNext=std::max(it->second.thermalVoiceNext,leveltime+TICRATE);
}
int P_WeakpointThermalPass(mobj_t *projectile,mobj_t *target) {
    fp_projectile_t plasma{};
    if (!P_FluidPlasmaProjectile(projectile,&plasma) || plasma.profile!=FP_THERMAL ||
        !P_FluidPlasmaEnabled() || !dotEligible(target)) return 0;
    if (!p_wp_dot && !p_wp_elemental) return 0;
    if (P_CheckSight(projectile,target)) {
        const auto &flight=runtime.at(projectile);
        const auto shot=flight.shot;
        const bool direct=!flight.directProcessed;
        auto &status=runtime[target];
        if (status.thermalPassShot!=shot) {
            status.thermalPassShot=shot;
            applyThermal(target,projectile->target);
        }
        // Keep the original confirmed direct damage on the first contact.
        if (direct) P_WeakpointProjectileHit(projectile,target,((P_Random()%8)+1)*projectile->info->damage);
    }
    return 1;
}
int P_FluidThermalRemaining(const mobj_t *actor) {
    auto it=runtime.find(const_cast<mobj_t *>(actor));
    return it!=runtime.end() && it->second.burnKind==COMBAT_THERMAL ?
        std::max(0,it->second.burnUntil-leveltime):0;
}
void P_FluidPlasmaClearStatuses(void) {
    for (auto &entry:runtime) {
        auto &r=entry.second;
        r.ionUntil=r.ionCooldownUntil=0;
        r.thermalVoiceNext=0;
        if (r.dotKind==COMBAT_THERMAL) clearDot(r);
        if (r.burnKind==COMBAT_THERMAL) r.burnKind=r.burnUntil=r.charred=0;
    }
}
void P_CombatConfigure(int elemental,int reactions) {
    p_wp_elemental=elemental!=0;p_wp_reactions=reactions!=0;
    for(auto &entry:runtime){auto &r=entry.second;
        if(!elemental)r.burnUntil=r.burnKind=r.charred=0;
        if(!reactions&&r.staggerUntil>leveltime&&entry.first->state&&entry.first->state->tics>0)entry.first->tics=std::min<int>(entry.first->tics,entry.first->state->tics);
        if(!reactions)r.staggerUntil=r.staggerCooldown=r.baronUntil=r.siphonUntil=r.siphonNext=r.siphonCooldown=0;
    }
    if(!elemental&&!p_wp_dot)P_CombatFireEnd();
}
void P_CombatFireBegin(mobj_t *source,mobj_t *fire) {
    /* Keep attribution even with optional elemental reactions disabled. */
    fireSource=source;fireInflictor=fire;fireVictims.clear();
}
void P_CombatFireEnd(void){fireSource=fireInflictor=nullptr;fireVictims.clear();}
static bool thermalElement(int kind) {
    return kind==1||kind==3||kind==4||kind==5||kind==COMBAT_THERMAL;
}
int P_ThermalFatalDamage(const mobj_t *target,const mobj_t *inflictor,const mobj_t *source,
                         int kind,int previousBurn,int acid,int explicitFire) {
    if(explicitFire)return 1;
    if(acid)return 0; // Acid retains its independent dissolution policy.
    if(thermalElement(kind)||thermalElement(previousBurn)||
       P_HellfireBurning(target)||P_IncendiaryBurning(target)||
       P_AbyssalBurning(target)||P_AbyssalCorrupted(target))return 1;
    // Native fire projectiles and Vile attack scope remain fire with optional
    // elemental settings off. Ordinary rockets, barrels and Ion are not fire.
    if(fireSource&&source==fireSource&&inflictor&&
       (inflictor==fireSource||inflictor==fireInflictor))return 1;
    return inflictor&&(inflictor->flags&MF_MISSILE)&&
        (inflictor->type==MT_TROOPSHOT||inflictor->type==MT_FATSHOT);
}
int P_CombatDamageKind(mobj_t *inflictor,mobj_t *source) {
    if(p_wp_dot_damage)return p_wp_dot_damage;
    if (source && source->player && inflictor && inflictor->type==MT_PLASMA && !p_wp_bleed_damage) {
        fp_projectile_t plasma;
        if (P_FluidPlasmaProjectile(inflictor,&plasma))
            return P_FluidPlasmaEnabled() ? (plasma.profile==FP_ION?COMBAT_ION:COMBAT_THERMAL) : 0;
    }
    if((!p_wp_elemental&&!p_wp_dot)||!P_WeakpointActive()||p_wp_bleed_damage)return 0;
    if(fireSource&&source==fireSource&&(inflictor==fireSource||inflictor==fireInflictor))return 4;
    if(inflictor&&inflictor->type==MT_FATSHOT&&(inflictor->flags&MF_MISSILE))return 1;
    if(inflictor&&inflictor->type==MT_TROOPSHOT&&(inflictor->flags&MF_MISSILE)&&p_wp_dot)return 3;
    auto it=runtime.find(inflictor);
    return source&&source->player&&inflictor&&inflictor->type==MT_PLASMA&&it!=runtime.end()&&it->second.kind==WP_PLASMA_DIRECT?2:0;
}
int P_CombatVisualKind(mobj_t *actor) {
    if(int dot=P_CombatDotKind(actor))return dot;
    if(!p_wp_elemental)return 0;
    auto it=runtime.find(actor);
    if (it==runtime.end()) return 0;
    const auto &r=it->second;
    if (r.burnKind==COMBAT_THERMAL)
        return P_FluidPlasmaEnabled() && r.burnUntil>leveltime ? COMBAT_THERMAL : 0;
    return elementalEligible(actor)&&(r.burnUntil>leveltime||(actor->player&&actor->health<=0))?r.burnKind:0;
}
int P_CombatCharred(mobj_t *actor) {
    if(P_HazardLavaCorpse(actor))return 1;
    if(!p_wp_elemental||!elementalEligible(actor)||actor->player||actor->health>0)return 0;
    auto it=runtime.find(actor);return it!=runtime.end()&&it->second.charred;
}
int P_CombatRage(mobj_t *actor) {
    if(!p_wp_reactions||!p_wp_bleeding||!allowed(actor)||actor->type!=MT_BRUISER||P_WeakpointFrenzied(actor))return 0;
    auto it=runtime.find(actor);return it!=runtime.end()&&it->second.baronUntil>leveltime;
}
void P_CombatConfirmed(mobj_t *actor,mobj_t *source,int kind,int actual,int previousBurn) {
    if(actual<=0||!P_WeakpointActive()||!actor)return;
    // previousBurn == -1 is the native survivor notification. Reactions run
    // after the existing player bullet pipeline has escalated bleeding.
    if(!p_wp_dot_damage&&p_wp_reactions&&p_wp_bleeding&&allowed(actor)){
        int tier=P_WeakpointBleedTier(actor);
        if(actor->type==MT_BRUISER&&(tier>=2||(int64_t)actor->health*100<=actor->info->spawnhealth*40LL)){
            auto &r=runtime[actor];if(r.baronUntil<=leveltime)r.baronUntil=leveltime+280;
        }
        if(previousBurn==0&&kind==0&&actor->type==MT_FATSO&&tier>=2&&actual>=5&&compatible(actor)){
            auto &r=runtime[actor];if(leveltime>=r.staggerCooldown&&roll(15)){
                r.staggerUntil=leveltime+14;r.staggerCooldown=leveltime+210;
                if(P_CombatStagger)P_CombatStagger(actor);
            }
        }
    }
    if (kind==COMBAT_ION) {
        if (P_FluidPlasmaEnabled()) applyIonChain(actor);
        if (P_CombatVisual && p_fluid_plasma_fx) P_CombatVisual(actor,COMBAT_ION);
        return;
    }
    if (kind==COMBAT_THERMAL) {
        if (!P_FluidPlasmaEnabled()) return;
        if (actor->health<=0) {
            if (p_wp_elemental && elementalEligible(actor) && !actor->player) {
                auto &r=runtime[actor];
                r.charred=1;r.burnKind=COMBAT_THERMAL;r.burnUntil=leveltime+70;
            }
        } else if (!p_wp_dot_damage && dotEligible(actor)) {
            applyThermal(actor,source);
        }
        return;
    }
    int element=kind==2?2:kind?1:0;
    if(actor->health<=0){
        if(p_wp_elemental&&elementalEligible(actor)&&(element||previousBurn==1||previousBurn==2)){
            auto &r=runtime[actor];r.charred=!actor->player;r.burnKind=element?element:previousBurn;r.burnUntil=leveltime+70;
            if(actor->player&&element!=1){r.burnKind=0;r.burnUntil=0;}
        }
        return;
    }
    if(p_wp_dot_damage||!kind)return;
    // A single Vile attack may report direct and splash damage to the same actor.
    if(kind==4&&fireSource){
        if(std::find(fireVictims.begin(),fireVictims.end(),actor)!=fireVictims.end())return;
        if(fireVictims.size()>=256)return;fireVictims.push_back(actor);
    }
    if(p_wp_dot&&dotEligible(actor)){
        int chance=0,duration=0,damage=0;
        bool human=actor->type==MT_POSSESSED||actor->type==MT_SHOTGUY||actor->type==MT_CHAINGUY;
        if(kind==3&&human){chance=15;duration=210;damage=3;}
        else if(kind==1&&elementalEligible(actor)){chance=10;duration=140;damage=5;}
        else if(kind==2){chance=12;duration=175;damage=4;}
        if(chance){
            if(roll(chance)){
                applyElementStatus(actor,source,element,duration,damage);
            }
            // A failed damaging ignition must not start a misleading cosmetic fire.
            if(kind!=2||!p_wp_elemental)return;
        }
    }
    if(!p_wp_elemental||!elementalEligible(actor)||kind==3)return;
    kind=element;
    // Render-only ignition uses its own deterministic hash, never P_Random.
    uint32_t h=(++cosmeticSerial)*747796405u+(uint32_t)leveltime*2891336453u;h=(h^(h>>16))*2246822519u;h^=h>>13;
    if(kind==2||h%100<10){auto &r=runtime[actor];r.burnKind=kind;r.burnUntil=leveltime+(kind==1?105:12);}
}
static void combatExpansionTick(mobj_t *actor) {
    if(!p_wp_elemental&&!p_wp_reactions&&!p_wp_dot&&!p_fluid_plasma)return;
    auto it=runtime.find(actor);
    if(!P_WeakpointActive()){if(it!=runtime.end()){clearDot(it->second);it->second.burnUntil=it->second.burnKind=it->second.charred=it->second.thermalVoiceNext=0;}return;}
    if (it!=runtime.end() && (it->second.dotKind==COMBAT_THERMAL ||
        it->second.burnKind==COMBAT_THERMAL) && !P_FluidPlasmaEnabled()) {
        if (it->second.dotKind==COMBAT_THERMAL) clearDot(it->second);
        if (it->second.burnKind==COMBAT_THERMAL && !it->second.charred)
            it->second.burnKind=it->second.burnUntil=0;
    }
    if(it!=runtime.end()&&it->second.dotKind){
        if(!p_wp_dot||!dotEligible(actor)||leveltime>it->second.dotUntil)clearDot(it->second);
        else if(leveltime>=it->second.dotNext&&it->second.dotNext<=it->second.dotUntil){
            int kind=it->second.dotKind,damage=it->second.dotDamage;auto *source=it->second.dotSource;
            if(!source&&it->second.dotPlayer>=0)source=players[it->second.dotPlayer].mo;
            it->second.dotNext+=35;
            p_wp_dot_damage=kind;P_DamageMobj(actor,nullptr,source,damage);p_wp_dot_damage=0;
            if(actor->health<=0)return;
        }
        it=runtime.find(actor);
    }
    if(it!=runtime.end()&&(it->second.thermalVoiceNext||thermalVoiceActive(it->second)))
        tickThermalVoice(actor,it->second);
    if(it!=runtime.end()&&P_CombatVisualKind(actor)&&P_CombatVisual){int visual=P_CombatVisualKind(actor);if(visual!=COMBAT_THERMAL||p_wp_elemental)P_CombatVisual(actor,p_wp_elemental?visual:visual+3);}
    if (P_CombatVisual && p_fluid_plasma_fx && it!=runtime.end() && it->second.ionUntil>leveltime && P_FluidIonRemaining(actor))
        P_CombatVisual(actor,COMBAT_ION);
    if(!p_wp_reactions||!p_wp_bleeding||!allowed(actor)||actor->type!=MT_VILE||P_WeakpointFeeding(actor))return;
    if(it!=runtime.end()&&it->second.siphonUntil){
        auto &r=it->second;
        if(leveltime>r.siphonUntil||!P_WeakpointBleeding(actor)||!compatible(actor)||actor->health>=actor->info->spawnhealth){
            r.siphonUntil=r.siphonNext=0;r.siphonCooldown=leveltime+700;return;
        }
    }
    if(!P_WeakpointBleeding(actor)||actor->health>=actor->info->spawnhealth||!compatible(actor)||!P_CombatDonor)return;
    if(it!=runtime.end()&&(leveltime<it->second.siphonCooldown||leveltime<it->second.siphonNext)){
        if(it->second.siphonUntil&&P_CombatVisual)P_CombatVisual(actor,3);return;
    }
    if(siphonBudgetTic!=leveltime){siphonBudgetTic=leveltime;siphonBudget=0;}if(siphonBudget>=4)return;++siphonBudget;
    auto *donor=P_CombatDonor(actor,0);bool corpse=false;
    if(!donor){donor=P_CombatDonor(actor,1);corpse=true;}if(!donor)return;
    auto &r=runtime[actor];if(!r.siphonUntil){r.siphonUntil=leveltime+210;r.siphonNext=leveltime+35;return;}
    int need=std::min(12,actor->info->spawnhealth-actor->health),gained=0;
    if(corpse){
        if(!P_WeakpointFoodEligible(donor,1)||!P_WeakpointFoodConsume)return;
        gained=need;P_WeakpointFoodConsume(donor);
    }else{
        int before=donor->health;
        P_DamageMobj(donor,actor,actor,std::min(need,before));
        gained=std::clamp(before-donor->health,0,std::min(before,need));
    }
    if(actor->health<=0)return;
    actor->health=std::min(actor->info->spawnhealth,actor->health+gained);
    // Donor death/removal may mutate the sidecar table: reacquire, don't retain iterators.
    auto &after=runtime[actor];after.siphonNext=leveltime+35;
    if(after.siphonNext>after.siphonUntil){after.siphonUntil=after.siphonNext=0;after.siphonCooldown=leveltime+700;}
    if(P_CombatVisual)P_CombatVisual(actor,3);
}

static void combatExpansionReset(){P_CombatFireEnd();cosmeticSerial=0;siphonBudgetTic=-1;siphonBudget=0;}


void P_CombatConfigureDot(int enabled){
    p_wp_dot=enabled!=0;
    if(!p_wp_dot)for(auto &entry:runtime)clearDot(entry.second);
}
int P_CombatDotKind(mobj_t *actor){
    if(!p_wp_dot||!dotEligible(actor))return 0;
    auto it=runtime.find(actor);return it!=runtime.end()&&it->second.dotUntil>=leveltime?it->second.dotKind:0;
}
