extern "C" {
#include "p_ammunition.h"
#include "doomstat.h"
#include "d_event.h"
#include "i_lan.h"
#include "m_arcade.h"
#include "p_fluid.h"
#include "p_local.h"
#include "r_state.h"
#include "p_abyssal.h"
#include "p_weakpoints.h"
#include "p_weapon_categories.h"
#include "p_bolo_rules.h"
}

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

void (*R_FluidAmmoPresentation)(const player_t *player);
int p_fluid_ammunition = 0;
int p_fluid_ammo_hud = 1, p_fluid_ammo_notices = 1;
int p_fluid_ammo_artwork = 1, p_fluid_ammo_sound = 1;
int p_fluid_slug_chance = 5, p_fluid_ammo_assets = 0;
int p_hellfire_enabled=1,p_hellfire_capacity=12,p_hellfire_chance=5,p_hellfire_drop=0;
int p_bolo_enabled=1,p_bolo_capacity=12,p_bolo_chance=5,p_bolo_artwork=1,p_bolo_bleeding=1;
int p_hellfire_burn=5,p_hellfire_blind=1,p_hellfire_blind_tics=70,p_hellfire_visuals=1,p_hellfire_char=1;

namespace {
constexpr int baseCapacity = 30, backpackCapacity = 60;
constexpr unsigned slugColor = 0xff78b2f5, shellColor = 0xffdec599;
constexpr unsigned char version = 1;
constexpr size_t payloadBytes = MAXPLAYERS * 2;
constexpr size_t headerBytes = 7, extensionBytes = headerBytes + payloadBytes;
constexpr char marker[] = "FA01";

struct Inventory {
    int slugs = 0, hellfire = 0, bolo = 0;
    fa_ammo_t riotSelected=FA_BIRDSHOT;
    unsigned switchModule=0;
    fa_ammo_t superSelected = FA_BUCKSHOT;
    int switchWeapon = wp_nochange;
    fa_ammo_t selected = FA_BUCKSHOT;
    fa_ammo_t pending = FA_BUCKSHOT;
    int age = -1;
    unsigned serial = 0;
    bool fireReleaseRequired = false;
    int nextEmptyNotice = 0;
};
std::array<Inventory, MAXPLAYERS> inventories;
bool altHeld = false, switchRequested = false;
int requestedWeapon=wp_nochange;
unsigned requestedModule=0;
unsigned nextSerial = 0;

Inventory *state(const player_t *player) {
    for (int i = 0; i < MAXPLAYERS; ++i)
        if (player == &players[i])
            return &inventories[i];
    return nullptr;
}

void cancel(Inventory &inventory) {
    inventory.age = -1;
    inventory.pending = inventory.selected;
    inventory.switchWeapon = wp_nochange;
    inventory.switchModule=0;
    inventory.fireReleaseRequired = false;
}

uint32_t hash(uint32_t value) {
    value ^= value >> 16;
    value *= 0x7feb352d;
    value ^= value >> 15;
    value *= 0x846ca68b;
    return value ^ (value >> 16);
}

uint32_t combine(uint32_t seed, uint32_t value) {
    return hash(seed ^ hash(value + 0x9e3779b9u));
}

void notify(player_t *player, const char *message, unsigned color, int duration) {
    if (!p_fluid_ammo_notices || !P_FluidAmmoEnabled() || player != &players[consoleplayer])
        return;
    if (!P_HudAmmoNotice(message, color, duration)) {
        static char fallback[48];
        std::snprintf(fallback, sizeof(fallback), "%s", message);
        player->message = fallback;
    }
}
}

int P_FluidAmmoEnabled(void) {
    return p_fluid_ammunition && p_fluid_ammo_assets && P_FluidWeaponsEnabled()
        && !netgame && !lan_session && !deathmatch && !demoplayback && !demorecording && !arcade_active;
}

void P_FluidAmmoReset(void) {
    inventories = {};
    P_HellfireClear();
    P_FluidAmmoClearRequest();
}

