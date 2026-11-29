#include <array>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

extern "C" {
#include "doomstat.h"
#include "d_main.h"
#include "g_game.h"
#include "m_argv.h"
#include "m_random.h"
#include "p_local.h"
#include "p_ammunition.h"
#include "p_fluid_plasma.h"
#include "p_acid.h"
#include "p_boom.h"
#include "p_encounter.h"
#include "p_incendiary.h"
#include "r_state.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"
void G_DoSaveGame(void);
void G_DoLoadGame(void);
void G_PlayerReborn(int);
void A_FireShotgun(player_t *, pspdef_t *);
void A_FireShotgun2(player_t *, pspdef_t *);
boolean P_CheckAmmo(player_t *);
extern int prndindex, rndindex;
}

namespace {
void check(bool condition, const char *message) {
    if (!condition) {
        std::fprintf(stderr, "Fluid Ammunition: %s\n", message);
        std::exit(1);
    }
}

player_t &player = players[0];

void prepareShotgun() {
    player.health = 100;
    player.readyweapon = wp_shotgun;
    player.pendingweapon = wp_nochange;
    player.weaponowned[wp_shotgun] = true;
    player.psprites[ps_weapon].state = &states[weaponinfo[wp_shotgun].readystate];
    player.cmd.buttons = 0;
}

void requestSwitch() {
    P_FluidAmmoInput(0, 1);
    P_FluidAmmoInput(1, 1);
    P_FluidAmmoInput(0, 1);
    P_FluidAmmoTick(&player);
}

void advance(int tics) {
    for (int i = 0; i < tics; ++i)
        P_FluidAmmoTick(&player);
}

std::vector<unsigned char> encode() {
    std::vector<unsigned char> data(P_FluidAmmoSave(nullptr));
    check(P_FluidAmmoSave(data.data()) == data.size(), "save size");
    return data;
}

void restore(const std::vector<unsigned char> &data) {
    P_FluidAmmoLoad(data.data(), data.size());
    check(!P_FluidAmmoSwitching(&player), "restore cancels the animation");
}

mobj_t boxFixture() {
    mobj_t box{};
    box.sprite = SPR_SBOX;
    for (int i = 0; i < NUMMOBJTYPES; ++i) {
        if (mobjinfo[i].doomednum != 2049) continue;
        box.type = static_cast<mobjtype_t>(i);
        box.info = &mobjinfo[i];
        break;
    }
    check(box.info != nullptr, "map-placed shell box type");
    box.spawnpoint = {0, 16, 0, 2049, 7};
    return box;
}

void rules() {
    consoleplayer = 0;
    gamestate = GS_LEVEL;
    prepareShotgun();
    P_FluidAmmoReset();
    check(!P_FluidAmmoEnabled() && p_fluid_slug_chance == 5, "feature and bonus defaults");
    p_fluid_ammunition = p_fluid_ammo_assets = 1;
    check(P_FluidAmmoEnabled(), "eligible single player");
    check(P_FluidAmmoReserve(&player) == 0 && P_FluidAmmoMaximum(&player) == 30, "new reserve");
    check(P_FluidAmmoGive(&player, -1) == 0 && !P_FluidAmmoConsume(&player), "invalid grant and consumption");
    check(!P_FluidAmmoShotgunAvailable(&player), "both reserves empty");
    player.ammo[am_shell] = 30;
    player.maxammo[am_shell] = 50;
    check(P_FluidAmmoShotgunAvailable(&player) && P_FluidAmmoSelectedAvailable(&player), "shells only");
    check(P_FluidAmmoGive(&player, 25) == 25 && P_FluidAmmoGive(&player, 10) == 5 &&
          P_FluidAmmoGive(&player, 10) == 0, "base capacity and box cap");
    player.backpack = true;
    check(P_FluidAmmoMaximum(&player) == 60 && P_FluidAmmoGive(&player, 30) == 30 &&
          P_FluidAmmoGive(&player, 30) == 0, "backpack capacity and repeat cap");

    player.backpack = false;
    P_FluidAmmoGive(&player, 10); // Clamp to native capacity after loss of the backpack.
    fa_hud_t hud{};
    check(P_FluidAmmoGetHud(&player, &hud) && hud.selected == FA_BUCKSHOT && hud.reserve == 30, "buckshot HUD");
    P_FluidAmmoInput(1, 1);
    P_FluidAmmoTick(&player);
    check(P_FluidAmmoSwitching(&player) && P_FluidAmmoBlocksAttack(&player), "one edge starts the switch");
    const auto beforeCommit = encode();
    paused = true;
    advance(FA_SWITCH_DURATION);
    paused = false;
    fa_transition_t transition{};
    P_FluidAmmoGetTransition(&player, &transition);
    check(transition.age == 0, "paused tic does not advance");
    advance(FA_SWITCH_COMMIT - 1);
    check(P_FluidAmmoSelected(&player) == FA_BUCKSHOT && !P_FluidAmmoConsume(&player), "old selection before commit");
    advance(1);
    check(P_FluidAmmoGetHud(&player, &hud) && hud.selected == FA_SLUG && hud.reserve == 30, "equal-count HUD switches mode on the commit tic");
    const auto afterCommit = encode();
    player.cmd.buttons = BT_ATTACK;
    for (int i = 0; i < 2 * FA_SWITCH_DURATION; ++i) {
        P_FluidAmmoInput(1, 1);
        advance(1);
    }
    check(!P_FluidAmmoSwitching(&player) && P_FluidAmmoBlocksAttack(&player), "held alternate cannot toggle and held attack stays blocked");
    player.cmd.buttons = 0;
    advance(1);
    check(P_FluidAmmoConsume(&player) && P_FluidAmmoReserve(&player) == 29 &&
          player.ammo[am_shell] == 30, "consumption affects only slugs");
    player.ammo[am_shell] = 0;
    check(P_FluidAmmoShotgunAvailable(&player) && P_FluidAmmoSelectedAvailable(&player), "slugs only");

    restore(beforeCommit);
    check(P_FluidAmmoSelected(&player) == FA_BUCKSHOT && !P_FluidAmmoSelectedAvailable(&player) &&
          P_FluidAmmoShotgunAvailable(&player), "before-commit save restores empty buckshot while slugs remain");
    restore(afterCommit);
    check(P_FluidAmmoSelected(&player) == FA_SLUG, "after-commit save restores slug mode");
    p_fluid_ammunition = 0;
    check(P_FluidAmmoSelected(&player) == FA_BUCKSHOT && !P_FluidAmmoGetHud(&player, &hud), "disabled HUD uses its vanilla path");
    p_fluid_ammunition = 1;
    check(P_FluidAmmoSelected(&player) == FA_SLUG, "re-enabling restores the dormant mode");
    requestSwitch();
    P_FluidAmmoLevelChanged();
    check(P_FluidAmmoSelected(&player) == FA_SLUG && P_FluidAmmoReserve(&player) == 30, "level transition preserves committed state");
    requestSwitch();
    advance(FA_SWITCH_COMMIT);
    player.pendingweapon = wp_pistol;
    advance(1);
    check(!P_FluidAmmoSwitching(&player) && P_FluidAmmoSelected(&player) == FA_BUCKSHOT, "weapon change after commit keeps the new mode");
    prepareShotgun();
    requestSwitch();
    player.health = 0;
    advance(1);
    check(!P_FluidAmmoSwitching(&player), "death cancels the switch");
    prepareShotgun();
    requestSwitch();
    p_fluid_ammunition = 0;
    advance(1);
    check(!P_FluidAmmoSwitching(&player) && !P_FluidAmmoConsume(&player) && !P_FluidAmmoGive(&player, 10) &&
          !P_FluidAmmoShotgunAvailable(&player) && P_FluidAmmoReserve(&player) == 30, "disabled inventory is dormant");
    p_fluid_ammunition = 1;
    P_FluidAmmoInput(1, 0);
    P_FluidAmmoInput(1, 1);
    advance(1);
    check(!P_FluidAmmoSwitching(&player), "held input through menu or focus boundary cannot switch");
    player.psprites[ps_weapon].state = &states[S_SGUN2];
    P_FluidAmmoInput(0, 1);
    P_FluidAmmoInput(1, 1);
    prepareShotgun();
    advance(1);
    check(!P_FluidAmmoSwitching(&player), "click during firing does not queue a later switch");
    requestSwitch();
    check(P_FluidAmmoSwitching(&player), "press and release before a tic still switches");
    P_FluidAmmoReborn(0);
    check(!P_FluidAmmoSwitching(&player) && P_FluidAmmoReserve(&player) == 0 &&
          P_FluidAmmoSelected(&player) == FA_BUCKSHOT, "rebirth clears state");

    for (auto index : {0, 4, 5, 7, 8}) {
        auto bad = afterCommit;
        bad[index] = 255;
        restore(bad);
        check(P_FluidAmmoReserve(&player) == 0 && P_FluidAmmoSelected(&player) == FA_BUCKSHOT, "malformed save cannot partially restore");
    }
    auto truncated = afterCommit;
    truncated.pop_back();
    restore(truncated);
    check(!P_FluidAmmoReserve(&player), "truncated save");
    restore({});
    check(!P_FluidAmmoReserve(&player), "legacy save");

    auto box = boxFixture();
    p_fluid_slug_chance = 25;
    int reward = 0;
    for (int x = 0; x < 200 && !reward; ++x) {
        box.spawnpoint.x = static_cast<short>(x);
        reward = P_FluidAmmoBoxBonus(&box);
    }
    const int randomIndex = rndindex;
    const int playIndex = prndindex;
    leveltime += 500;
    check(reward == 10 && P_FluidAmmoBoxBonus(&box) == reward &&
          rndindex == randomIndex && prndindex == playIndex, "box decision is stable and independent of both RNGs");
    box.flags = MF_DROPPED;
    check(!P_FluidAmmoBoxBonus(&box), "dropped box excluded");
    box.flags = 0;
    box.sprite = SPR_SHEL;
    check(!P_FluidAmmoBoxBonus(&box), "individual shells excluded");
    box.sprite = SPR_SBOX;
    p_fluid_slug_chance = 0;
    check(!P_FluidAmmoBoxBonus(&box), "zero-percent bonus");
}

std::array<int, 3> shotKinds{};
uint64_t slugDischarge;
void recordAttack(const wp_damage_event_t *event) {
    if (event->kind == WP_SHOTGUN_SLUG) {
        ++shotKinds[0];
        slugDischarge = event->dischargeId;
        check(event->weapon == wp_shotgun && event->baseDamage == 140, "native slug event identity and damage");
    } else if (event->kind == WP_SHOTGUN_PELLET) {
        ++shotKinds[event->weapon == wp_shotgun ? 1 : 2];
    }
}

void loadGame(const char *name) {
    std::string path = name;
    G_LoadGame(path.data());
    G_DoLoadGame();
    gameaction = ga_nothing;
}

bool hasNotice(const char *message) {
    combat_notice_t notices[3]{};
    const int count = P_HudNotices(notices);
    for (int i = 0; i < count; ++i)
        if (notices[i].kind == HUD_AMMUNITION && std::strcmp(notices[i].text, message) == 0)
            return true;
    return false;
}

void integration() {
    R_BeforeTic = nullptr;
    p_fluid_ammunition = p_fluid_ammo_assets = 1;
    auto encounter = ED_DefaultConfig();
    encounter.enabled = encounter.monsters = 1;
    encounter.seed = 404;
    ED_Configure(&encounter);
    P_AcidConfigure(1);
    P_IncendiaryConfigure(1);
    P_WeakpointConfigure(1, 1, 0);
    P_WeakpointConfigureExtras(1, 0);
    G_InitNew(sk_medium, 1, 1);
    prepareShotgun();
    P_HudConfigureAmmo(1);
    check(!P_FluidAmmoReserve(&player), "native new game resets reserve");
    check(p_boom_compat && P_BoomSave(nullptr) > 0, "fixture uses Boom compatibility");
    const auto *palette = static_cast<const byte *>(W_CacheLumpName(const_cast<char *>("PLAYPAL"), PU_CACHE));
    const auto *translation = V_BlueAmmoTranslation();
    bool blueDigit = false;
    for (int i = 0; i < 256; ++i) {
        const auto *original = palette + i * 3;
        if (original[0] < 180 || original[1] != 0 || original[2] != 0) continue;
        const auto *mapped = palette + translation[i] * 3;
        blueDigit |= mapped[2] >= 160 && mapped[2] > mapped[0] && mapped[2] > mapped[1];
    }
    check(blueDigit, "classic ready-ammo red highlights translate to visible PLAYPAL blue");

    auto *shooter = player.mo;
    const auto x = shooter->x, y = shooter->y;
    auto *pack = P_SpawnMobj(x, y, ONFLOORZ, MT_MISC24);
    check(pack->sprite == SPR_BPAK, "backpack fixture");
    P_TouchSpecialThing(pack, shooter);
    check(player.backpack && P_FluidAmmoReserve(&player) == 30, "native backpack grants 30");
    check(hasNotice("PICKED UP 30 SLUG ROUNDS"), "backpack posts a slug reward notice");

    p_fluid_slug_chance = 25;
    auto fixture = boxFixture();
    auto *box = P_SpawnMobj(x, y, ONFLOORZ, fixture.type);
    box->spawnpoint = fixture.spawnpoint;
    while (!P_FluidAmmoBoxBonus(box)) ++box->spawnpoint.x;
    player.ammo[am_shell] = player.maxammo[am_shell];
    const auto spawnpoint = box->spawnpoint;
    P_TouchSpecialThing(box, shooter);
    check(P_FluidAmmoReserve(&player) == 40 && player.ammo[am_shell] == player.maxammo[am_shell], "native shell box is accepted with shells full");
    check(hasNotice("PICKED UP 10 SLUG ROUNDS"), "qualifying shell box posts a slug reward notice");

    auto *persistedBox = P_SpawnMobj(x + 4 * FRACUNIT, y, ONFLOORZ, fixture.type);
    persistedBox->spawnpoint = spawnpoint;
    const int reward = P_FluidAmmoBoxBonus(persistedBox);
    check(reward == 10, "persisted box has stable bonus");

    auto *target = P_SpawnMobj(x + 64 * FRACUNIT, y, ONFLOORZ, MT_BABY);
    target->health = 1000;
    shooter->angle = 0;
    P_WeakpointImpact = recordAttack;
    requestSwitch();
    advance(FA_SWITCH_DURATION);
    const int shells = player.ammo[am_shell];
    A_FireShotgun(&player, &player.psprites[ps_weapon]);
    check(P_FluidAmmoReserve(&player) == 39 && player.ammo[am_shell] == shells &&
          shotKinds[0] == 1 && slugDischarge != 0, "native slug consumes one round and emits one discharge");
    check(P_WeakpointBleedTier(target) == 2, "Arachnotron slug bleeding begins at tier two");
    A_FireShotgun(&player, &player.psprites[ps_weapon]);
    check(P_WeakpointBleedTier(target) == 3, "second slug reaches tier three");
    requestSwitch();
    advance(FA_SWITCH_DURATION);
    A_FireShotgun(&player, &player.psprites[ps_weapon]);
    check(player.ammo[am_shell] == shells - 1 && shotKinds[1] > 0, "native buckshot retains its pellet category and shell cost");
    player.readyweapon = wp_supershotgun;
    A_FireShotgun2(&player, &player.psprites[ps_weapon]);
    check(player.ammo[am_shell] == shells - 3 && shotKinds[2] > 0 && P_FluidAmmoReserve(&player) == 38, "super shotgun remains native");
    prepareShotgun();
    requestSwitch();
    advance(FA_SWITCH_COMMIT);
    check(P_FluidAmmoSelected(&player) == FA_SLUG, "native save after commit");

    auto *acid = P_SpawnMobj(x, y + 48 * FRACUNIT, ONFLOORZ, MT_BARREL);
    P_AcidBarrelDamaged(acid, shooter, acid->health, acid->health - 1);
    auto *oil = P_SpawnMobj(x, y + 64 * FRACUNIT, ONFLOORZ, MT_MISC77);
    P_IncendiaryDamage(oil, shooter, shooter, 1);
    check(P_AcidPoolCount() > 0 && P_IncendiaryPoolCount() > 0, "acid and oil fixtures are active");
    sectors[0].floor_xoffs = 3 * FRACUNIT;
    const auto directorSize = ED_Save(nullptr);
    check(directorSize > 0, "encounter record is active");
    G_SaveGame(5, const_cast<char *>("FLUID AMMO CONTRACT"));
    G_DoSaveGame();

    auto verifyWorld = [&] {
        check(sectors[0].floor_xoffs == 3 * FRACUNIT, "Boom floor offsets restore");
        check(P_AcidPoolCount() > 0, "acid pools restore");
        check(P_IncendiaryPoolCount() > 0, "incendiary pools restore");
        check(ED_Save(nullptr) == directorSize, "Encounter restores");
        bool restoredTarget = false, restoredBox = false;
        for (auto *thinker = thinkercap.next; thinker != &thinkercap; thinker = thinker->next) {
            if (thinker->function.acp1 != reinterpret_cast<actionf_p1>(P_MobjThinker)) continue;
            auto *actor = reinterpret_cast<mobj_t *>(thinker);
            if (actor->type == MT_BABY && actor->x == x + 64 * FRACUNIT)
                restoredTarget = P_WeakpointBleedTier(actor) == 3;
            if (actor->sprite == SPR_SBOX && actor->x == x + 4 * FRACUNIT && actor->y == y)
                restoredBox = P_FluidAmmoBoxBonus(actor) == reward;
        }
        check(restoredTarget && restoredBox, "Weak Points and original shell-box identity restore");
    };

    loadGame("doomsav5.dsg");
    check(P_FluidAmmoSelected(&player) == FA_SLUG && P_FluidAmmoReserve(&player) == 38 &&
          !P_FluidAmmoSwitching(&player), "new save restores the committed selection and reserve");
    verifyWorld();
    std::ifstream current("doomsav5.dsg", std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(current)), {});
    check(bytes.size() > P_FluidAmmoSave(nullptr) + P_FluidPlasmaSave(nullptr), "native save file was produced");
    bytes.resize(bytes.size() - P_FluidPlasmaSave(nullptr));
    bytes.resize(bytes.size() - P_FluidAmmoSave(nullptr));
    std::ofstream legacy("fluid-ammo-legacy.dsg", std::ios::binary);
    legacy.write(bytes.data(), bytes.size());
    legacy.close();
    loadGame("fluid-ammo-legacy.dsg");
    check(!P_FluidAmmoReserve(&player) && P_FluidAmmoSelected(&player) == FA_BUCKSHOT, "legacy save defaults to buckshot");
    verifyWorld();

