extern "C" {
#include "p_fluid_plasma.h"
#include "p_weapon_categories.h"
#include "p_ammunition.h"
#include "p_fluid.h"
#include "doomstat.h"
#include "d_event.h"
#include "g_game.h"
#include "p_local.h"
#include "p_weakpoints.h"
#include "m_arcade.h"
#include "i_lan.h"
}
#include "../platform/fluid_charge_rules.h"
#include <array>
#include <cstring>

int p_fluid_plasma = 0, p_fluid_plasma_assets = 0;
int p_fluid_plasma_profile = 2, key_plasma_profile = 0;
int p_fluid_plasma_hud = 1, p_fluid_plasma_fx = 1;
int p_fluid_plasma_sound = 1, p_fluid_plasma_pixels = 1;
void (*R_FluidPlasmaPresentation)(const player_t *);
int (*I_FluidPlasmaReleaseSound)(void) = nullptr;
void (*I_FluidPlasmaStopSound)(int) = nullptr;

namespace {
using namespace doomcharge;
struct PlayerCharge {
    Charge charge;
    unsigned dischargeSerial = 0;
    int nextEmptyNotice = 0;
};
std::array<PlayerCharge, MAXPLAYERS> playerCharge;
bool held = false, pressed = false, released = false, modeRequested = false;
constexpr char marker[] = "FP01";
constexpr size_t header = 7, bytes = header + MAXPLAYERS;

Profile selected(const Charge &charge) {
    if (p_fluid_plasma_profile == FP_ION) return Profile::Ion;
    if (p_fluid_plasma_profile == FP_THERMAL) return Profile::Thermal;
    return charge.selected;
}
bool eligible(const player_t *player) {
    return P_FluidPlasmaOwnsAlt(player) && player->pendingweapon == wp_nochange;
}
bool ready(const player_t *player) {
    return player->psprites[ps_weapon].state == &states[weaponinfo[wp_plasma].readystate];
}
void notice(player_t *player, const char *message, Profile profile) {
    if (!p_fluid_plasma_hud ||
        !P_HudAmmoNotice(message, profile == Profile::Ion ? 0xff81baff : 0xfff38d4a, 52)) {
        static char fallback[40];
        const auto length=std::min(std::strlen(message),sizeof(fallback)-1);
        std::memcpy(fallback,message,length);
        fallback[length]='\0';
        player->message=fallback;
    }
}
}