void P_FluidAmmoReborn(int playernum) {
    if (playernum >= 0 && playernum < MAXPLAYERS)
        inventories[playernum] = {};
    if (playernum == consoleplayer)
        P_FluidAmmoClearRequest();
}

void P_FluidAmmoLevelChanged(void) {
    for (auto &inventory : inventories) {
        cancel(inventory);
        inventory.nextEmptyNotice = 0;
    }
    P_FluidAmmoClearRequest();
}

int P_FluidAmmoMaximum(const player_t *player) {
    return player && player->backpack ? backpackCapacity : baseCapacity;
}

int P_FluidAmmoReserve(const player_t *player) {
    const auto *inventory = state(player);
    return inventory ? std::min(inventory->slugs, P_FluidAmmoMaximum(player)) : 0;
}

static bool riot(const player_t *p){return p&&P_WcfActive(p)==9;}
static bool riotHost(const player_t *p){return p&&P_WcfHostVariant(p,wp_shotgun)==9;}
int P_BoloEnabled(void){return P_FluidAmmoEnabled()&&p_bolo_enabled&&P_WcfModuleAvailable(9);}
static int boloMaximum(const player_t *p){return std::clamp(p_bolo_capacity,4,24)*(p&&p->backpack?2:1);}
int P_BoloReserve(const player_t *p){auto *r=state(p);return r?std::min(r->bolo,boloMaximum(p)):0;}
int P_BoloGive(player_t *p,int n){auto *r=state(p);if(!r||!P_BoloEnabled()||n<=0)return 0;int old=P_BoloReserve(p),given=std::min(n,boloMaximum(p)-old);r->bolo=old+given;return given;}
int P_BoloConsume(player_t *p){if(!riot(p)||P_FluidAmmoSelected(p)!=FA_BOLO||P_FluidAmmoBlocksAttack(p)||P_BoloReserve(p)<1)return 0;state(p)->bolo=P_BoloReserve(p)-1;return 1;}
const char *P_FluidAmmoName(int mode){switch(mode){case FA_SLUG:return "SLUG";case FA_HELLFIRE:return "HELLFIRE";case FA_BIRDSHOT:return "BIRDSHOT";case FA_BOLO:return "BOLO";default:return "BUCKSHOT";}}
static unsigned ammoColor(int mode){return mode==FA_BOLO?0xffb64158u:mode==FA_HELLFIRE?0xffef7950u:mode==FA_SLUG?slugColor:shellColor;}
int P_FluidAmmoSelected(const player_t *player) {
    const auto *inventory = state(player);
    if(riot(player))return inventory&&P_BoloEnabled()?inventory->riotSelected:FA_BIRDSHOT;
    return inventory && P_FluidAmmoEnabled() ? (player->readyweapon==wp_supershotgun ? (P_HellfireEnabled()?inventory->superSelected:FA_BUCKSHOT) : player->readyweapon==wp_shotgun?inventory->selected:FA_BUCKSHOT) : FA_BUCKSHOT;
}

int P_FluidAmmoGive(player_t *player, int amount) {
    auto *inventory = state(player);
    if (!inventory || amount <= 0 || !P_FluidAmmoEnabled())
        return 0;
    const int reserve = P_FluidAmmoReserve(player);
    const int granted = std::min(amount, P_FluidAmmoMaximum(player) - reserve);
    inventory->slugs = reserve + granted;
    return granted;
}

int P_FluidAmmoUsingSlug(const player_t *player) {
    return player && player->readyweapon == wp_shotgun && P_FluidAmmoSelected(player) == FA_SLUG;
}

int P_FluidAmmoConsume(player_t *player) {
    if (!P_FluidAmmoUsingSlug(player) || P_FluidAmmoBlocksAttack(player) || !P_FluidAmmoReserve(player))
        return 0;
    --state(player)->slugs;
    return 1;
}

int P_FluidAmmoShotgunAvailable(const player_t *player) {
    return player && player->weaponowned[wp_shotgun] &&
        (riotHost(player) ? (player->ammo[am_shell]>=2||(P_BoloEnabled()&&P_BoloReserve(player)>0)) : (player->ammo[am_shell] > 0 || (P_FluidAmmoEnabled() && P_FluidAmmoReserve(player) > 0)));
}