    prepareShotgun();
    player.ammo[am_shell] = 0;
    P_FluidAmmoGive(&player, 1);
    check(!P_CheckAmmo(&player) && player.pendingweapon == wp_nochange, "empty buckshot keeps the shotgun selected while slugs remain");
    check(hasNotice("NO BUCKSHOT - SWITCH AMMUNITION"), "empty selected reserve posts the expected notice");
    requestSwitch();
    advance(FA_SWITCH_DURATION);
    check(P_CheckAmmo(&player) && P_FluidAmmoConsume(&player), "slug-only shotgun can fire");
    check(!P_CheckAmmo(&player) && (player.pendingweapon != wp_nochange || player.readyweapon != wp_shotgun),
          "both empty reserves permit normal fallback");

    auto *lostSoul = P_SpawnMobj(x + 96 * FRACUNIT, y, ONFLOORZ, MT_SKULL);
    lostSoul->health = 500;
    wp_damage_event_t attack{};
    attack.target = lostSoul;
    attack.source = attack.inflictor = player.mo;
    attack.kind = WP_SHOTGUN_SLUG;
    attack.baseDamage = 140;
    P_WeakpointResolve(&attack);
    check(attack.finalDamage == lostSoul->health, "vulnerability defeats a Lost Soul with a slug");
    P_WeakpointConfigure(1, 0, 0);
    attack.resolved = 0;
    P_WeakpointResolve(&attack);
    check(attack.finalDamage == 140, "vulnerability disabled retains base damage");