int P_FluidPlasmaEnabled(void) {
    return p_fluid_plasma && p_fluid_plasma_assets && P_FluidWeaponsEnabled() &&
        !netgame && !lan_session && !deathmatch && !demoplayback && !demorecording && !arcade_active;
}
int P_FluidPlasmaOwnsAlt(const player_t *player) {
    return player == &players[consoleplayer] && player->health > 0 &&
        player->readyweapon == wp_plasma && !P_WcfActive(player) && P_FluidPlasmaEnabled();
}
int P_FluidPlasmaBlocksAttack(const player_t *player) {
    return player == &players[consoleplayer] && player->readyweapon == wp_plasma && !P_WcfActive(player) &&
        blocksPrimary(playerCharge[consoleplayer].charge);
}
void P_FluidPlasmaClearInput(void) {
    pressed = released = modeRequested = false;
}
void P_FluidPlasmaCancel(player_t *player) {
    if (player != &players[consoleplayer]) return;
    auto &charge = playerCharge[consoleplayer].charge;
    charge.fireReleaseRequired |= charge.phase != Phase::Idle &&
        ((player->cmd.buttons & BT_ATTACK) || G_PrimaryFireHeld());
    const bool active=charge.phase!=Phase::Idle;
    cancel(charge);
    P_FluidPlasmaClearInput();
    if (active && I_FluidPlasmaStopSound) I_FluidPlasmaStopSound(0);
    if (active && R_FluidPlasmaPresentation) R_FluidPlasmaPresentation(nullptr);
}
void P_FluidPlasmaLevelChanged(void) {
    for (auto &state : playerCharge) {
        const auto profile = state.charge.selected;
        state = {};
        state.charge.selected = profile;
    }
    P_FluidPlasmaClearInput();
    if (I_FluidPlasmaStopSound) I_FluidPlasmaStopSound(1);
    if (R_FluidPlasmaPresentation) R_FluidPlasmaPresentation(nullptr);
}
void P_FluidPlasmaReset(void) {
    playerCharge = {};
    P_FluidPlasmaLevelChanged();
}
void P_FluidPlasmaInput(int altDown, int allowed) {
    const bool down = altDown != 0;
    const bool rising = down && !held;
    const bool falling = !down && held;
    held = down;
    auto *player = &players[consoleplayer];
    if (!allowed) {
        if (paused && !falling && down) {
            P_FluidPlasmaClearInput();
            return;
        }
        P_FluidPlasmaCancel(player);
        return;
    }
    if (eligible(player)) {
        pressed |= rising && ready(player);
        released |= falling;
    }
}
void P_FluidPlasmaModeInput(int edge, int allowed) {
    if (edge && allowed && p_fluid_plasma_profile == 2 &&
        eligible(&players[consoleplayer]) && ready(&players[consoleplayer]))
        modeRequested = true;
}
void P_FluidPlasmaTick(player_t *player) {
    if (player != &players[consoleplayer] || paused) return;
    auto &state = playerCharge[consoleplayer];
    auto &charge = state.charge;
    const bool primary = (player->cmd.buttons & BT_ATTACK) != 0;
    if (!eligible(player) || !P_FluidAmmoInputAllowed()) {
        P_FluidPlasmaCancel(player);
        if (!primary || player->readyweapon != wp_plasma)
            charge.fireReleaseRequired = false;
        return;
    }
    const bool readyNow = ready(player);
    const int cells = player->ammo[am_cell];
    if (charge.phase == Phase::Idle && modeRequested && readyNow && p_fluid_plasma_profile == 2) {
        charge.selected = charge.selected == Profile::Ion ? Profile::Thermal : Profile::Ion;
        notice(player, charge.selected == Profile::Ion ? "ION DISCHARGE SELECTED" :
            "THERMAL OVERCHARGE SELECTED", charge.selected);
    }
    if (charge.phase == Phase::Idle && pressed && readyNow && cells < minCells &&
        leveltime >= state.nextEmptyNotice) {
        notice(player, "INSUFFICIENT CELLS", selected(charge));
        state.nextEmptyNotice = leveltime + TICRATE;
    }

    const auto configuration = charge.selected;
    charge.selected = selected(charge);
    const int oldAge = charge.age;
    tick(charge, {true, readyNow, pressed, released, held, primary, cells});
    charge.selected = configuration;
    if (oldAge < minChargeTics && charge.age >= minChargeTics)
        notice(player, "CHARGE READY", charge.locked);
    P_FluidPlasmaClearInput();
}
int P_FluidPlasmaTakeRelease(player_t *player, fp_discharge_t *out) {
    if (!out || player!=&players[consoleplayer]) return 0;
    *out={};
    auto &state = playerCharge[consoleplayer];
    auto &charge = state.charge;
    if (charge.phase != Phase::ReleasePending) return 0;
    const int cells = cost(charge.age);
    if (!eligible(player) || !ready(player) || cells < minCells || cells > player->ammo[am_cell]) {
        P_FluidPlasmaCancel(player);
        return 0;
    }
    *out = {static_cast<int>(charge.locked), charge.age, powerPercent(charge.age),
        cells, ++state.dischargeSerial};
    player->ammo[am_cell] -= cells;
    beginRecovery(charge);
    return 1;
}
int P_FluidPlasmaPresentation(const player_t *player, fp_presentation_t *out) {
    if (!out) return 0;
    *out={};
    if (!P_FluidPlasmaOwnsAlt(player)) return 0;
    const auto &state = playerCharge[consoleplayer];
    const auto &charge = state.charge;
    const int profile = static_cast<int>(selected(charge));
    *out = {static_cast<int>(charge.phase), profile, charge.phase == Phase::Idle ?
        profile : static_cast<int>(charge.locked), charge.age, maxChargeTics,
        chargePercent(charge.age), cost(charge.age), affordableAge(player->ammo[am_cell]),
        charge.recovery, charge.serial, state.dischargeSerial};
    return 1;
}
size_t P_FluidPlasmaSave(unsigned char *out) {
    if (!out) return bytes;
    std::memcpy(out, marker, 4);
    out[4] = 1;
    out[5] = MAXPLAYERS;
    out[6] = 0;
    for (size_t i = 0; i < playerCharge.size(); ++i)
        out[header+i] = static_cast<unsigned char>(playerCharge[i].charge.selected);
    return bytes;
}
size_t P_FluidPlasmaLoad(const unsigned char *data, size_t length) {
    P_FluidPlasmaReset();
    if (!data) return 0;
    for (size_t n = std::min(bytes, length); n >= 4; --n) {
        const auto *record = data + length - n;
        if (std::memcmp(record, marker, 4)) continue;
        if (n != bytes || record[4] != 1 || record[5] != MAXPLAYERS || record[6] != 0) return n;
        for (size_t i = 0; i < playerCharge.size(); ++i)
            if (record[header+i] > FP_THERMAL) return n;
        for (size_t i = 0; i < playerCharge.size(); ++i)
            playerCharge[i].charge.selected = static_cast<Profile>(record[header+i]);
        return n;
    }
    return 0;
}