int P_HellfireEnabled(void){return P_FluidAmmoEnabled()&&p_hellfire_enabled&&gamemode==commercial;}
static int hellfireMaximum(const player_t *p){return std::clamp(p_hellfire_capacity,4,24)*(p&&p->backpack?2:1);}
int P_HellfireReserve(const player_t *p){auto *r=state(p);return r?std::min(r->hellfire,hellfireMaximum(p)):0;}
int P_HellfireGive(player_t *p,int n){auto *r=state(p);if(!r||!P_HellfireEnabled()||n<=0)return 0;int old=P_HellfireReserve(p),given=std::min(n,hellfireMaximum(p)-old);r->hellfire=old+given;return given;}
int P_FluidAmmoSuperAvailable(const player_t *p){return p&&p->weaponowned[wp_supershotgun]&&(p->ammo[am_shell]>=2||(P_HellfireEnabled()&&P_HellfireReserve(p)>=2));}
int P_FluidAmmoOwnsAlt(const player_t *p){return p&&P_FluidAmmoEnabled()&&(p->readyweapon==wp_shotgun?(riot(p)?P_BoloEnabled():true):p->readyweapon==wp_supershotgun&&P_HellfireEnabled());}
int P_HellfireConsume(player_t *p){if(!p||p->readyweapon!=wp_supershotgun||P_FluidAmmoSelected(p)!=FA_HELLFIRE||P_FluidAmmoBlocksAttack(p)||P_HellfireReserve(p)<2)return 0;state(p)->hellfire=P_HellfireReserve(p)-2;return 1;}
int P_FluidAmmoSelectedAvailable(const player_t *player) {
    if(!player)return 0;
    switch(P_FluidAmmoSelected(player)){case FA_BOLO:return P_BoloReserve(player)>0;case FA_BIRDSHOT:return player->ammo[am_shell]>=2;case FA_SLUG:return P_FluidAmmoReserve(player)>0;case FA_HELLFIRE:return P_HellfireReserve(player)>=2;default:return player->ammo[am_shell]>=(player->readyweapon==wp_supershotgun?2:1);}
}

int P_FluidAmmoSwitching(const player_t *player) {
    const auto *inventory = state(player);
    return P_FluidAmmoOwnsAlt(player) && inventory && inventory->age >= 0 && inventory->switchModule==P_WcfActive(player);
}

int P_FluidAmmoBlocksAttack(const player_t *player) {
    const auto *inventory = state(player);
    return P_FluidAmmoOwnsAlt(player) && inventory && inventory->switchWeapon==player->readyweapon && inventory->switchModule==P_WcfActive(player) &&
        (inventory->age >= 0 || inventory->fireReleaseRequired);
}

int P_FluidAmmoInputAllowed(void) {
    return gamestate == GS_LEVEL && !menuactive && !paused && !automapactive && !r_photoactive;
}

void P_FluidAmmoInput(int altDown, int inputAllowed) {
    const bool down = altDown != 0;
    const bool pressed = down && !altHeld;
    altHeld = down;
    if (!inputAllowed || !P_FluidAmmoEnabled()) {
        P_FluidAmmoClearRequest();
        return;
    }

    const auto &player = players[consoleplayer];
    if (pressed && player.health > 0 && P_FluidAmmoOwnsAlt(&player) &&
        player.pendingweapon == wp_nochange && !P_FluidAmmoSwitching(&player) &&
        player.psprites[ps_weapon].state == &states[weaponinfo[player.readyweapon].readystate]) {
        switchRequested = true; requestedWeapon=player.readyweapon; requestedModule=P_WcfActive(&player);
    }
}

void P_FluidAmmoClearRequest(void) {
    switchRequested = false;
}

void P_FluidAmmoCancel(player_t *player) {
    if (auto *inventory = state(player))
        cancel(*inventory);
    if (player == &players[consoleplayer])
        P_FluidAmmoClearRequest();
}

