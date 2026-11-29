extern "C" {
#include "p_ammunition.h"
#include "doomstat.h"
#include "d_event.h"
#include "i_lan.h"
#include "m_arcade.h"
#include "p_fluid.h"
#include "p_local.h"
#include "r_state.h"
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

namespace {
constexpr int baseCapacity = 30, backpackCapacity = 60;
constexpr unsigned slugColor = 0xff78b2f5, shellColor = 0xffdec599;
constexpr unsigned char version = 1;
constexpr size_t payloadBytes = MAXPLAYERS * 2;
constexpr size_t headerBytes = 7, extensionBytes = headerBytes + payloadBytes;
constexpr char marker[] = "FA01";

struct Inventory {
    int slugs = 0;
    fa_ammo_t selected = FA_BUCKSHOT;
    fa_ammo_t pending = FA_BUCKSHOT;
    int age = -1;
    unsigned serial = 0;
    bool fireReleaseRequired = false;
    int nextEmptyNotice = 0;
};
std::array<Inventory, MAXPLAYERS> inventories;
bool altHeld = false, switchRequested = false;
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

int P_FluidAmmoSelected(const player_t *player) {
    const auto *inventory = state(player);
    return inventory && P_FluidAmmoEnabled() ? inventory->selected : FA_BUCKSHOT;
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
        (player->ammo[am_shell] > 0 || (P_FluidAmmoEnabled() && P_FluidAmmoReserve(player) > 0));
}

int P_FluidAmmoSelectedAvailable(const player_t *player) {
    return player && (P_FluidAmmoSelected(player) == FA_SLUG ?
        P_FluidAmmoReserve(player) > 0 : player->ammo[am_shell] > 0);
}

int P_FluidAmmoSwitching(const player_t *player) {
    const auto *inventory = state(player);
    return P_FluidAmmoEnabled() && inventory && inventory->age >= 0;
}

int P_FluidAmmoBlocksAttack(const player_t *player) {
    const auto *inventory = state(player);
    return P_FluidAmmoEnabled() && inventory && player->readyweapon == wp_shotgun &&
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
    if (pressed && player.health > 0 && player.readyweapon == wp_shotgun &&
        player.pendingweapon == wp_nochange && !P_FluidAmmoSwitching(&player) &&
        player.psprites[ps_weapon].state == &states[weaponinfo[wp_shotgun].readystate])
        switchRequested = true;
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
    const bool requested = switchRequested && P_FluidAmmoInputAllowed();
    P_FluidAmmoClearRequest();
    if (!P_FluidAmmoEnabled() || player->health <= 0 || player->readyweapon != wp_shotgun ||
        player->pendingweapon != wp_nochange) {
        cancel(inventory);
        return;
    }

    const bool attacking = (player->cmd.buttons & BT_ATTACK) != 0;
    if (inventory.age >= 0) {
        inventory.fireReleaseRequired = attacking;
        ++inventory.age;
        if (inventory.age == FA_SWITCH_COMMIT) {
            inventory.selected = inventory.pending;
            const bool slug = inventory.selected == FA_SLUG;
            notify(player, slug ? "SLUG AMMUNITION SELECTED" : "BUCKSHOT AMMUNITION SELECTED",
                slug ? slugColor : shellColor, 52);
        }
        if (inventory.age == FA_SWITCH_DURATION)
            inventory.age = -1;
        return;
    }

    if (!attacking)
        inventory.fireReleaseRequired = false;
    if (!requested || player->psprites[ps_weapon].state != &states[weaponinfo[wp_shotgun].readystate])
        return;

    inventory.pending = inventory.selected == FA_SLUG ? FA_BUCKSHOT : FA_SLUG;
    inventory.age = 0;
    inventory.serial = ++nextSerial;
    inventory.fireReleaseRequired = attacking;
}

int P_FluidAmmoGetTransition(const player_t *player, fa_transition_t *out) {
    if (!out)
        return 0;
    *out = {};
    const auto *inventory = state(player);
    if (!inventory || !P_FluidAmmoEnabled() || player->readyweapon != wp_shotgun)
        return 0;

    const bool switching = inventory->age >= 0;
    *out = {inventory->selected, switching ? inventory->pending : inventory->selected,
        switching, std::max(0, inventory->age), FA_SWITCH_DURATION, inventory->serial};
    return 1;
}

int P_FluidAmmoGetHud(const player_t *player, fa_hud_t *out) {
    if (!out)
        return 0;
    *out = {};
    if (!state(player) || !P_FluidAmmoEnabled() || player->readyweapon != wp_shotgun)
        return 0;

    const bool slug = P_FluidAmmoUsingSlug(player);
    const int slugs = P_FluidAmmoReserve(player);
    const int shells = player->ammo[am_shell];
    *out = {slug ? FA_SLUG : FA_BUCKSHOT, slug ? slugs : shells,
        slug ? P_FluidAmmoMaximum(player) : player->maxammo[am_shell],
        slug ? shells : slugs, P_FluidAmmoSwitching(player)};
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
    const bool slug = P_FluidAmmoUsingSlug(player);
    notify(player, slug ? "NO SLUGS - SWITCH AMMUNITION" : "NO BUCKSHOT - SWITCH AMMUNITION",
        slug ? slugColor : shellColor, 52);
}

size_t P_FluidAmmoSave(unsigned char *out) {
    if (!out)
        return extensionBytes;

    std::memcpy(out, marker, 4);
    out[4] = version;
    out[5] = payloadBytes & 255;
    out[6] = payloadBytes >> 8;
    for (int i = 0; i < MAXPLAYERS; ++i) {
        out[headerBytes + i * 2] = static_cast<unsigned char>(P_FluidAmmoReserve(&players[i]));
        out[headerBytes + i * 2 + 1] = inventories[i].selected;
    }
    return extensionBytes;
}

size_t P_FluidAmmoLoad(const unsigned char *data, size_t length) {
    P_FluidAmmoReset();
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
                return bytes;
        }
        return 0;
    }

    // Retire a framed but invalid record so preceding extensions remain visible.
    if (record[4] != version || (record[5] | (record[6] << 8)) != payloadBytes)
        return extensionBytes;
    for (int i = 0; i < MAXPLAYERS; ++i)
        if (record[headerBytes + i * 2] > backpackCapacity || record[headerBytes + i * 2 + 1] > FA_SLUG)
            return extensionBytes;
    for (int i = 0; i < MAXPLAYERS; ++i) {
        auto &inventory = inventories[i];
        inventory.slugs = std::min(int(record[headerBytes + i * 2]), P_FluidAmmoMaximum(&players[i]));
        inventory.selected = inventory.pending = static_cast<fa_ammo_t>(record[headerBytes + i * 2 + 1]);
    }
    return extensionBytes;
}
