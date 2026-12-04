/* Fictional thermal status for the alternate SSG ammunition. Included by
 * p_ammunition.cpp; no native actor layout or state-table changes. */
namespace {
constexpr unsigned hfLimit=128, hfHits=FA_HELLFIRE_PELLETS;
struct HellfireStatus { mobj_t *actor=nullptr,*source=nullptr; int burn=0,blind=0,next=0,damage=0,smolder=0; bool charred=false; };
std::array<HellfireStatus,hfLimit> hfStatus{};
std::array<mobj_t*,hfHits> hfSeen{};
mobj_t *hfSource=nullptr;
unsigned hfSeenCount=0,hfCount=0;
HellfireStatus *hfFind(const mobj_t *a){if(!a||!hfCount)return nullptr;for(auto &s:hfStatus)if(s.actor==a)return &s;return nullptr;}
void hfErase(HellfireStatus &s){if(s.actor)--hfCount;s={};}
HellfireStatus *hfSlot(mobj_t *a){if(auto *s=hfFind(a))return s;for(auto &s:hfStatus)if(!s.actor){s.actor=a;++hfCount;return &s;}for(auto &s:hfStatus)if(!s.burn&&!s.blind&&!s.smolder){hfErase(s);s.actor=a;++hfCount;return &s;}return nullptr;}
/* Values are abstract game balance classes, not physical material properties. */
int hfSusceptibility(mobj_t *a){switch(P_AbyssalId(a)){case ABYSSAL_DARK_LOST_SOUL:case ABYSSAL_BLOODY_LOST_SOUL:case ABYSSAL_GHOUL:case ABYSSAL_HELL_REVENANT:return 0;default:break;}
    switch(a->type){case MT_POSSESSED:case MT_SHOTGUY:case MT_CHAINGUY:return 4;case MT_TROOP:case MT_SERGEANT:case MT_SHADOWS:case MT_HEAD:case MT_FATSO:return 3;case MT_BRUISER:case MT_KNIGHT:case MT_PAIN:return 2;case MT_BABY:case MT_SPIDER:case MT_VILE:case MT_CYBORG:return 1;default:return 0;}}
int hfBlindDuration(mobj_t *a,int tier){if(!p_hellfire_blind||!tier||a->type==MT_CYBORG)return 0;return std::clamp(p_hellfire_blind_tics,0,4*TICRATE)/(tier==1?2:1);}
uint32_t hfActorIndex(const mobj_t *a){uint32_t n=0;if(!a)return 0;for(auto *t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker){++n;if((const mobj_t*)t==a)return n;}return 0;}
mobj_t *hfActorAt(uint32_t n){if(!n)return nullptr;for(auto *t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker&&!--n)return (mobj_t*)t;return nullptr;}
void hfPut(unsigned char *&p,uint32_t n){for(int i=0;i<4;++i)*p++=(n>>(i*8))&255;}
uint32_t hfGet(const unsigned char *&p){uint32_t n=0;for(int i=0;i<4;++i)n|=uint32_t(*p++)<<(8*i);return n;}
constexpr size_t hfBytes=4+MAXPLAYERS*2+hfLimit*8*4+8;
size_t hfSave(unsigned char *out){bool active=hfCount!=0;for(auto &r:inventories)active|=r.hellfire!=0||r.superSelected!=FA_BUCKSHOT;if(!active)return 0;if(!out)return hfBytes;auto *p=out;hfPut(p,2);for(int i=0;i<MAXPLAYERS;++i){*p++=P_HellfireReserve(&players[i]);*p++=inventories[i].superSelected;}for(auto &s:hfStatus){const auto idx=hfActorIndex(s.actor);hfPut(p,idx);hfPut(p,idx?hfActorIndex(s.source):0);hfPut(p,idx?s.burn:0);hfPut(p,idx?s.blind:0);hfPut(p,idx?s.next:0);hfPut(p,idx?s.damage:0);hfPut(p,idx?s.smolder:0);hfPut(p,idx&&s.charred?1:0);}hfPut(p,hfBytes);std::memcpy(p,"FA02",4);return hfBytes;}
size_t hfLoad(const unsigned char *data,size_t len){P_HellfireClear();if(!data||len<8||std::memcmp(data+len-4,"FA02",4))return 0;const unsigned char *p=data+len-8;if(hfGet(p)!=hfBytes||len<hfBytes)return 0;p=data+len-hfBytes;if(hfGet(p)!=2)return hfBytes;
    std::array<int,MAXPLAYERS> amounts{},modes{};for(int i=0;i<MAXPLAYERS;++i){amounts[i]=*p++;modes[i]=*p++;if(amounts[i]>48||(modes[i]!=FA_BUCKSHOT&&modes[i]!=FA_HELLFIRE))return hfBytes;}
    std::array<HellfireStatus,hfLimit> candidate{};unsigned count=0;for(unsigned i=0;i<hfLimit;++i){auto &s=candidate[i];uint32_t a=hfGet(p),b=hfGet(p),burn=hfGet(p),blind=hfGet(p),next=hfGet(p),damage=hfGet(p),smolder=hfGet(p),ch=hfGet(p);if(burn>8*TICRATE||blind>4*TICRATE||next>TICRATE||damage>FA_HELLFIRE_MAX_BURN_DAMAGE||smolder>3*TICRATE||ch>1||(!a&&(b||burn||blind||next||damage||smolder||ch))||(burn&&(!next||!damage)))return hfBytes;if(!a)continue;s.actor=hfActorAt(a);s.source=hfActorAt(b);if(!s.actor||s.actor->player||(b&&(!s.source||!s.source->player)))return hfBytes;for(unsigned j=0;j<i;++j)if(candidate[j].actor==s.actor)return hfBytes;s.burn=burn;s.blind=blind;s.next=next;s.damage=damage;s.smolder=smolder;s.charred=ch!=0;++count;}
    for(int i=0;i<MAXPLAYERS;++i){inventories[i].hellfire=std::min(amounts[i],hellfireMaximum(&players[i]));inventories[i].superSelected=static_cast<fa_ammo_t>(modes[i]);}hfStatus=candidate;hfCount=count;return hfBytes;}
}
void P_HellfireClear(void){hfStatus={};hfCount=hfSeenCount=0;hfSource=nullptr;hfSeen={};}
void P_HellfireForget(mobj_t *a){if(!a||!hfCount)return;for(auto &s:hfStatus){if(s.actor==a)hfErase(s);else if(s.source==a)s.source=nullptr;}}
void P_HellfireBegin(mobj_t *a){hfSource=P_HellfireEnabled()&&a&&a->player?a:nullptr;hfSeenCount=0;hfSeen={};}
void P_HellfireEnd(void){hfSource=nullptr;hfSeenCount=0;}
int P_HellfireTraceActive(const mobj_t *source){return hfSource&&source==hfSource;}
int P_HellfireTraceHit(mobj_t *source,mobj_t *target,int damage){if(!hfSource||source!=hfSource||!target||damage<=0)return 0;
    for(unsigned i=0;i<hfSeenCount;++i)if(hfSeen[i]==target)return 1;if(hfSeenCount>=hfHits)return 1;hfSeen[hfSeenCount++]=target;
    int tier=hfSusceptibility(target);int before=target->health;
    /* Distinct fantasy damage; use native protection, attribution and death. */
    static constexpr int directPercent[]={25,40,75,100,110},burnDamage[]={0,8,20,36,FA_HELLFIRE_MAX_BURN_DAMAGE};
    P_DamageMobjHellfire(target,source,std::clamp(damage,1,1000)*directPercent[tier]/100,0);
    if(target->thinker.function.acv!=(actionf_v)(-1)&&tier&&target->health<before&&!target->player&&(target->flags&MF_COUNTKILL||target->health<=0))if(auto *s=hfSlot(target)){s->source=source;s->charred=s->charred||target->health<=0;s->damage=burnDamage[tier];s->burn=target->health>0?std::clamp(p_hellfire_burn,1,8)*TICRATE:0;s->blind=target->health>0?hfBlindDuration(target,tier):0;if(!s->next)s->next=TICRATE;s->smolder=3*TICRATE;}
    return 1;
}
int P_HellfireBlind(const mobj_t *a){auto *s=hfFind(a);return P_HellfireEnabled()&&s&&a->health>0&&s->blind>0;}
int P_HellfireBurning(const mobj_t *a){auto *s=hfFind(a);return P_HellfireEnabled()&&s&&s->burn>0;}
int P_HellfireRemaining(const mobj_t *a){auto *s=hfFind(a);return P_HellfireEnabled()&&s?(s->burn?s->burn:s->smolder):0;}
int P_HellfireCharred(const mobj_t *a){auto *s=hfFind(a);return P_HellfireEnabled()&&p_hellfire_char&&s&&(s->charred||(a->health>0&&((s->burn>0&&s->burn<=2*TICRATE)||(!s->burn&&s->smolder>0))));}
void P_HellfireTick(void){if(!hfCount)return;if(!P_HellfireEnabled()){P_HellfireClear();return;}for(auto &s:hfStatus){if(!s.actor)continue;auto *a=s.actor;if(a->health<=0){s.blind=s.burn=0;s.charred=true;}else {if(s.blind)--s.blind;if(s.burn){--s.burn;if(!s.burn)s.charred=true;if(--s.next<=0){s.next=TICRATE;P_DamageMobjHellfire(a,s.source,s.damage,1);if(!s.actor)continue;if(a->health<=0){s.charred=true;s.burn=s.blind=0;}}}}
    if(!s.burn&&s.smolder)--s.smolder;if(s.burn||s.smolder){if(p_hellfire_visuals&&P_CombatVisual)P_CombatVisual(a,17);}else if(!s.blind&&!s.charred)hfErase(s);
}}

void P_HellfireVisit(hf_visit_t visit,void *data){if(!visit||!hfCount||!P_HellfireEnabled()||!p_hellfire_visuals)return;for(auto &s:hfStatus)if(s.actor&&(s.burn||s.smolder))visit(s.actor,s.burn?s.burn:s.smolder,data);}