void P_FluidAmmoTick(player_t *player) {
    if (player != &players[consoleplayer] || paused)
        return;

    auto &inventory = inventories[consoleplayer];
    const bool requested = switchRequested && requestedWeapon==player->readyweapon && requestedModule==P_WcfActive(player) && P_FluidAmmoInputAllowed();
    P_FluidAmmoClearRequest();
    if (!P_FluidAmmoOwnsAlt(player) || player->health <= 0 || (inventory.age>=0&&(inventory.switchWeapon!=player->readyweapon||inventory.switchModule!=P_WcfActive(player))) ||
        player->pendingweapon != wp_nochange) {
        cancel(inventory);
        return;
    }

    const bool super=player->readyweapon==wp_supershotgun;
    const bool srsg=riot(player);
    const int commit=srsg?BOLO_SWITCH_COMMIT:super?FA_SSG_SWITCH_COMMIT:FA_SWITCH_COMMIT, duration=srsg?BOLO_SWITCH_DURATION:super?FA_SSG_SWITCH_DURATION:FA_SWITCH_DURATION;
    auto &selected=srsg?inventory.riotSelected:super?inventory.superSelected:inventory.selected;
    const bool attacking = (player->cmd.buttons & BT_ATTACK) != 0;
    if (inventory.age >= 0) {
        inventory.fireReleaseRequired = attacking;
        ++inventory.age;
        if (inventory.age == commit) {
            selected=inventory.pending;
            char message[48];std::snprintf(message,sizeof(message),"%s AMMUNITION SELECTED",P_FluidAmmoName(selected));
            notify(player,message,ammoColor(selected),52);
        }
        if (inventory.age == duration)
            inventory.age = -1;
        return;
    }

    if (!attacking)
        inventory.fireReleaseRequired = false;
    if (!requested || player->psprites[ps_weapon].state != &states[weaponinfo[player->readyweapon].readystate])
        return;

    inventory.pending = srsg?(selected==FA_BOLO?FA_BIRDSHOT:FA_BOLO):(selected==FA_BUCKSHOT?(super?FA_HELLFIRE:FA_SLUG):FA_BUCKSHOT);
    inventory.switchWeapon=player->readyweapon;inventory.switchModule=P_WcfActive(player);
    inventory.age = 0;
    inventory.serial = ++nextSerial;
    inventory.fireReleaseRequired = attacking;
}

int P_FluidAmmoGetTransition(const player_t *player, fa_transition_t *out) {
    if (!out)
        return 0;
    *out = {};
    const auto *inventory = state(player);
    if (!inventory || !P_FluidAmmoOwnsAlt(player))
        return 0;

    const bool switching = P_FluidAmmoSwitching(player)!=0;
    const int selected=P_FluidAmmoSelected(player);
    *out = {selected, switching ? inventory->pending : selected,
        switching, std::max(0, inventory->age), riot(player)?BOLO_SWITCH_DURATION:player->readyweapon==wp_supershotgun?FA_SSG_SWITCH_DURATION:FA_SWITCH_DURATION, inventory->serial};
    return 1;
}

int P_FluidAmmoGetHud(const player_t *player, fa_hud_t *out) {
    if (!out)
        return 0;
    *out = {};
    if (!state(player) || (!P_FluidAmmoOwnsAlt(player)&&!riot(player)))
        return 0;

    const int selected=P_FluidAmmoSelected(player);
    const bool alt=selected!=FA_BUCKSHOT&&selected!=FA_BIRDSHOT,super=player->readyweapon==wp_supershotgun,srsg=riot(player);
    const int slugs=srsg?(P_BoloEnabled()?P_BoloReserve(player):0):super?P_HellfireReserve(player):P_FluidAmmoReserve(player);
    const int shells = player->ammo[am_shell];
    *out = {selected, alt ? slugs : shells,
        alt ? (srsg?boloMaximum(player):super?hellfireMaximum(player):P_FluidAmmoMaximum(player)) : player->maxammo[am_shell],
        alt ? shells : slugs, P_FluidAmmoSwitching(player)};
    return 1;
}