    auto *human = P_SpawnMobj(x + 96 * FRACUNIT, y - 64 * FRACUNIT, ONFLOORZ, MT_POSSESSED);
    attack.target = human;
    attack.impact.region = WP_HEAD;
    attack.impact.confidence = 100;
    attack.resolved = 0;
    P_WeakpointResolve(&attack);
    check(attack.finalDamage > 140, "verified head hit on an unaware supported monster");
    human->target = player.mo;
    attack.resolved = 0;
    P_WeakpointResolve(&attack);
    check(attack.finalDamage == 140, "a stationary monster with a target is aware");
    std::puts("PASS Fluid Ammunition native pickups, combat and save compatibility");
    std::exit(0);
}
}

int main(int argc, char **argv) {
    char app[] = "fluid-ammunition-test", fluid[] = "-fluidweapons", pack[] = "test-pack";
    if (argc == 1) {
        char *args[] = {app, fluid, pack};
        myargc = 3;
        myargv = args;
        rules();
        std::puts("PASS Fluid Ammunition inventory, transitions, pickups and byte format");
        return 0;
    }
    if (argc != 3)
        return 2;
    char iwad[] = "-iwad", file[] = "-file", warp[] = "-warp", one[] = "1", checkMap[] = "-checkbigmap";
    char noMusic[] = "-nomusic", noSound[] = "-nosound", config[] = "-config", cfg[] = "ammo-test.cfg";
    char *args[] = {app, iwad, argv[1], file, argv[2], warp, one, checkMap, noMusic, noSound, config, cfg, fluid, pack};
    myargc = sizeof(args) / sizeof(args[0]);
    myargv = args;
    R_BeforeTic = integration;
    D_DoomMain();
    return 1;
}