int P_FluidAmmoBoxBonus(const mobj_t *item) {
    if (!P_FluidAmmoEnabled() || !item || item->sprite != SPR_SBOX || (item->flags & MF_DROPPED) ||
        item->spawnpoint.type <= 0)
        return 0;

    const auto &spot = item->spawnpoint;
    auto id = combine(static_cast<uint32_t>(gamemode), gameepisode);
    id = combine(id, gamemap);
    id = combine(id, item->type);
    id = combine(id, spot.x);
    id = combine(id, spot.y);
    id = combine(id, spot.angle);
    id = combine(id, spot.options);
    const auto threshold = (uint64_t(std::clamp(p_fluid_slug_chance, 0, 25)) << 32) / 100;
    return hash(id) < threshold ? 10 : 0;
}

void P_FluidAmmoNotifyPickup(player_t *player, int granted) {
    if (granted > 0) {
        char message[48];
        std::snprintf(message, sizeof(message), "PICKED UP %d SLUG ROUNDS", granted);
        notify(player, message, slugColor, 70);
    }
}

void P_FluidAmmoNotifyEmpty(player_t *player) {
    auto *inventory = state(player);
    if (!inventory || !p_fluid_ammo_notices || leveltime < inventory->nextEmptyNotice)
        return;

    inventory->nextEmptyNotice = leveltime + TICRATE;
    if(riot(player)){notify(player,P_FluidAmmoSelected(player)==FA_BOLO?"NO BOLO - SWITCH AMMUNITION":"NO BIRDSHOT - SWITCH AMMUNITION",ammoColor(P_FluidAmmoSelected(player)),52);return;}
    const bool slug = P_FluidAmmoUsingSlug(player);
    if(P_FluidAmmoSelected(player)==FA_HELLFIRE){notify(player,"NO HELLFIRE - SWITCH AMMUNITION",0xffef7950,52);return;}
    notify(player, slug ? "NO SLUGS - SWITCH AMMUNITION" : "NO BUCKSHOT - SWITCH AMMUNITION",
        slug ? slugColor : shellColor, 52);
}

int P_HellfireBoxBonus(const mobj_t *item){
    if(!P_HellfireEnabled()||!item||item->sprite!=SPR_SBOX||(item->flags&MF_DROPPED)||item->spawnpoint.type<=0)return 0;
    const auto &s=item->spawnpoint;uint32_t id=combine(0x48464c52u,gamemap);id=combine(id,gameepisode);id=combine(id,s.x);id=combine(id,s.y);id=combine(id,s.angle);id=combine(id,s.options);
    return hash(id)<((uint64_t(std::clamp(p_hellfire_chance,0,25))<<32)/100)?4:0;
}
void P_HellfireNotifyPickup(player_t *p,int n){if(n>0){char text[48];std::snprintf(text,sizeof(text),"PICKED UP %d HELLFIRE SHELLS",n);notify(p,text,0xffef7950,70);}}
int P_BoloBoxBonus(const mobj_t *item){
    if(!P_BoloEnabled()||!item||item->sprite!=SPR_SBOX||(item->flags&MF_DROPPED)||item->spawnpoint.type<=0)return 0;
    const auto &spot=item->spawnpoint;uint32_t id=combine(0x424f4c4fu,gamemode);id=combine(id,gameepisode);id=combine(id,gamemap);id=combine(id,spot.x);id=combine(id,spot.y);id=combine(id,spot.angle);id=combine(id,spot.options);
    return hash(id)<((uint64_t(std::clamp(p_bolo_chance,0,25))<<32)/100)?4:0;
}
void P_BoloNotifyPickup(player_t *p,int n){if(n>0){char message[48];std::snprintf(message,sizeof(message),"PICKED UP %d BOLO ROUNDS",n);notify(p,message,ammoColor(FA_BOLO),70);}}
#include "p_hellfire.inc"
namespace {
constexpr size_t boloBytes=7+MAXPLAYERS*2;
size_t boloSave(unsigned char *out){
    bool active=false;for(const auto &r:inventories)active|=r.bolo!=0||r.riotSelected!=FA_BIRDSHOT;
    if(!active)return 0;if(!out)return boloBytes;
    std::memcpy(out,"FA03",4);out[4]=1;out[5]=MAXPLAYERS*2;out[6]=0;
    for(int i=0;i<MAXPLAYERS;++i){out[7+i*2]=static_cast<unsigned char>(P_BoloReserve(&players[i]));out[8+i*2]=inventories[i].riotSelected;}
    return boloBytes;
}
size_t boloLoad(const unsigned char *data,size_t length){
    if(!data)return 0;
    if(length<boloBytes||std::memcmp(data+length-boloBytes,"FA03",4)){
        for(size_t n=std::min(length,boloBytes-1);n>=7;--n){const auto *p=data+length-n;if(!std::memcmp(p,"FA03",4)&&p[4]==1&&p[5]==MAXPLAYERS*2&&!p[6])return n;}
        return 0;
    }
    const auto *p=data+length-boloBytes;
    if(p[4]!=1||p[5]!=MAXPLAYERS*2||p[6])return boloBytes;
    for(int i=0;i<MAXPLAYERS;++i)if(p[7+i*2]>48||(p[8+i*2]!=FA_BIRDSHOT&&p[8+i*2]!=FA_BOLO))return boloBytes;
    for(int i=0;i<MAXPLAYERS;++i){inventories[i].bolo=std::min(int(p[7+i*2]),boloMaximum(&players[i]));inventories[i].riotSelected=static_cast<fa_ammo_t>(p[8+i*2]);}
    return boloBytes;
}
}

size_t P_FluidAmmoSave(unsigned char *out) {
    if (!out)
        return extensionBytes + hfSave(nullptr)+boloSave(nullptr);

    std::memcpy(out, marker, 4);
    out[4] = version;
    out[5] = payloadBytes & 255;
    out[6] = payloadBytes >> 8;
    for (int i = 0; i < MAXPLAYERS; ++i) {
        out[headerBytes + i * 2] = static_cast<unsigned char>(P_FluidAmmoReserve(&players[i]));
        out[headerBytes + i * 2 + 1] = inventories[i].selected;
    }
    const size_t hf=hfSave(out+extensionBytes);
    return extensionBytes+hf+boloSave(out+extensionBytes+hf);
}

size_t P_FluidAmmoLoad(const unsigned char *data, size_t length) {
    P_FluidAmmoReset();
    const size_t bolo=boloLoad(data,length);
    length-=bolo;
    const size_t hf=hfLoad(data,length);
    length-=hf;
    const size_t suffix=bolo+hf;
    if (!data)
        return 0;
    const auto *record = length >= extensionBytes ? data + length - extensionBytes : nullptr;
    if (!record || std::memcmp(record, marker, 4) != 0) {
        // Recognize only truncated v1 records within one record-width of EOF.
        // This leaves preceding extensions reachable if a write ended early.
        for (size_t bytes = std::min(length, extensionBytes - 1); bytes >= headerBytes; --bytes) {
            const auto *tail = data + length - bytes;
            if (std::memcmp(tail, marker, 4) == 0 && tail[4] == version &&
                (tail[5] | (tail[6] << 8)) == payloadBytes)
                return bytes+suffix;
        }
        return suffix;
    }

    // Retire a framed but invalid record so preceding extensions remain visible.
    if (record[4] != version || (record[5] | (record[6] << 8)) != payloadBytes)
        return extensionBytes+suffix;
    for (int i = 0; i < MAXPLAYERS; ++i)
        if (record[headerBytes + i * 2] > backpackCapacity || record[headerBytes + i * 2 + 1] > FA_SLUG)
            return extensionBytes+suffix;
    for (int i = 0; i < MAXPLAYERS; ++i) {
        auto &inventory = inventories[i];
        inventory.slugs = std::min(int(record[headerBytes + i * 2]), P_FluidAmmoMaximum(&players[i]));
        inventory.selected = inventory.pending = static_cast<fa_ammo_t>(record[headerBytes + i * 2 + 1]);
    }
    return extensionBytes+suffix;
}
