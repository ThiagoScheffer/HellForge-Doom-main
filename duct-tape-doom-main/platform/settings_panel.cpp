/* The F4 graphics options; see settings_panel.h. */
extern "C"
{
#include "doomtype.h"
#include "../linuxdoom-1.10/p_weakpoints.h"
#include "../linuxdoom-1.10/p_weapon_categories.h"
#include "m_argv.h"
#include "audio/made_bank.h"
#include "audio/ambient_synth.h"
#include "audio/ambience.h"
    extern int netgame, demoplayback, demorecording;
}
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <locale>
#include <string>
#include "settings_panel.h"
#include "settings_layout.h"
#include "../linuxdoom-1.10/p_abyssal.h"
#include "abyssal_health_balance.h"
#include "terror_immersion.h"
#include "game_profile.h"
#include "wad_probe.h"
#include "performance_trace.h"

namespace doom3d
{
    static bool unavailable(const Settings &) { return false; }

    bool validPeekBinding(int code)
    {
        if (code <= SDL_SCANCODE_UNKNOWN || code >= SDL_SCANCODE_COUNT)
            return false;
        switch (code)
        {
        case SDL_SCANCODE_ESCAPE:
        case SDL_SCANCODE_Q:
        case SDL_SCANCODE_F:
        case SDL_SCANCODE_PAUSE:
        case SDL_SCANCODE_F1:
        case SDL_SCANCODE_F2:
        case SDL_SCANCODE_F3:
        case SDL_SCANCODE_F4:
        case SDL_SCANCODE_F5:
        case SDL_SCANCODE_F6:
        case SDL_SCANCODE_F7:
        case SDL_SCANCODE_F8:
        case SDL_SCANCODE_F9:
        case SDL_SCANCODE_F10:
        case SDL_SCANCODE_F11:
        case SDL_SCANCODE_F12:
            return false;
        default:
            return *SDL_GetScancodeName((SDL_Scancode)code) != 0;
        }
    }
    bool validEquipmentBinding(int code) {
        // Only unreserved letter keys: avoid movement, weapons, use, menus and modifiers.
        return code>=SDL_SCANCODE_A&&code<=SDL_SCANCODE_Z&&validPeekBinding(code)&&
            code!=SDL_SCANCODE_W&&code!=SDL_SCANCODE_A&&code!=SDL_SCANCODE_S&&code!=SDL_SCANCODE_D&&
            code!=SDL_SCANCODE_E&&code!=SDL_SCANCODE_R;
    }
    namespace
    {
        bool livingProfileAvailable(int kind)
        {
            for (int layer = 0; layer < AMBIENCE_LAYERS; ++layer)
                if (MadeBank_Loop(kind, layer)) return true;
            return false;
        }
        bool anyLivingProfileAvailable()
        {
            for (int kind = AMBIENT_CAVERN; kind <= AMBIENT_ELECTRICAL; ++kind)
                if (livingProfileAvailable(kind)) return true;
            return false;
        }
        bool fluidAmmoOptionAvailable(const Settings &s)
        {
            return s.accelerated && s.fluidWeapons && s.fluidAmmoAssets;
        }
        bool fluidAmmoChildAvailable(const Settings &s)
        {
            return s.fluidAmmunition && fluidAmmoOptionAvailable(s);
        }
        bool fluidPlasmaAvailable(const Settings &s)
        {
            return s.accelerated && s.fluidWeapons && s.fluidPlasmaAssets;
        }
        bool fluidPlasmaOptions(const Settings &s)
        {
            return s.fluidPlasma && fluidPlasmaAvailable(s);
        }
        Option plasmaBinding(Settings &s)
        {
            Option option{};
            option.kind = OptionKind::Key;
            option.key = "key_plasma_profile";
            option.title = "Switch plasma energy profile";
            option.flag = &s.plasmaProfileKey;
            option.tip = "Press Enter, then an unused key. Escape cancels. Delete clears.";
            option.enabled = [](const Settings &d)
            { return fluidPlasmaOptions(d) && d.fluidPlasmaProfile == 2; };
            return option;
        }
        Option equipmentBinding(Settings &s,bool mode) {
            Option o{};o.kind=OptionKind::Key;o.key=mode?"equipment_mode_key":"equipment_key";
            o.title=mode?"Switch amplifier mode":"Activate stored equipment";
            o.flag=mode?&s.equipmentModeKey:&s.equipmentKey;
            o.tip="Press Enter and an unused key. Delete clears.";
            o.enabled=[](const Settings &d){return d.accelerated&&d.equipmentInventory;};return o;
        }
        Option specialBinding(Settings &s,bool cycle) {
            Option o{};o.kind=OptionKind::Key;o.key=cycle?"special_switch_key":"special_deploy_key";
            o.title=cycle?"Switch special item":"Deploy special item";o.flag=cycle?&s.specialSwitchKey:&s.specialDeployKey;
            o.tip="Press Enter and an unused letter key. Delete clears.";return o;
        }
        const char *solidMapText(const char *mapped, const char *legacy)
        {
            return M_CheckParm((char *)"-solidmaps") ? mapped : legacy;
        }
        const char *effectCost(const char *key)
        {
            struct Cost
            {
                const char *key, *note;
            };
            static constexpr char demonCost[] =
                "BOUNDED CPU / GEOMETRY COST: Nearby supported demons only. "
                "Reuses existing pixel particles and environmental lighting without persistent simulation or new lights.";
            static const Cost costs[] = {
                {"demons_immersion", demonCost},
                {"cacodemon_saliva", demonCost},
                {"cacodemon_attack_vapor", demonCost},
                {"pain_elemental_embers", demonCost},
                {"baked_lights", "CPU / LOAD COST: builds static lighting and traces light for items and monsters. Moving sectors can start local re-bakes."},
                {"window_light", "LOAD-TIME SKY VISIBILITY: diffuse window fill uses the existing ambient bake. Authored outward night lamps still use static emitters."},
                {"rain_detail", "BOUNDED CPU/GEOMETRY COST: controls near and far rainfall and supplemental geometry."},
                {"rain_puddles", "LOW CPU/GPU COST: cached wear records and small rings in the existing particle batch."},
                {"rain_runoff", "BOUNDED CPU/GEOMETRY COST: cached steps and short streams."},
                {"rain_dripping", "LOW BOUNDED GEOMETRY COST: analytical drips reuse the rain particle batch."},
                {"weather_penetration", "BOUNDED CPU/GEOMETRY COST: cached openings and localized weather particles, independent of Window Glass."},
                {"moving_relight", "CPU COST: local lamp, sun and diffuse sky updates run in the background; large affected regions can still cause frame-time spikes."},
                {"grid_sprite_light", "LOAD / MEMORY COST: precomputes interpolated samples to reduce per-frame sprite-light tracing."},
                {"map_light_cache", "DISK CACHE: reuses compatible lighting stages during level loads. Moving-sector updates still run."},
                {"chain_collapses", "BOUNDED GAMEPLAY COST: one local support check every four tics; at most two secondary generations."},
                {"environment_budget", "BOUNDED COST: 64 / 128 / 256 extra dust particles."},
                {"electrical_damage", "BOUNDED COST: 16 faults, at most two flashes per tic."},
                {"shore_ripples", "HIGH COST: many shoreline particles. Off by default."},
                {"texture_acid_bubbles", "BOUNDED CPU GEOMETRY: acid and lava share up to 32 nearby bubbles and 1,536 pixel blocks per frame."},
                {"texture_lava_bubbles", "BOUNDED CPU GEOMETRY: acid and lava share up to 32 nearby bubbles and 1,536 pixel blocks per frame."},
                {"immersive_sky", "GPU COST: adds cloud texture fetches and procedural horizon shading for sky pixels."},
                {"environmental_footprints", "BOUNDED COST: one player trail, sharing a 96-print limit with corpse-pool tracks."},
                {"destructible_organic_decorations", "EVENT-DRIVEN COST. Uses shared damaged artwork and bounded physical fragments."},
                {"destructible_light_fixtures", "EVENT-DRIVEN COST. Uses existing electrical effects and regional background relighting."},
                {"decoration_ambience", "BOUNDED COST: only maps with fewer than 200 spawned monsters; 12 bodies, 48 flies and 24 worms maximum."},
                {"texture_chained_baron", "LOW LOCALIZED GPU / BOUNDED CPU COST: Animates one verified wall-art family and reuses the nearby wall blood emitters."},
                {"corpse_decomposition", "BOUNDED COST: under 200 map monsters, up to 199 corpse ages and 8 MiB estimated cached sprite variants."},
                {"reflections", "HIGH GPU COST: renders the reflected scene again."},
                {"glass_reflections", "HIGH GPU COST: another reflected scene when visible."},
                {"msaa", "GPU COST rises with sample count and resolution."},
                {"chromatic_aberration", "GPU COST: two additional scene-color samples per affected pixel."},
                {"scale", "GPU COST rises with resolution. 75%/50% are faster."},
                {"flashlight_shadows", "VARIABLE COST: rises with things inside the beam."},
                {"sun_shadows", "LOAD-TIME COST: celestial visibility is baked per source direction; switching it off retains the visibility bake."},
                {"moonlight", "Manual moonlight can refresh dependent bakes; the day/night cycle uses one fixed direction."},
                {"eclipse_presentation", "GPU COST: procedural corona and optical sky draws; profile changes refresh dependent lighting bakes."},
                {"eclipse_world_intensity", "BAKE COST: changing incident energy refreshes radiance-dependent lighting; the geometric visibility cache is reusable."},
                {"sun_cloud_shadows", "OPTIONAL GPU COST: two analytic cloud-density evaluations on direct-sun-visible surfaces and sprites; no rebake or extra texture binding."},
                {"decoration_shadows", "LOAD-TIME COST: changing this re-bakes lighting."},
                {"wounds", "VARIABLE COST: rises with wounded monsters in view."},
                {"gore_level", "BOUNDED COST: Horror adds material effects within the existing fragment and decal budgets. Advanced Gore is disabled at 200 kill-count monsters."},
                {"monster_skin_damage", "ONE-TIME GPU TEXTURE COST: caches recognized stock sprite damage tiers (bounded to 16 MiB)."},
                {"death_falls", "VARIABLE COST: rises with simultaneous visible deaths."},
                {"varied_deaths", "VARIABLE COST: rises during large fights."},
                {"hit_flinch", "LOW TYPICAL COST: rises with monsters reacting at once."},
                {"death_motion", "LOW TYPICAL COST: rises with simultaneous deaths."},
                {"embers", "BOUNDED COST: nearby particles only, capped at 384."},
                {"glow_edges", "GPU COST: additional wall shading near glowing liquids."},
                {"near_miss_sounds", "LOW TYPICAL COST: checks enemy bullet paths."},
            };
            for (const auto &cost : costs)
                if (!strcmp(key, cost.key))
                    return cost.note;
            return nullptr;
        }
        Option check(const char *key, const char *title, int *flag, const char *tip, OptionCondition enabled = nullptr)
        {
            Option option{};
            option.kind = OptionKind::Check;
            option.key = key;
            option.title = title;
            option.cost = effectCost(key);
            option.tip = tip;
            option.flag = flag;
            option.enabled = enabled;
            return option;
        }
        Option choice(const char *key, const char *title, int *flag, std::vector<const char *> items, std::vector<int> values, const char *tip,
                      OptionCondition enabled = nullptr)
        {
            Option option{};
            option.kind = OptionKind::Choice;
            option.key = key;
            option.title = title;
            option.cost = effectCost(key);
            option.tip = tip;
            option.flag = flag;
            option.items = items;
            option.values = values;
            option.enabled = enabled;
            return option;
        }
        Option slider(const char *key, const char *title, float *number, double low, double high, double step, const char *tip,
                      OptionCondition enabled = nullptr, std::vector<const char *> labels = {})
        {
            Option option{};
            option.kind = OptionKind::Slider;
            option.key = key;
            option.title = title;
            option.cost = effectCost(key);
            option.tip = tip;
            option.number = number;
            option.low = low;
            option.high = high;
            option.step = step;
            option.enabled = enabled;
            option.items = labels;
            return option;
        }
        bool canUseFootprints(const Settings &s) { return s.accelerated && Game_HasEffect(GAME_EFFECT_ENVIRONMENTAL_FOOTPRINTS); }
        bool hasFootprints(const Settings &s) { return s.environmentalFootprints && canUseFootprints(s); }
        bool hasGlass(const Settings &) { return Game_HasEffect(GAME_EFFECT_WINDOW_GLASS) != 0; }
        bool hasFlashlight(const Settings &) { return Game_HasEffect(GAME_EFFECT_FLASHLIGHT) != 0; }
        bool hasFalloff(const Settings &) { return Game_HasEffect(GAME_EFFECT_NATURAL_FALLOFF) != 0; }
        bool hasFreeAim(const Settings &s) { return s.look && Game_HasEffect(GAME_EFFECT_FREE_AIM) != 0; }
        bool hasAuthored(const Settings &) { return Game_HasEffect(GAME_EFFECT_AUTHORED_EPISODES) != 0; }
    }

    void fitGame(Settings &s)
    {
        if (!Game_HasEffect(GAME_EFFECT_WINDOW_GLASS))
            s.windowGlass = 0;
        if (!Game_HasEffect(GAME_EFFECT_SHOOTABLE_LIGHTS))
            s.shootableLights = 0;
        if (!Game_HasEffect(GAME_EFFECT_NATURAL_FALLOFF))
            s.naturalFalloff = 0;
    }

    std::vector<OptionTab> optionTabs(Settings &s)
    {
        const auto accelerated = [](const Settings &d)
        { return d.accelerated != 0; };
        Option exportTrace{};
        exportTrace.kind = OptionKind::Action;
        exportTrace.key = "performance_trace_export";
        exportTrace.title = "Export Performance Report";
        exportTrace.action = exportPerformanceReport;
        exportTrace.tip = "Queue a local report of retained incidents and recent frames using the applied settings.";
        exportTrace.enabled = accelerated;
        Option openTrace{};
        openTrace.kind = OptionKind::Action;
        openTrace.key = "performance_trace_open";
        openTrace.title = "Open Diagnostics Folder";
        openTrace.action = openPerformanceFolder;
        openTrace.tip = "Open the local Diagnostics/Performance directory.";
        std::vector<OptionTab> tabs = {
            {"Display", {{"Renderer", {check("fullscreen", "Fullscreen (F11)", &s.fullscreen, "Use the entire display. F11 also toggles fullscreen during play."), choice("accelerated", "Renderer", &s.accelerated, {"Accelerated 3D", "Classic software"}, {1, 0}, "The 3D renderer draws the world at your window's pixel resolution; classic is the original 320x200 view."), choice("scale", "Resolution", &s.scale, {"Native (100%)", "75%", "50%"}, {100, 75, 50}, "Lower resolutions lighten the GPU workload."), slider("msaa", "Anti-aliasing (MSAA)", &s.msaa, 0, std::max(1.0, std::log2((double)gpuMaxSamples())), 1, "Smooths the stair-steps along the edges of walls, floors and ledges. Texels, sprites and bars stay crisp. "
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   "Each step costs more GPU time.",
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 [](const Settings &)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 { return gpuMaxSamples() > 1; }, {"Off", "2x", "4x", "8x"}),
                                       slider("fov", "Field of view", &s.fov, 60, 120, 5, "Measured against the classic 4:3 view."), check("widescreen", "Widescreen", &s.widescreen, "Show more world at the sides rather than stretching it.")}},
                         {"View", {choice("hud_style", "HUD style", &s.hudStyle, {"Classic", "Unified"}, {0, 1}, "Unified live instruments. Enabling the immersive visor uses this same layout inside the helmet; Classic without visor restores the original status bar.", [](const Settings &d)
                                          { return d.accelerated != 0; }),
                                   choice("hud_face", "Unified HUD face", &s.hudFace, {"Hidden", "Left"}, {0, 1}, "Doomguy's face keeps its live damage, firing and pickup expressions.", [](const Settings &d)
                                          { return d.accelerated && (d.hudStyle != 0 || d.immersiveVisor); }),
                                   slider("hud_background_opacity", "HUD background opacity", &s.hudBackgroundOpacity, 0, 100, 5, "Opacity of modern HUD panel and corner-stat backgrounds. 0% removes the dark boxes while keeping text and indicators visible.", [](const Settings &d)
                                          { return d.accelerated != 0; }),
                                   slider("hud_scale", "Legacy HUD size", &s.hudScale, 50, 100, 5, "Retained for old configuration files; the unified visor uses a fixed, aspect-aware instrument layout.", [](const Settings &d)
                                          { return false; }),
                                   choice("hud_layout", "Legacy HUD layout", &s.hudLayout, {"Bottom corners", "Bottom centered", "Top corners"}, {0, 1, 2}, "Retained for configuration compatibility. Unified instruments are edge-docked to the approved design.", [](const Settings &d)
                                          { return false; }),
                                   check("look", "Mouse look", &s.look, "Mouse look tilts the camera; combat keeps DOOM's automatic aiming."), check("invert_look", "Invert mouse look", &s.invertLook, "Moving the mouse forward tilts the view down, like a flight stick.", [](const Settings &d)
                                                                                                                                                     { return d.look != 0; }),
                                   check("classic_aim", "Classic aim", &s.classicAim, "Bullets aim themselves at a monster in front of you, as in DOOM, and hit it in the middle; with none in front "
                                                                                      "they follow the view. Off: they go exactly where you look, so you can miss, and where you hit is where the "
                                                                                      "wound and the fall come from. Rockets, plasma and the BFG aim as in DOOM either way.",
                                         hasFreeAim),
                                   check("crosshair", "Crosshair", &s.crosshair, "A small crosshair in the middle of the view."), check("key_pickup_hands", "Key pickup hands", &s.keyPickupHands, "Quickly lower your weapon and show the collected keycard or skull. Firing cancels the animation.", [](const Settings &d)
                                                                                                                                        { return d.accelerated != 0; }),
                                   choice("helmet_face", "Doomguy portrait", &s.helmetFace, {"Original", "Silver helmet", "Tan helmet", "Silver helmet 2.0", "Tan helmet 2.0"}, {0, 3, 4, 1, 2}, "Optional Boxart Doomguy helmets. Silver/Tan use the original artwork; 2.0 has the revised visor and faceplate. Works with classic and modern HUDs; keeps all 42 face states, including damage, turns, god mode and death."), check("combat_notices", "Combat achievements", &s.combatNotices, "Show close calls, multi-kills, barrel chains, fist kills and perfect clears. Boss, pickup and secret messages stay enabled."), check("fps", "Show FPS and frame time", &s.fps, "Fullscreen counter: FPS, average frame time and the slowest frame in the last second. FPS also appears in the window title.")}},
                         {"Saving", {check("quick_confirm", "Confirm quicksave and quickload", &s.quickConfirm, "Ask before a quicksave overwrites its slot or a quickload replaces the game in progress. Off: the keys act at once.")}},
                         {"Retro look", {check("ps2_style", "PS2-style filter", &s.ps2Style, "Chunkier surface textures, stepped shading and a subtle warm color finish. Keeps geometry, collision, HUD and menus unchanged. Off restores your normal rendering settings.", [](const Settings &d)
                                               { return d.accelerated != 0; }),
                                         check("retro", "Retro scanlines", &s.retro, "Dark lines between the rows of the picture, like an old CRT monitor."), check("palette", "Doom palette colors", &s.palette, "Quantize the final lighting and fog to the current WAD palette.")}},
                         {"Terror Immersion", {choice("chromatic_aberration", "Chromatic aberration", &s.chromaticAberration, {"Off", "Cinematic", "Terror", "Hybrid"}, {0, 1, 2, 3}, "Color separation across an adjustable area. Cinematic is constant. Terror reacts to damage and low health. Hybrid combines both.", [](const Settings &d)
                                                      { return d.accelerated != 0; }),
                                               slider("chromatic_aberration_intensity", "Aberration intensity", &s.chromaticAberrationIntensity, 0, 100, 5, "Controls the amount of color separation.", [](const Settings &d)
                                                      { return d.accelerated && d.chromaticAberration != doom_terror::Off; }),
                                               slider("chromatic_aberration_coverage", "Aberration coverage", &s.chromaticAberrationCoverage, 0, 100, 5, "Controls how far color separation extends toward the center. 0% affects the outer perimeter. 100% covers the full world view.", [](const Settings &d)
                                                      { return d.accelerated && d.chromaticAberration != doom_terror::Off; }),
                                               check("chromatic_damage_response", "Damage response", &s.chromaticDamageResponse, "Temporarily intensifies color separation after losing health.", [](const Settings &d)
                                                     { return d.accelerated && doom_terror::dynamicMode(d.chromaticAberration); }),
                                               check("chromatic_low_health", "Low-health distortion", &s.chromaticLowHealth, "Gradually increases color separation as health decreases.", [](const Settings &d)
                                                     { return d.accelerated && doom_terror::dynamicMode(d.chromaticAberration); }),
                                               check("chromatic_terror_pulse", "Terror pulsation", &s.chromaticTerrorPulse, "Gently varies color separation during low health and after recent damage.", [](const Settings &d)
                                                     { return d.accelerated && doom_terror::dynamicMode(d.chromaticAberration); })}}}},
            {"Gameplay", {{"Automap / Gameplay", {check("enhanced_automap", "Enhanced Automap", &s.enhancedAutomap, "Color mapped key doors, mark discovered secret boundaries, and show active key pickups after collecting the Computer Area Map.")}}, {"Monster performance (experimental)", {check("monster_hibernation", "Idle monster hibernation", &s.monsterHibernation, "Reuse unchanged negative idle searches while keeping full physics, collision and state timing. Classic geometry only; disabled in digging/solid modes, patched gameplay, respawn, demos, multiplayer and Arcade."), check("swarm_debug", "Swarm diagnostics", &s.swarmDebug, "Print an aggregate monster summary once per second: dormant, awake, reused idle searches, sound wakes and spawns.")}}, {"Performance tracer", {check("performance_trace", "Enable Performance Tracer", &s.performanceTrace, "Record frame pacing, location and full engine stage timings during accelerated gameplay. Changes apply when the panel closes.", accelerated), choice("performance_trace_target", "Target FPS", &s.performanceTraceTarget, {"30", "60", "90", "120", "144", "240"}, {30, 60, 90, 120, 144, 240}, "Frame budget to compare against.", accelerated), choice("performance_trace_mode", "Detection", &s.performanceTraceMode, {"Sustained slowdown", "Frame spikes", "Both"}, {0, 1, 2}, "Which frame-time incidents to capture.", accelerated), choice("performance_trace_duration", "Minimum slowdown duration", &s.performanceTraceDuration, {"250 ms", "500 ms", "1000 ms"}, {250, 500, 1000}, "Time below the sustained slowdown threshold.", accelerated), choice("performance_trace_detail", "Capture detail", &s.performanceTraceDetail, {"Basic", "Detailed"}, {0, 1}, "Basic records main engine phases, simulation tics, audio waits, visibility and light-mask totals. Detailed adds AI, collision, solid queries, environmental subphases and incident lighting/material evidence. GPU execution timing is unavailable.", accelerated), check("performance_trace_auto_export", "Automatic export", &s.performanceTraceAutoExport, "Queue completed incidents for local export in the background.", accelerated), exportTrace, openTrace}}, {"Save recovery", {check("map_autosave", "Auto-save on map entry", &s.mapAutosave, "Create a dedicated checkpoint when starting a new game or entering the next map. Press Use after death to restore the latest save on this map. Never overwrites manual slots; single player only."), check("death_load_last_save", "Load last save on death", &s.deathLoadLastSave, "After dying, press Use to load the last save successfully written or loaded this session. If no usable save is available, restart the map normally. Single player only; disabled in demos and Arcade.")}}, {"Balance", {choice("monster_weapon_drops", "Monster Weapon Drops", &s.monsterWeaponDrops, {"Classic", "Ammo Instead", "Scarce Ammo"}, {MONSTER_DROPS_CLASSIC, MONSTER_DROPS_AMMO, MONSTER_DROPS_SCARCE}, "Controls future Shotgun Guy and Chaingunner drops. Classic keeps their weapons. Ammo Instead drops ammo and Scarce Ammo drops less. Map pickups stay available. Strict modes can make some PWADs much harder. Single player only. Demos and Arcade use Classic."), choice("medikit_overflow", "Medical Supply Recovery", &s.healthRecovery, {"Classic", "Medikits only", "Medikits and Stimpacks"}, {0, 1, 2}, "Preserve unused healing as a small recovery pack. No extra healing is created. Single player only; disabled in multiplayer, demos and Arcade.", [](const Settings &)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  { return P_HealthRecoveryAllowed() != 0; })}},
                          {"Combat and arenas", {check("boost_chaingun", "Enhanced chaingun", &s.boostChaingun, "50% faster chaingun fire. Backpack bullet capacity increases from 400 to 600; without a backpack it stays 200. Bullets are shared with the pistol. Turning off restores the normal cap and clips excess bullets. Works with classic and Fluid weapons; disabled in Arcade, demos and multiplayer."), check("monster_recovery", "Stuck monster recovery", &s.monsterRecovery, "Helps monsters after repeated failed movement. Tries small escape steps first. Trapped lockdown enemies can teleport to safe explored ground; ordinary monsters require invalid footing and a nearby visible safe spot. Disabled in Arcade, demos and multiplayer."), check("key_arena", "Key pickup lockdown arenas", &s.keyArena, "Picking up a new card or skull triggers three ammo-scaled waves totaling 7-25 monsters on explored ground. Announcement finishes before spawning. Maximum two of each heavy type and one of each boss per encounter. Red barrier releases after wave three. After two minutes the lockdown ends automatically and remaining encounter monsters are removed. Single player only; disabled in Arcade and demos."), choice("arena_radius", "Arena radius", &s.arenaRadius, {"Compact", "Standard", "Large"}, {384, 512, 768}, "Radius in map units: 576 / 768 / 1152. Used for the next lockdown.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            { return d.keyArena != 0; })}}}},
            {"Environment", {{"Effect controls", {check("environment_effects", "Environmental reactions", &s.environmentEffects, "Master switch for pressure dust, settling dust, debris splashes and electrical sputtering. Collapse gameplay has separate controls under Destruction."), choice("environment_budget", "Particle budget", &s.effectBudget, {"Low", "Balanced", "High"}, {64, 128, 256}, "Maximum active environmental dust particles. Existing weapon and liquid effects retain their own caps.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                  { return d.environmentEffects != 0; })}},
                             {"Blasts and rubble", {check("rocket_chunks", "Rocket voxel chunks", &s.rocketChunks, "Rocket impacts throw up to six wall-colored tumbling chunks. Cosmetic, with a shared cap of 48 pieces."), check("pressure_waves", "Blast pressure waves", &s.pressureWaves, "Blasts push loose debris and throw out a ground dust wave. Cosmetic: does not push actors.", [](const Settings &d)
                                                                                                                                                                                                                                    { return d.environmentEffects != 0; }),
                                                    check("settling_dust", "Destruction dust and settling", &s.settlingDust, "Short dust clouds settle into fading specks near damaged surfaces.", [](const Settings &d)
                                                          { return d.environmentEffects != 0; }),
                                                    check("debris_liquids", "Debris liquid reactions", &s.debrisLiquids, "Falling rubble makes small liquid-colored splashes. Heavy pieces sink; light flecks linger on the surface.", [](const Settings &d)
                                                          { return d.environmentEffects && d.splashes; })}},
                             {"Wind and airborne dust", {check("outdoor_wind", "Outdoor wind dust", &s.outdoorWind, "Sparse dust gusts and tiny ground debris under open sky. Sheltered rooms stay clear; rain reduces dust."), slider("outdoor_wind_density", "Wind dust density", &s.outdoorWindDensity, 0.25, 2, 0.25, "Amount of windblown dust. Particle count stays capped.", [](const Settings &d)
                                                                                                                                                                                                                                       { return d.outdoorWind != 0; })}},
                             {"Leaks and machinery", {check("electrical_damage", "Damaged machinery sputtering", &s.electricalDamage, "Broken powered panels and lights briefly sputter with sparks and local flashes. Requires Shootable lights and emissive lighting.", [](const Settings &d)
                                                            { return d.environmentEffects && d.shootableLights && d.emissive; })}}}},
            {"Effects", {{"Monster Effects", {check("revenant_soul_release", "Revenant Soul Release", &s.revenantSoulRelease, "A faint soul struggles free when a Revenant dies. Requires the accelerated 3D renderer.", [](const Settings &d)
                                                    { return d.accelerated != 0; }),
                                              check("fireball_wall_melt", "Thermal Wall Impacts", &s.fireballWallMelt, "Imp, Mancubus and Hellfire impacts leave superheated molten wall marks with glowing centers, downward drips and cooling scorch marks. Cosmetic only.", [](const Settings &d)
                                                    { return d.accelerated != 0; }),
                                              slider("fireball_wall_melt_intensity", "Thermal intensity", &s.fireballWallMeltIntensity, 0, 100, 5, "Controls molten glow, impact size and the intensity of wall drips.", [](const Settings &d)
                                                     { return d.accelerated && d.fireballWallMelt; })}},
                         {"Destruction and doors", {check("breakable_walls", "Breakable surfaces (experimental)", &s.breakableWalls, solidMapText("Rocket and barrel blasts excavate shared wall, floor and ceiling geometry. Off prevents new damage; existing passages remain until restarting the level. New solid-map saves retain damage.", "Rocket impacts excavate walls, floors and ceilings. Wall depth stops before the next map boundary. Off restores original surfaces and collision; existing damage returns when enabled.")), choice("wall_damage", "Wall damage", &s.wallDamage, {"100%", "150%", "200%", "250%", "300%", "350%", "400%", "450%", "500%"}, {100, 150, 200, 250, 300, 350, 400, 450, 500}, solidMapText("Strength of new excavation: 100% is normal; 500% digs up to five times deeper per impact. Does not change damage to actors.", "Excavation strength per hit against walls and doors. 100% is normal; 500% adds five times as much damage per hit, so breaches take fewer shots. Applies to new damage only. Monster damage and floor/ceiling craters are unchanged."), [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    { return d.breakableWalls != 0; }),
                                                    check("through_walls", "Through-wall breaches (experimental)", &s.throughWalls, solidMapText("Allows new impacts to open passages through walls. Off limits future cuts to retain backing before the next room; existing breaches remain. Can bypass level progression.", "Repeated rocket hits can breach walls up to 256 map units thick into another room. Requires Breakable surfaces. Outside-map walls stay sealed. Off restores the backing; damage is retained.")), check("player_surface_damage", "Player weapon surface damage", &s.playerSurfaceDamage, solidMapText("Player bullets and non-rocket projectiles make small chips in solid surfaces. Requires Breakable surfaces. Rockets remain controlled by Breakable surfaces. Actor damage is unchanged.", "Bullets and shotgun pellets gradually chip surfaces; plasma makes shallow craters and a direct BFG projectile hit digs harder than a rocket. Requires Breakable surfaces. Rockets retain their existing damage. Actor damage is unchanged."), [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      { return d.breakableWalls != 0; }),
                                                    check("monster_surface_damage", "Monster projectile damage", &s.monsterSurfaceDamage, solidMapText("Non-rocket monster projectiles make small chips in walls, floors and ceilings on direct hits. Requires Breakable surfaces. Does not change damage to actors.", "Monster fireballs, revenant missiles and arachnotron plasma chip walls, floors and ceilings at one eighth of rocket strength on direct hits. Requires Breakable surfaces. Does not change damage to actors or rocket explosions."), [](const Settings &d)
                                                          { return d.breakableWalls != 0; }),
                                                    check("deeper_digging", "Deeper digging (up to 4096 units)", &s.deeperDig, solidMapText("Increases the maximum depth of new excavation from 256 to 4096 map units. New tunnels remain enclosed by solid material. Existing cuts are retained when disabled.", "Extends wall/door breaches to 4096 units and enclosed floor/ceiling digging to 256 units. Requires Through-wall breaches or Breachable doors plus Breakable surfaces. Only connects to a valid room; outside-map walls stay sealed. Off restores standard limits without erasing damage."), [](const Settings &d)
                                                          { return d.breakableWalls && (d.throughWalls || d.breachDoors); }),
                                                    check("door_blowout", "Third-rocket door blowout", &s.doorBlowout, "Optional extra behaviour: three direct player rocket hits blow out a supported door permanently. Textured panels fly out, leaving torn frame edges. Off preserves normal destruction. Standard manual, key and switch doors are supported, including small and exit-marked doors. Unknown scripted actions are excluded. Existing blowouts remain when disabled.", [](const Settings &d)
                                                          { return d.breakableWalls != 0; }),
                                                    check("key_door_shield", "Key-locked door shields", &s.keyDoorShield, "Protect key-locked doors and their surrounding 128-unit frame area from destruction with a red glass shield. Existing damage is not repaired.", [](const Settings &d)
                                                          { return d.breakableWalls != 0; }),
                                                    check("switch_door_shield", "Switch-operated door shields", &s.switchDoorShield, "Protect switch and trigger doors and their surrounding 128-unit frame area from destruction with a red glass shield. Locked switch doors use the key shield setting.", [](const Settings &d)
                                                          { return d.breakableWalls != 0; }),
                                                    check("breach_doors", "Breachable doors (can break maps)", &s.breachDoors, "WARNING: Allows blasting through doors, including locked doors. Can bypass keys, switches and progression and break map scripts. Off by default. Requires Breakable surfaces. Holes move with the door. Independent of Through-wall breaches.", [](const Settings &d)
                                                          { return d.breakableWalls != 0; }),
                                                    check("door_sparks", "Opening door sparks", &s.doorSparks, "Small sparks along the side tracks while a nearby door opens. Cosmetic only.", [](const Settings &d)
                                                          { return d.breakableWalls != 0; })}},
                         {"Collapse gameplay", {check("chain_collapses", "Local chain collapses", &s.chainCollapses, "Unsupported fragments near new damage fall away. Falling fragments can chip another surface below. Limited to two generations; saved geometry and collision stay together. Requires Breakable surfaces and solid-map mode.", [](const Settings &d)
                                                      { return d.breakableWalls != 0; }),
                                                check("hanging_fragments", "Delay before fragments fall", &s.hangingFragments, "Unsupported geometry briefly hangs before collapsing. Off makes it fall immediately. Requires Local chain collapses.", [](const Settings &d)
                                                      { return d.breakableWalls && d.chainCollapses; }),
                                                choice("collapse_size", "Largest detached fragment", &s.collapseSize, {"Small", "Medium", "Large"}, {4, 12, 24}, "Maximum connected field nodes in a removable fragment. Larger pieces cost more to check. Anchored structures remain intact.", [](const Settings &d)
                                                       { return d.breakableWalls && d.chainCollapses; })}},
                         {"Combat", {check("corrosive_barrels", "Corrosive Barrels", &s.corrosiveBarrels, "Damaged barrels seep green acid; ruptures splash nearby actors and leave persistent corrosive pools. Monsters and players take 5 HP every 17 tics, with two seconds of residual exposure; Radiation Suits protect the player. Single-player only; disabled in multiplayer and demos. Acid decals require the accelerated 3D renderer. Off preserves classic barrel behavior."), check("acid_corpse_dissolution", "Acid Corpse Dissolution", &s.acidCorpseDissolution, "Selected acid deaths dissolve. With Environmental Corpse Reactions, monster corpses also dissolve on contact with acid."), check("acid_splatters", "Acid Splatters and Wall Runoff", &s.acidSplatters, "Acid spray sticks to walls and leaves cosmetic floor splatters. Does not increase acid damage.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   { return d.accelerated && d.corrosiveBarrels; }),
                                     check("acid_monster_coating", "Monster Acid Contamination", &s.acidMonsterCoating, "Exposed monsters receive temporary localized acid splashes and droplets. Cosmetic only.", [](const Settings &d)
                                           { return d.accelerated && d.corrosiveBarrels && d.acidSplatters; }),
                                     check("incendiary_barrels", "Incendiary Barrels", &s.incendiaryBarrels, "Burning barrels become destructible. Their explosions spill burning oil that hurts monsters and players until it burns out. Independent of Corrosive Barrels. Single-player only. Oil effects use the accelerated 3D renderer.", [](const Settings &)
                                           { return !netgame && !demoplayback && !demorecording; }),
                                     check("critical_parts", "Critical parts", &s.criticalParts, "Player bullets hit visible human enemy sprite pixels; headshots deal 2x damage. "
                                                                                                 "Zombiemen, shotgun guys, chaingunners and Wolfenstein SS only. "
                                                                                                 "Single-player sprites only; voxel models, multiplayer and demos keep normal hits. "
                                                                                                 "Use mouse look for precise aiming. Wound holes are controlled separately.",
                                           [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("enhanced_weak_points", "Enhanced Monster Weak Points", &s.enhancedWeakPoints, "Anatomical bullet weak points on other Doom monsters. Single-player sprites only; human headshots keep their separate switch.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("monster_weapon_vulnerabilities", "Monster Weapon Vulnerabilities", &s.weaponVulnerabilities, "Weapon and ammunition affinities for stock and WCF attacks, including voxel monsters. Anatomical effects require verified hit regions. Single-player only.", [](const Settings &)
                                           { return !netgame && !demoplayback && !demorecording; }),
                                     check("localized_injury_effects", "Localized Injury Effects", &s.localizedInjuries, "Temporary heavy head-hit aim disruption and mechanical rocket-leg immobilization. Requires the corresponding weak-point or weapon rule.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("elemental_damage_over_time", "Elemental Damage Over Time", &s.elementalDot, "Actual burns: Imp fire 15% / 6x3 HP; Mancubus fire 10% / 4x5 HP; player plasma 12% / 5x4 HP. One stream per sprite monster; separate from cosmetic FX. Single-player only.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("combat_event_messages", "Colored Combat Notifications", &s.combatMessages, "Red critical health alerts, yellow critical bleeding, and purple frenzy or eye injuries. Three short messages maximum.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("severe_critical_bloodspill", "Severe critical bloodspill", &s.severeBloodspill, "Selected monsters spill blood when damage leaves them alive at 25% health or less. Requires blood and blood spray, and fewer than 200 kill-count monsters.", [](const Settings &d)
                                           { return d.accelerated && d.blood && d.bloodSpray; }),
                                     check("elemental_combat_fx", "Elemental Combat FX", &s.elementalCombatFX, "Cosmetic Mancubus/Arch-vile ignition, plasma feedback and charred corpses. No burn damage. Single-player sprites only.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("advanced_monster_reactions", "Advanced Monster Reactions", &s.advancedMonsterReactions, "With Monster Bleeding: Mancubus stagger, wounded Baron aggression and Arch-vile health siphoning. Optional; single-player sprites only.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("eye_injuries", "Eye Injuries", &s.eyeInjuries, "15% per damaging eye-hit discharge: Cacodemons and Pain Elementals fire blindly until eating a corpse. Spider Mastermind rages for ten seconds, deals double player damage and takes at least double damage; existing larger bonuses do not stack. Requires Enhanced Monster Weak Points. Single-player sprites only.", [](const Settings &d)
                                           { return d.accelerated && d.enhancedWeakPoints; }),
                                     check("visible_eye_injuries", "Visible Eye Injuries", &s.visibleEyeInjuries, "Blinded Cacodemons and Pain Elementals display closed, bloodstained eyes. Their original eyes return when eyesight recovers. Cosmetic only.", [](const Settings &d)
                                           { return d.accelerated && d.enhancedWeakPoints && d.eyeInjuries; }),
                                     check("monster_bleeding", "Monster Bleeding", &s.monsterBleeding, "Player bullets and pellets: 30% bleeding chance on Imp, Hell Knight, Mancubus and Pinky; enabled criticals guarantee bleeding. Repeated discharges raise severity: 2/3/4 HP per second for 6/8/10 seconds. Walking remains 20% slower.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("monster_feeding", "Monster Feeding", &s.monsterFeeding, "Cacodemons/Pinkies below 30% health retreat to eat. Arch-viles below 50% hunt living biological prey. Feeding stops at 60%. Recovering health can trigger six seconds of rage and 25% more attack damage. Single-player sprites only.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("organic_decoration_feeding", "Feed on organic decorations", &s.organicDecorationFeeding, "Injured eligible Cacodemons and Pinkies may consume verified settled organic decoration remains. Uses existing recovery limits.", [](const Settings &d){return d.accelerated && d.reactiveDecorations && d.destructibleOrganicDecorations && d.monsterFeeding;}),
                                     check("kinetic_feedback", "Kinetic Combat Feedback", &s.kineticFeedback, "Cosmetic weapon kick and confirmed monster contact feedback. No damage, aim or simulation changes.", [](const Settings &d){return d.accelerated != 0;}),
                                     check("kinetic_camera", "Camera kickback", &s.kineticCamera, "Brief render-only upward kick when supported weapons fire.", [](const Settings &d){return d.accelerated && d.kineticFeedback;}),
                                     slider("kinetic_camera_strength", "Kickback intensity", &s.kineticCameraStrength, 0, 2, .05, "0 disables camera movement; maximum combined pitch is 3 degrees.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.kineticCamera;}),
                                     check("kinetic_shotgun", "Shotgun kickback", &s.kineticShotgun, "Short camera impulse.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.kineticCamera;}),
                                     check("kinetic_super_shotgun", "Super Shotgun kickback", &s.kineticSuperShotgun, "Heavier camera impulse.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.kineticCamera;}),
                                     check("kinetic_rocket", "Rocket Launcher kickback", &s.kineticRocket, "Camera impulse on launch.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.kineticCamera;}),
                                     check("kinetic_bfg", "BFG9000 kickback", &s.kineticBFG, "Camera impulse on discharge, not charging.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.kineticCamera;}),
                                     check("kinetic_body", "Enhanced monster hit response", &s.kineticBody, "Strengthens existing living hit flinches on confirmed local contacts; requires Hit flinches. Independent of gore.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.hitFlinch;}),
                                     slider("kinetic_body_strength", "Impact response intensity", &s.kineticBodyStrength, 0, 2, .05, "Controls the extra cosmetic compression and rebound.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.kineticBody && d.hitFlinch;}),
                                     check("kinetic_audio", "Material-aware hit sounds", &s.kineticAudio, "Spatial confirmed-contact sounds using three supplied organic samples. Bloodless targets retain native cues.", [](const Settings &d){return d.accelerated && d.kineticFeedback;}),
                                     slider("kinetic_volume", "Impact volume", &s.kineticVolume, 0, 1, .05, "Additional impact sound volume, multiplied by effects volume.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.kineticAudio;}),
                                     check("kinetic_punch", "Enhanced punch feedback", &s.kineticPunch, "Adds a restrained target-local contact sound to confirmed punches, preserving the original swing and punch sounds.", [](const Settings &d){return d.accelerated && d.kineticFeedback && d.kineticAudio;}),
                                     check("headshot_sound", "Headshot Sound", &s.headshotSound, "Short confirmation on a damaging anatomical headshot, once per discharge. Headshot Feedback Off also silences it.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("headshot_frenzy", "Headshot Frenzy", &s.headshotFrenzy, "Close super-shotgun head hits: 40% chance for surviving Mancubus, Hell Knight and Baron to attack nearby monsters for ten seconds. Requires Enhanced Monster Weak Points.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     check("monster_metal_sparks", "Monster Metal Sparks", &s.monsterMetalSparks, "Orange door-track sparks on confirmed Arachnotron and Spider Mastermind metal-leg impacts. Cosmetic only.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     choice("headshot_feedback", "Headshot Feedback", &s.headshotFeedback, {"Off", "HS Indicator", "Impact Effect", "Both"}, {0, 1, 2, 3}, "Blood-colored impact and/or amber HS text for confirmed damaging headshots. HS text works with the crosshair off. Off also suppresses headshot sound.", [](const Settings &d)
                                            { return d.accelerated != 0; }),
                                     check("material_rubble", "Match rubble to surface", &s.materialRubble, "Crater interiors, chips and dust inherit the nearby wall or floor color. Off restores grey stone."), check("gun_impacts", "Gun impacts", &s.gunImpacts, "Uzi animated sparks, voxel dust and impact puff from Stewie-Brian Arsenal. Disable to restore original bullet puffs. Blood and shootable lights have separate options."), check("blood", "Blood splats and pools", &s.blood, "Hitscan hits leave splats on floors and nearby walls; corpses grow a pool. Colors come from the WAD's blood sprite."), check("blood_bcont", "BCONT environmental blood splats", &s.bloodBcont, "Authored pixel masks on walls and floors; pools, footprints and acid keep original art.", [](const Settings &d){return d.accelerated&&d.blood;}), check("blood_spray", "Blood spray and trails", &s.bloodSpray, "Flying blood droplets, wound drips and smears. Cosmetic only."), check("blood_shine", "Wet blood shine", &s.bloodShine, "Fresh blood on the floor glints in a brighter palette red under dynamic lights, then dries matte.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 { return d.blood != 0; }),
                                     check("monster_skin_damage", "Monster skin damage", &s.monsterSkinDamage, "Purely cosmetic health-based scratches and blood on the body of stock Imps, Barons and Pinkies (Spectres and Lost Souls excluded). "
                                                                                                               "No impact tracking, no gameplay changes. Keeps heads untouched, excludes replacement sprites and voxel models. "
                                                                                                               "Independent of Wound holes and Monster Bleeding; Off by default.",
                                           [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     choice("gore_level", "Advanced Gore", &s.goreLevel, {"Classic", "Enhanced", "Horror"}, {0, 1, 2}, "Horror adds stronger cosmetic reactions and sticky fragments to Advanced Gore. Available below 200 map kill-count monsters.", [](const Settings &d)
                                            { return d.accelerated && d.blood; }),
                                     check("gore_heads", "Head destruction", &s.goreHeads, "Concentrated lethal head impacts remove the head from the corpse and scatter fragments. "
                                                                                           "Uses validated stock death artwork; other art falls back to an ordinary death.",
                                           [](const Settings &d)
                                           { return d.accelerated && d.blood && advancedGoreMode(d); }),
                                     check("gore_fragments", "Flying flesh fragments", &s.goreFragments, "Textured pieces follow the blast, scatter and settle briefly on dry floors. "
                                                                                                         "Cosmetic and limited in number.",
                                           [](const Settings &d)
                                           { return d.accelerated && d.blood && advancedGoreMode(d); }),
                                     check("gore_wall_blood", "Enhanced wall blood", &s.goreWallBlood, "Extra directional impact splashes, wall drips and floor stains, using the existing collision and decal budgets.", [](const Settings &d)
                                           { return d.accelerated && d.blood && advancedGoreMode(d); }),
                                     check("gore_body_damage", "Body destruction & viscera", &s.goreBodyDamage, "Adds living torso wounds at half health for Imps and Mancubi, plus major visceral bursts and skeletal effects.", [](const Settings &d)
                                           { return d.accelerated && d.blood && advancedGoreMode(d); }),
                                     check("gore_kinetic_impact", "Heavy impact reactions", &s.goreKineticImpact, "Stronger cosmetic monster recoil and body deformation.", [](const Settings &d)
                                           { return d.accelerated && d.blood && horrorGoreMode(d) && (d.hitFlinch || d.deathMotion); }),
                                     check("gore_sticky_fragments", "Sticky wall fragments", &s.goreStickyFragments, "Soft fragments temporarily cling to solid walls.", [](const Settings &d)
                                           { return d.accelerated && d.blood && horrorGoreMode(d) && d.goreFragments; }),
                                     check("gore_soft_deformation", "Soft fragment deformation", &s.goreSoftDeformation, "Soft fragments flatten and sag while attached.", [](const Settings &d)
                                           { return d.accelerated && d.blood && horrorGoreMode(d) && d.goreFragments; }),
                                     check("gore_wet_deposits", "Wet gore deposits", &s.goreWetDeposits, "Fresh thick wall deposits briefly catch the light before drying.", [](const Settings &d)
                                           { return d.accelerated && d.blood && horrorGoreMode(d) && d.goreWallBlood && d.bloodShine; }),
                                     check("gore_impact_audio", "Heavy impact sounds", &s.goreImpactAudio, "Adds positional feedback for strong shotgun hits using the procedural sound bank.", [](const Settings &d)
                                           { return horrorGoreMode(d) && d.blood; }),
                                     slider("gore_impact_strength", "Impact strength", &s.goreImpactStrength, .5, 1.5, .1, "Scales Horror cosmetic feedback.", [](const Settings &d)
                                            { return horrorGoreMode(d) && d.blood; }),
                                     check("gore_recognizable_gibs", "Recognizable giblets", &s.goreRecognizableGibs, "Use one featured sprite in compatible Horror fragment bursts.", [](const Settings &d)
                                           { return horrorGoreMode(d) && d.blood && d.goreFragments; }),
                                     check("gore_fatal_appearance", "Fatal corpse appearance", &s.goreFatalAppearance, "Deepens compatible verified Horror corpse artwork.", [](const Settings &d)
                                           { return horrorGoreMode(d) && d.blood && d.goreHeads; }),
                                     choice("wounds", "Wound presentation", &s.wounds, {"Off", "Classic", "Deep"}, {0, 1, 2}, "Classic leaves transparent wound openings. Deep paints shaded, opaque recesses. "
                                                                                                                              "Both follow the monster's animation and are cosmetic."),
                                     check("varied_deaths", "Varied deaths", &s.deathDirector, "No two monsters die alike: the death frames keep their order but take new timing each kill (a snap, a "
                                                                                               "hesitation then a drop, a slump), monsters dropped by one blast differ on purpose, and the body settles "
                                                                                               "as it lands. Now and then a hit off the middle turns it, or a hard push steps it back. Drawing only."),
                                     choice("death_falls", "Procedural falls", &s.deathFalls, {"Off", "By the hit", "Legs swept", "Chest blast", "Head shot"}, {0, 1, 2, 3, 4}, "Monsters standing on two legs fall a way their drawings never show, on joints placed by hand or found in their "
                                                                                                                                                                                "own art. A weak or low hit buckles the knee on its side and the body goes over, toward its weapon or away; a "
                                                                                                                                                                                "hard hit snaps the shoulders back and knocks the body down, sooner and farther the harder the hit; a killing "
                                                                                                                                                                                "shot through the head cuts the strings and the body crumples. Drawing only: damage is the game's own. The "
                                                                                                                                                                                "fixed choices are for judging each one.",
                                            [](const Settings &d)
                                            { return d.deathDirector != 0; }),
                                     check("ragdoll_deaths", "Ragdoll deaths", &s.deathRagdoll, "Use the rigged sprite physics for supported monsters.", [](const Settings &d)
                                           { return d.accelerated != 0; }),
                                     choice("fatal_headshot_effects", "Fatal Headshot Effects", &s.fatalHeadshotEffects, {"Off", "Natural", "Horror"}, {0, 1, 2}, "Confirmed lethal headshots use a head-first collapse on supported ragdolls. With Blood and Blood spray enabled, droplets follow the head and may leave temporary ceiling drips.", ragdollDeathsEnabled), check("ragdoll_flying", "Flying ragdolls", &s.deathBlast, "Allow the existing blast throws and wall rebounds for ragdoll deaths.", ragdollDeathsEnabled), choice("physical_bodies", "Physical Bodies", &s.physicalBodies, {"Legacy", "Natural", "Cinematic"}, {0, 1, 2}, "Improves cosmetic ragdoll contacts and generated sprites. Requires ragdoll deaths.", ragdollDeathsEnabled), check("physical_body_contacts", "Environmental body contacts", &s.physicalBodyContacts, "Damps sideways pelvic motion after a supported torso wall impact.", physicalBodiesEnabled), check("physical_body_stable_cards", "Stable ragdoll sprites", &s.physicalBodyStableCards, "Stabilizes pixel alignment and limits sprite reconstruction per game tic.", physicalBodiesEnabled), check("environmental_corpse_reactions", "Environmental Corpse Reactions", &s.environmentalCorpseReactions, "Acid and lava consume dead bodies on physical contact. Accelerated single-player visuals."), check("lava_corpse_combustion", "Lava corpse combustion", &s.lavaCorpseCombustion, "Lava chars and consumes corpses touching its surface.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     { return d.accelerated && d.environmentalCorpseReactions; }),
                                     check("hazardous_surface_blood_suppression", "Suppress blood on hazardous liquids", &s.hazardousSurfaceBloodSuppression, "Stops corpse bleeding and floor blood on acid and lava.", [](const Settings &d)
                                           { return d.accelerated && d.environmentalCorpseReactions; }),
                                     check("environmental_giblet_reactions", "Environmental giblet reactions", &s.environmentalGibletReactions, "Physical fragments dissolve or burn on hazardous liquid contact.", [](const Settings &d)
                                           { return d.accelerated && d.environmentalCorpseReactions; }),
                                     choice("environmental_corpse_reaction_speed", "Reaction speed", &s.environmentalCorpseReactionSpeed, {"Slow", "Normal", "Fast"}, {0, 1, 2}, "Rate of cosmetic liquid consumption.", [](const Settings &d)
                                            { return d.accelerated && d.environmentalCorpseReactions; }),
                                     check("death_face_viewer", "Dying turn to face you", &s.deathFaceViewer, "A monster killed facing away turns toward you before its death frames, which are drawn facing the viewer, "
                                                                                                              "instead of snapping round.",
                                           [](const Settings &d)
                                           { return d.deathDirector != 0; }),
                                     check("death_motion", "Death reactions", &s.deathMotion, "Dying monsters jolt with the killing blow: thrown back by high hits, legs knocked out by low ones, crumpling "
                                                                                              "under the chainsaw, hopping when gibbed, swaying as fliers fall. Drawn in whole-pixel rows over the game's own "
                                                                                              "death frames, and gone by the corpse frame."),
                                     check("hit_flinch", "Hit flinches", &s.hitFlinch, "Monsters lean with the push of every hit and spring back. Drawing only: the game sees no difference."), slider("body_motion_strength", "Reaction strength", &s.bodyMotionStrength, 0.5, 3, 0.25, "How far death reactions and hit flinches throw, bend and buckle the body.", [](const Settings &d)
                                                                                                                                                                                                       { return d.deathMotion != 0 || d.hitFlinch != 0; }),
                                     check("soft_effects", "Soft effect sprites", &s.softSprites, "Explosions, puffs and teleport fog stop slicing into walls and dissolve on a dither at floors."), check("shootable_lights", "Shootable lights", &s.shootableLights, "Computer panels and tech walls throw blue sparks when shot. A shot or fireball into the glowing part "
                                                                                                                                                                                                                                                                       "of a lamp or screen breaks its whole fixture, and rockets and barrels break those around them: they sputter out "
                                                                                                                                                                                                                                                                       "and go dark, and the room darkens with them a moment later. Render-only: monsters see as before, and the lights "
                                                                                                                                                                                                                                                                       "are back after a reload.",
                                                                                                                                                                                                           [](const Settings &d)
                                                                                                                                                                                                           { return d.emissive != 0; }),
                                     check("kill_shots_carry", "Kill shots carry on", &s.killShotsCarry, "A bullet or pellet that kills what it hits carries on past the body, so a fight can shoot out the lamps and "
                                                                                                         "screens behind the monsters. Only for sparks and lights, never damage: the game sees the shot stop as always.",
                                           [](const Settings &d)
                                           { return d.emissive != 0 && d.shootableLights != 0; })}}}},
            {"Textures", {{"Filtering", {choice("filter", "Walls and floors", &s.filter, {"Crisp pixels", "Smooth (bilinear)", "Sharp bilinear"}, {0, 1, 2}, "Sharp bilinear keeps every texel flat and crisp and only softens the step between texels, "
                                                                                                                                                             "by about a screen pixel plus the edge softness below."),
                                         slider("sharp_softness", "Edge softness", &s.sharpSoftness, 0, 1, 0.05, "With sharp bilinear walls and floors: how far texel edges blend, in texels. Left keeps only a one-pixel edge; right approaches bilinear.", [](const Settings &d)
                                                { return d.filter == 2; }),
                                         check("palette_mipmaps", "Palette mipmaps", &s.paletteMips, "With smooth or sharp walls and floors: far and grazing surfaces read smaller versions snapped to the WAD palette, "
                                                                                                     "as software Quake did, instead of shimmering. Crisp pixels stay vanilla.",
                                               [](const Settings &d)
                                               { return d.filter != 0; }),
                                         choice("sprite_filter", "Sprites", &s.spriteFilter, {"Crisp pixels", "Soft (bilinear)"}, {0, 1}, "Crisp keeps the artwork's pixels square; soft blends them smoothly.")}},
                          {"Surface detail", {check("surface_detail", "Bump detail and metal gloss", &s.detail, "Bump detail and metal gloss derived from the WAD artwork; affects dynamic lights, and static ones with bake-only lights."), check("varied_highlights", "Varied highlights", &s.variedHighlights, "Gloss highlights are tight and bright where the artwork runs smooth and broad and dim where it is busy, "
                                                                                                                                                                                                                                                                                                                  "with slime and blue panels sharper than worn grey metal.",
                                                                                                                                                                                                                                                   [](const Settings &d)
                                                                                                                                                                                                                                                   { return d.detail != 0; }),
                                              check("uneven_tiles", "Uneven floor tiles", &s.unevenTiles, "Tiles, plates and stones painted into floors each lie a little crooked, as if laid by hand: "
                                                                                                          "lights catch some and miss others, and a thin lip lights up or falls into shadow where neighbors meet. Found from the artwork's seams at load.",
                                                    [](const Settings &d)
                                                    { return d.detail != 0; }),
                                              check("uneven_walls", "Uneven wall and ceiling tiles", &s.unevenWalls, "The same for the plates, panels and bricks painted into walls and ceilings; walls split only into straight rows and joints.", [](const Settings &d)
                                                    { return d.detail != 0; }),
                                              check("weapon_lighting", "Relit weapon", &s.weaponLighting, "The sheen and light painted into the weapon artwork are taken out, and the lights around you relight it: "
                                                                                                          "their color, darker rounded edges, glowing rims against lights behind it, and highlights that slide over "
                                                                                                          "the metal as you look around and the weapon bobs."),
                                              check("window_glass", "Window glass", &s.windowGlass, "Windows found in the map's geometry get a pane of glass: grimy at the edges, streaked with highlights that "
                                                                                                    "slide as you move, reflecting the sky from outside. The first shot, projectile or blast through it shatters "
                                                                                                    "it into large, reflective shards that tumble and bounce; shots and sight pass exactly as in vanilla.",
                                                    hasGlass),
                                              check("progressive_glass", "Progressive glass damage", &s.progressiveGlass, "Weapon-aware progressive damage. Off breaks glass immediately."), choice("glass_quality", "Glass fragment quality", &s.glassQuality, {"Low", "Medium", "High", "Ultra"}, {0,1,2,3}, "Controls visual fragment budgets only."), check("glass_thermal", "Thermal glass perforation", &s.glassThermal, "Plasma melts local holes instead of immediately shattering glass."), check("glass_persistence", "Save glass damage", &s.glassPersistence, "Keep permanent glass damage in native saves."), check("glass_acoustics", "Progressive glass acoustics", &s.glassAcoustics, "Damaged panes transmit more sound."), check("glass_reflections", "Glass reflections", &s.glassReflections, "Enables cached nearby window probes and the live mirror. Off keeps glass transparency and simple sky/room reflections, without probe captures. The window filling most of the view mirrors the room in front of it, monsters and shots "
                                                                                                                                                                                                                                                                                "included, drawn a second time like the liquid reflections and at their resolution. Costs about as much as they do.",
                                                                                                                                                                                                                 [](const Settings &d)
                                                                                                                                                                                                                 { return d.windowGlass != 0; })}},
                          {"Selected Texture Immersion", {check("living_surfaces", "Selected Texture Immersion", &s.livingSurfaces, "Animates selected organic walls, teleports, fire, switches, and Doom II skies. Default off."), choice("living_intensity", "Intensity", &s.livingIntensity, {"Low", "Medium", "High"}, {1, 2, 3}, "Adjusts the strength of all enabled immersion effects.", [](const Settings &d)
                                                                                                                                                                                                                                           { return d.livingSurfaces != 0; }),
                                                          check("living_morph", "Morph", &s.livingMorph, "Moves selected artwork and sky layers with the chosen texture filter.", [](const Settings &d)
                                                                { return d.livingSurfaces != 0; }),
                                                          check("living_pulse", "Organic pulse", &s.livingPulse, "Adds breathing, blinking, surging energy, and flickering light.", [](const Settings &d)
                                                                { return d.livingSurfaces != 0; }),
                                                          check("living_wetness", "Wetness", &s.livingWetness, "Adds surface blood runoff and wet highlights to selected flesh and torn skin.", [](const Settings &d)
                                                                { return d.livingSurfaces != 0; }),
                                                          check("texture_wall_blood", "Environmental Wall Blood", &s.textureWallBlood, "Nearby pinned bodies slowly drip blood when Blood is enabled.", [](const Settings &d)
                                                                { return d.livingSurfaces != 0; }),
                                                          check("texture_wall_ambience", "Wall Corpse Ambience", &s.textureWallAmbience, "Adds flies, spiders and maggots to selected hanging-body walls.", [](const Settings &d)
                                                                { return d.livingSurfaces != 0; }),
                                                          check("texture_skull_eyes", "Glowing Skull Eyes", &s.textureSkullEyes, "Adds tiny red emissive dots to selected skull sockets.", [](const Settings &d)
                                                                { return d.livingSurfaces != 0; }),
                                                          check("texture_reactive_eyes", "Reactive Demon Eyes", &s.textureReactiveEyes, "Selected demon faces open their eyes as the player approaches.", [](const Settings &d)
                                                                { return d.livingSurfaces != 0; }),
                                                          check("texture_chained_baron", "Chained Baron", &s.textureChainedBaron, "The restrained Baron in selected hell walls reacts to nearby players with subtle movement, irregular breathing and green blood dripping.", [](const Settings &d)
                                                                { return d.livingSurfaces != 0; })}},
                          {"Glow", {check("emissive", "Emissive textures", &s.emissive, "Lamp strips, computer displays, lava and nukage emit colored light. Bloom and Optical Glow are separate optical effects."),
                                    check("adaptive_emissive", "Adaptive Emissive Materials", &s.adaptiveEmissive, "Recognize unsupported named light textures with a conservative sector-aware cast-light budget. Applies on the next map or restart; existing masks and recognized materials take priority.", [](const Settings &d){return d.accelerated&&d.emissive;}),
                                    choice("optical_bloom", "Bloom mode", &s.opticalBloom, {"Off", "Selective", "Legacy"}, {0,1,2}, "Selective limits soft halos to suitable luminous materials. Off leaves emissive textures and their actual lighting intact.", [](const Settings &d){return d.emissive!=0;}),
                                    slider("optical_bloom_intensity", "Bloom intensity", &s.opticalBloomIntensity, 0, 1.5, .05, "Optical halo intensity only. Default 0.65; 1 restores nominal strength.", [](const Settings &d){return d.emissive&&d.opticalBloom;}),
                                    check("optical_glow", "Optical Glow", &s.opticalGlow, "Adds broad, soft halos around visible emissive textures, light fixtures and luminous artwork. Independent of Bloom and environmental illumination.", [](const Settings &d){return d.accelerated&&d.emissive;}),
                                    slider("optical_glow_intensity", "Glow intensity", &s.opticalGlowIntensity, 0, kMaximumOpticalIntensity, .05, "Controls broad halo strength. Default 0.35. Zero disables the effect.", [](const Settings &d){return d.accelerated&&d.emissive&&d.opticalGlow;}),
                                    check("lens_flare", "Lens Flare", &s.lensFlare, "Selective optical ghosts and diffraction from visible solar and architectural light sources."),
                                    check("solar_lens_flare", "Solar Lens Flare", &s.solarLensFlare, "Optical reflections from the visible solar disc; independent of Solar Dazzle.", [](const Settings &d){return d.accelerated&&d.lensFlare;}),
                                    slider("solar_lens_intensity", "Solar flare intensity", &s.solarLensIntensity, 0,100,5, "Solar optical reflection strength.", [](const Settings &d){return d.accelerated&&d.lensFlare&&d.solarLensFlare;}),
                                    check("emissive_lens_flare", "Emissive Light Lens Flare", &s.emissiveLensFlare, "Selected architectural fixtures, decorative lamps and luminous items, not weapons or monster eyes.", [](const Settings &d){return d.accelerated&&d.lensFlare&&d.emissive;}),
                                    slider("emissive_lens_intensity", "Artificial flare intensity", &s.emissiveLensIntensity, 0,100,5, "Fixture optical reflection strength.", [](const Settings &d){return d.accelerated&&d.lensFlare&&d.emissiveLensFlare&&d.emissive;}),
                                    check("lens_architecture", "Architectural light flares", &s.lensArchitecture, "Selected emissive wall and flat fixtures.", [](const Settings &d){return d.emissive&&d.lensFlare&&d.emissiveLensFlare;}),
                                    slider("lens_architecture_intensity", "Architectural flare intensity", &s.lensArchitectureIntensity, 0,100,5, "Relative architectural flare strength.", [](const Settings &d){return d.emissive&&d.lensFlare&&d.emissiveLensFlare&&d.lensArchitecture;}),
                                    check("lens_decoration", "Decorative lamp flares", &s.lensDecoration, "Tech lamps and selected decorative lights.", [](const Settings &d){return d.emissive&&d.lensFlare&&d.emissiveLensFlare;}),
                                    slider("lens_decoration_intensity", "Decorative lamp intensity", &s.lensDecorationIntensity, 0,100,5, "Relative lamp flare strength.", [](const Settings &d){return d.emissive&&d.lensFlare&&d.emissiveLensFlare&&d.lensDecoration;}),
                                    check("lens_items", "Emissive item flares", &s.lensItems, "Selected luminous powerups, not weapons or projectiles.", [](const Settings &d){return d.emissive&&d.lensFlare&&d.emissiveLensFlare;}),
                                    slider("lens_item_intensity", "Item flare intensity", &s.lensItemIntensity, 0,100,5, "Restrained pickup optics.", [](const Settings &d){return d.emissive&&d.lensFlare&&d.emissiveLensFlare&&d.lensItems;}),
                                    check("lens_fire", "Flame and torch flares", &s.lensFire, "Optional decorative fire optics.", [](const Settings &d){return d.emissive&&d.lensFlare&&d.emissiveLensFlare&&d.lensDecoration;}),
                                    choice("lens_flare_style", "Lens flare style", &s.lensFlareStyle, {"Natural","Cinematic","Anamorphic"}, {0,1,2}, "Optical ghost, diffraction and streak profile.", [](const Settings &d){return d.accelerated&&d.lensFlare;}),
                                    slider("lens_flare_streak", "Optical streaks", &s.lensFlareStreak, 0,100,5, "Independent optical streak strength.", [](const Settings &d){return d.accelerated&&d.lensFlare;}),
                                    slider("lens_flare_ghost", "Lens ghost intensity", &s.lensFlareGhost, 0,100,5, "Independent internal reflection strength.", [](const Settings &d){return d.accelerated&&d.lensFlare;}),
                                    choice("lens_flare_sources", "Artificial flare budget", &s.lensFlareSources, {"Performance (1)","Balanced (3)","High (5)"}, {1,3,5}, "Maximum simultaneous visible artificial sources; shared by fixtures, lamps and items.", [](const Settings &d){return d.accelerated&&d.lensFlare&&d.emissiveLensFlare;}),
                                    check("celestial_glare", "Direct Solar Dazzle", &s.celestialGlare, "Sun-facing veiling glare from visible sunlight. Bloom or Optical Glow supplies spill over world geometry; clouds and opaque scenery mask the source."),
                                    slider("solar_dazzle_intensity", "Dazzle intensity", &s.solarDazzleIntensity, 0, 100, 5, "Strength of solar optical glare. Zero disables it.", [](const Settings &d){return d.accelerated&&d.celestialGlare;}),
                                    check("solar_reflected_glare", "Reflected Solar Glare", &s.solarReflectedGlare, "Directional glare on sunlit reflective surfaces, following material roughness and liquid normals."),
                                    slider("solar_reflection_intensity", "Reflection intensity", &s.solarReflectionIntensity, 0, 100, 5, "Additional solar highlight strength. Zero preserves the original material response.", [](const Settings &d){return d.accelerated&&d.solarReflectedGlare;}), check("glossy_screens", "Glossy monitor screens", &s.glossyScreens, "Screens found in computer textures get curved CRT glass: the picture bends and shifts behind it as you move, "
                                                                                                                                                                                                                                                                           "and it catches sharp highlights from lamps, shots and the flashlight."),
                                    check("live_readouts", "Live readouts", &s.liveReadouts, "The blocks of glowing cells painted into computer panels (the green grids beside DOOM's consoles) "
                                                                                             "change now and then, cell by cell, each taking the light of another in its row."),
                                    check("glowing_eyes", "Glowing eyes", &s.glowingEyes, "The eyes painted into monster artwork glow in the dark: the zombies' and imp's red, the demon's yellow, "
                                                                                          "the cacodemon's and mancubus's green, the arachnotron's blue. Picked by hand for stock monsters, searched for in other artwork; bloom needs emissive textures."),
                                    check("demons_immersion", "Demons Immersion", &s.demonsImmersion, "Adds subtle organic mouth effects to supported living demons. Cosmetic only.", [](const Settings &d)
                                          { return d.accelerated != 0; }),
                                    check("cacodemon_saliva", "Cacodemon saliva", &s.cacodemonSaliva, "Viscous blue saliva hangs and drips from the mouth of living Cacodemons between attacks.", [](const Settings &d)
                                          { return d.accelerated && d.demonsImmersion; }),
                                    check("cacodemon_attack_vapor", "Cacodemon attack vapor", &s.cacodemonAttackVapor, "Small blue vapor puffs escape the mouth while the Cacodemon charges its attack.", [](const Settings &d)
                                          { return d.accelerated && d.demonsImmersion; }),
                                    check("pain_elemental_embers", "Pain Elemental mouth embers", &s.painElementalEmbers, "Small sparks and intermittent flames escape between the Pain Elemental's teeth.", [](const Settings &d)
                                          { return d.accelerated && d.demonsImmersion; })}}}},
            {"Monster AI", {{"Navigation", {check("enhanced_invisibility", "Enhanced invisibility", &s.enhancedInvisibility, "Idle monsters cannot acquire an invisible player by sight, sound or flashlight. Existing targets and damage retaliation remain normal. Disabled in Arcade, demos and multiplayer."), check("advanced_tactics", "Advanced tactics", &s.advancedTactics, "WARNING: Can make the game hard, and very hard with pistol starts. Adds monster-specific movement, cover, suppression and predictive attacks. Single-player only."), check("aggressive_ai", "Aggressive AI", &s.aggressiveAI, "WARNING: Can make the game hard, and very hard with pistol starts. Adds sustained attacks, faster gunfire, repositioning and barrages. Single-player only."), check("persistent_pursuit", "Persistent pursuit", &s.persistentPursuit, "Alerted monsters search around walls and retry blocked routes. Off keeps original AI. Single-player only; does not wake unaware monsters."), check("monster_patrols", "Monster Patrols", &s.monsterPatrols, "Idle Zombiemen, Shotgun Guys, Chaingunners and Pinkies walk randomized local guard routes and pause for 10-20 seconds. Only on maps with fewer than 300 original monsters. Ambush monsters excluded. Disabled in Nightmare, Arcade, multiplayer, demos and patched monster definitions. WARNING: Patrol routes and progress are not saved. Loading restores normal monster states at their saved positions and starts new patrols if enabled."), check("monster_environment_damage", "Monster Environmental Damage", &s.monsterEnvironmentDamage, "Selected monsters take damage from hazardous acid and lava floors. Single-player only."), check("monster_hazard_avoidance", "Monster Hazard Avoidance", &s.monsterHazardAvoidance, "Injured monsters increasingly prefer safe routes. Requires Monster Environmental Damage.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    { return d.monsterEnvironmentDamage != 0; }),
                                            check("imp_fireball_avoidance", "Monster Firing Coordination", &s.impFireballAvoidance, "Ranged monsters avoid wasted same-species projectile impacts and stagger local group fire. Mixed species can still attack. Single-player only.")}},
                            {"Smart AI", {choice("monster_sight_range", "Monster Sight Range", &s.monsterSightRange, {"Off", "Short (512 MU)", "Medium (1024 MU)", "Long (2048 MU)", "Extended (4096 MU)"}, {0,1,2,3,4}, "Limits new visual player acquisition for all combat monsters, including bosses. Rejects distant targets before line-of-sight processing to reduce CPU work. Hearing (except ambush sight), retaliation, existing pursuit and scripted targeting remain normal. Disabled in Arcade, multiplayer, demos and patched monster definitions."),
                                check("adaptive_sight_processing", "Adaptive Sight Processing", &s.adaptiveSightProcessing, "Reduces distant idle visual checks with staggered intervals. Nearby awareness, sound and retaliation remain normal. Distant monsters may react later. Disabled in patched monster definitions. Single-player only."),
                                check("large_map_attack_groups", "Large-map Attack Groups", &s.largeMapAttackGroups, "On maps with over 1000 original monsters, only about 25% of eligible ranged monsters per 1024 MU spawn region can hold distant attack slots. Other monsters wait; close encounters, retaliation, infighting and special monsters bypass the limit. WARNING: Changes combat. Slots are not saved. Disabled in patched monster definitions. Single-player only.")}}}},
            {"Bundled mods", {{voxelDetected() ? "VoxelDoom detected" : "VoxelDoom not loaded", {check("voxel_models", "Voxel models", &s.voxelModels, "Load VoxelDoom through the launcher to use Cheello's voxel models. Missing frames use sprites. Uses native animation and lighting; pack scripts are not executed.", [](const Settings &d)
                                                                                                       { return d.accelerated && voxelDetected(); }),
                                                                                                 check("voxel_eyes", "Voxel glowing eyes", &s.voxelEyes, "Living voxel monsters use detected eye surfaces. Requires Glowing monster eyes and Voxel models.", [](const Settings &d)
                                                                                                       { return d.accelerated && voxelDetected() && d.voxelModels && d.glowingEyes; })}},
                              {"Enable / disable", {check("mod_fluid_weapons", "FluidWeapons", &s.fluidWeapons, "Toggle weapon animations and Fluid firing behavior. Applies immediately."), check("mod_fluid_sounds", "FluidWeapons SFX add-on", &s.fluidSounds, "Toggle the enhanced weapon sounds independently. Applies immediately."), check("mod_fluid_monsters", "FluidMonsters", &s.fluidMonsters, "Toggle smooth monster walking. Applies immediately; demos keep original movement.")}}}},
            {"Fluid Weapons", {{"Fluid Ammunition", {check("fluid_ammunition", "Alternative shotgun ammunition", &s.fluidAmmunition, "Adds independent Slug, Hellfire and Bolo reserves, backpack rewards, shell-box bonuses and right-button switching. Single-player only.", fluidAmmoOptionAvailable), check("fluid_ammo_hud", "Alternative ammunition HUD", &s.fluidAmmoHud, "Color Slugs blue, Hellfire orange and Bolo burgundy.", fluidAmmoChildAvailable), check("fluid_ammo_notices", "Colored ammunition notifications", &s.fluidAmmoNotices, "Show messages for alternative ammunition rewards, mode changes and empty reserves.", fluidAmmoChildAvailable), check("fluid_ammo_artwork", "Distinct ammunition artwork", &s.fluidAmmoArtwork, "Use blue Slug and orange Hellfire casing artwork.", fluidAmmoChildAvailable), check("fluid_ammo_sound", "Enhanced ammunition sound", &s.fluidAmmoSound, "Use available Fluid Weapons SFX for the ammunition change.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   { return fluidAmmoChildAvailable(d) && d.fluidSounds; }),
                                                     slider("fluid_slug_chance", "Slug box bonus chance", &s.fluidSlugChance, 0, 25, 1, "Percentage chance that a map-placed shell box also contains slugs.", fluidAmmoChildAvailable),
                                                     check("bolo_enabled", "Bolo (Super Riot Shotgun)", &s.boloEnabled, "Independent SRSG alternative ammunition; requires Weapon Categories and Fluid Ammunition.", fluidAmmoChildAvailable),
                                                     slider("bolo_capacity", "Bolo capacity", &s.boloCapacity, 4, 24, 2, "Backpack doubles capacity.", fluidAmmoChildAvailable),
                                                     slider("bolo_chance", "Bolo box bonus chance", &s.boloChance, 0, 25, 1, "Chance of four Bolo rounds in a map shell box.", fluidAmmoChildAvailable),
                                                     check("bolo_artwork", "Bolo ammunition artwork", &s.boloArtwork, "Show the distinct Bolo round icon in the Modern HUD.", fluidAmmoChildAvailable),
                                                     check("bolo_bleeding", "Bolo enhanced bleeding", &s.boloBleeding, "Escalate existing progressive bleeding on supported biological monsters. Requires Progressive Bleeding.", fluidAmmoChildAvailable),
                                                     check("hellfire_enabled", "Hellfire (Super Shotgun)", &s.hellfireEnabled, "Enable fictional thermal alternative ammunition in DOOM II.", fluidAmmoChildAvailable),
                                                     slider("hellfire_capacity", "Hellfire capacity", &s.hellfireCapacity, 4, 24, 2, "Backpack doubles capacity.", fluidAmmoChildAvailable),
                                                     slider("hellfire_chance", "Hellfire box bonus chance", &s.hellfireChance, 0, 25, 1, "Chance of four Hellfire shells in a map shell box.", fluidAmmoChildAvailable),
                                                     slider("hellfire_burn", "Hellfire burning duration", &s.hellfireBurn, 1, 8, 1, "Duration of the fictional thermal status.", fluidAmmoChildAvailable),
                                                     check("hellfire_blind", "Temporary thermal blindness", &s.hellfireBlind, "Temporarily disrupt monster pursuit and new ranged attacks.", fluidAmmoChildAvailable),
                                                     slider("hellfire_blind_duration", "Blindness duration", &s.hellfireBlindDuration, .5f, 4, .5f, "Duration for susceptible creatures.", fluidAmmoChildAvailable),
                                                     check("hellfire_char", "Charred appearance", &s.hellfireChar, "Reuse charred sprite artwork for late thermal damage.", fluidAmmoChildAvailable),
                                                     check("hellfire_visuals", "Hellfire particles and illumination", &s.hellfireVisuals, "Bounded crimson-orange fire effects.", fluidAmmoChildAvailable),
                                                     check("hellfire_steam", "Rain cooling visuals", &s.hellfireSteam, "Cosmetic steam when burning outdoors in rain.", fluidAmmoChildAvailable),
                                                     check("hellfire_drop", "Common DROPITEMS Hellfire rewards", &s.hellfireDrop, "Convert selected Common shell rewards to four Hellfire shells; default off.", fluidAmmoChildAvailable)}},
                               {"Infernal Particle FX", {
                                   check("infernal_fx", "Enhanced Hellfire particles", &s.infernalFX, "Off restores the classic pixel-art fire effect.", fluidAmmoChildAvailable),
                                   choice("infernal_style", "Hellfire discharge style", &s.infernalStyle, {"Classic", "Cinematic", "Fireballs", "Hybrid"}, {0,1,2,3}, "Fireballs (default) shows five miniature Mancubus-style visual projectiles. Hybrid adds the cinematic cloud. Damage remains hitscan.", fluidAmmoChildAvailable),
                                   choice("infernal_quality", "Particle quality", &s.infernalQuality, {"Low", "High", "Ultra"}, {0,1,2}, "Fixed visual particle and collision budgets.", fluidAmmoChildAvailable),
                                   slider("infernal_density", "Flame density", &s.infernalDensity, 0, 150, 5, "Primary particle density, bounded by quality.", fluidAmmoChildAvailable),
                                   slider("infernal_turbulence", "Turbulence", &s.infernalTurbulence, 0, 100, 5, "Coherent rolling flame motion.", fluidAmmoChildAvailable),
                                   slider("infernal_smoke", "Smoke density", &s.infernalSmoke, 0, 100, 5, "Dark smoke and secondary vapor.", fluidAmmoChildAvailable),
                                   slider("infernal_emission", "Thermal emission", &s.infernalEmission, 0, 100, 5, "Selective Bloom and Optical Glow intensity.", fluidAmmoChildAvailable),
                                   check("infernal_surface", "Secondary surface flames", &s.infernalSurface, "Cosmetic collision-driven surface effects.", fluidAmmoChildAvailable),
                                   check("infernal_heat", "Localized thermal distortion", &s.infernalHeat, "Reuse the existing Hellfire heat mask.", fluidAmmoChildAvailable)}},
                               {"Fluid Plasma", {check("fluid_plasma", "Charged plasma alternative fire", &s.fluidPlasma, "Hold the alternate mouse button, then release to fire using 5 to 15 cells. Single-player only.", fluidPlasmaAvailable), choice("fluid_plasma_profile", "Energy profile", &s.fluidPlasmaProfile, {"Ion", "Thermal", "Selectable"}, {0, 1, 2}, "Ion can interrupt eligible monsters. Thermal can apply elemental damage over time.", fluidPlasmaOptions), plasmaBinding(s), check("fluid_plasma_hud", "Colored charge HUD", &s.fluidPlasmaHud, "Show the selected profile, charge progress, cost and affordable limit.", fluidPlasmaOptions), check("fluid_plasma_fx", "Enhanced projectile effects", &s.fluidPlasmaFx, "Give charged plasma profile-specific artwork and lighting.", fluidPlasmaOptions), check("fluid_plasma_sound", "Charging and discharge sound effects", &s.fluidPlasmaSound, "Play native dynamic charging and charged discharge audio, plus burning monster pain sounds. Requires FluidWeapons SFX to be enabled.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          { return fluidPlasmaOptions(d) && d.fluidSounds; }),
                                                 check("fluid_plasma_pixels", "Pixel thermal and electrical effects", &s.fluidPlasmaPixels, "Add bounded Ion sparks and animated Thermal pixel flames, embers and smoke. Thermal flames require Elemental Combat FX.", fluidPlasmaOptions)}},
                               {"Smoke and details", {check("fluid_firing_smoke", "Muzzle smoke", &s.fluidFiringSmoke, "Original smoke artwork after shots."), check("fluid_reload_smoke", "Reload smoke", &s.fluidReloadSmoke, "Smoke from shotgun chambers and open super-shotgun barrels."), check("fluid_hot_smoke", "Hot barrel smoke", &s.fluidHotSmoke, "Lingering wisps after sustained fire."), slider("fluid_smoke_duration", "Barrel fume duration", &s.fluidSmokeDuration, 1, 5, .5, "Scales heat gained per shot. Default 2x; shotgun heat is capped to prevent prolonged fumes after repeated shots. Does not enlarge particles.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                { return d.fluidWeapons && d.fluidHotSmoke; }),
                                                      check("fluid_smoke_bio", "Original Bio smoke texture", &s.fluidSmokeBio, "Fluid Weapons optional flowing smoke texture."), check("fluid_indoor_smoke", "Indoor smoke buildup", &s.fluidIndoorSmoke, "Lingering indoor smoke. Repeated rocket explosions build a haze that clears over time."), check("fluid_saw_smoke", "Chainsaw exhaust", &s.fluidSawSmoke, "Exhaust smoke while the chainsaw runs."), check("fluid_saw_blood", "Chainsaw blade blood", &s.fluidSawBlood, "Blood on the blade after cutting a bleeding enemy. Fades over time."), check("fluid_idle_gestures", "Idle gestures", &s.fluidIdleGestures, "Original weapon idle gestures.")}},
                               {"Rocket launcher", {choice("fluid_rocket_fire", "Rocket fire effect", &s.fluidRocketFire, {"Soft glow", "Grainy fire"}, {0, 1}, "Choose the earlier soft glow or the grainy Fluid-style fire. Uses the selected fire style; original impact smoke is preserved. Rocket height, trajectory and weapon position stay the same.")}},
                               {"Gloves", {check("fluid_bare_hands", "Bare fists", &s.fluidBareHands, "Show bare hands with fists; disable to use your glove color."), check("fluid_fast_pistol", "Fast pistol", &s.fluidFastPistol, "Fluid Weapons fast pistol: 3.5 shots/sec; off restores 2.5 shots/sec."), choice("fluid_gloves", "Glove color", &s.fluidGloves, {"Classic tan", "Black", "Brown", "Green", "Red", "Grey", "Blue", "Custom"}, {0, 1, 2, 3, 4, 5, 6, 7}, "Recolors Fluid Weapons gloves. Classic tan is the mod's default."), slider("fluid_glove_red", "Highlight red", &s.fluidGloveRed, 0, 255, 1, "Custom glove highlight color.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        { return d.fluidGloves == 7; }),
                                           slider("fluid_glove_green", "Highlight green", &s.fluidGloveGreen, 0, 255, 1, "Custom glove highlight color.", [](const Settings &d)
                                                  { return d.fluidGloves == 7; }),
                                           slider("fluid_glove_blue", "Highlight blue", &s.fluidGloveBlue, 0, 255, 1, "Custom glove highlight color.", [](const Settings &d)
                                                  { return d.fluidGloves == 7; }),
                                           slider("fluid_shade_red", "Shadow red", &s.fluidShadeRed, 0, 255, 1, "Custom glove shadow color.", [](const Settings &d)
                                                  { return d.fluidGloves == 7; }),
                                           slider("fluid_shade_green", "Shadow green", &s.fluidShadeGreen, 0, 255, 1, "Custom glove shadow color.", [](const Settings &d)
                                                  { return d.fluidGloves == 7; }),
                                           slider("fluid_shade_blue", "Shadow blue", &s.fluidShadeBlue, 0, 255, 1, "Custom glove shadow color.", [](const Settings &d)
                                                  { return d.fluidGloves == 7; })}}}},
            {"Lighting", {{"Atmospheric Light Immersion", {
                                    check("atmospheric_light", "Atmospheric Light Immersion", &s.atmosphericLight, "Couples existing lights to humid air, optical halos, rain and wet surfaces. Cosmetic only.", [](const Settings &d){return d.accelerated!=0;}),
                                    choice("atmospheric_light_quality", "Immersion quality", &s.atmosphericLightQuality, {"Performance", "Balanced", "High"}, {0,1,2}, "Controls local fog samples and the rain light candidate budget. Existing Local fog lights budget still applies.", [](const Settings &d){return d.accelerated&&d.atmosphericLight;}),
                                    check("atmospheric_scattering", "Atmospheric scattering", &s.atmosphericScattering, "Visible local light in humid outdoor air. Requires Atmospheric fog.", [](const Settings &d){return d.accelerated&&d.atmosphericLight&&d.fog;}),
                                    slider("atmospheric_scatter_strength", "Scattering intensity", &s.atmosphericScatterStrength, 0, 2, .05, "Controls added local scattering, not the power of the lamps.", [](const Settings &d){return d.accelerated&&d.atmosphericLight&&d.fog&&d.atmosphericScattering;}),
                                    check("atmospheric_diffusion", "Weather-adaptive diffusion", &s.atmosphericDiffusion, "Wider optical halos in humid or night air. Respects existing Bloom and Optical Glow switches.", [](const Settings &d){return d.accelerated&&d.atmosphericLight&&(d.opticalBloom||d.opticalGlow);}),
                                    slider("atmospheric_diffusion_strength", "Diffusion intensity", &s.atmosphericDiffusionStrength, 0, 2, .05, "Controls weather-dependent optical gain and spread.", [](const Settings &d){return d.accelerated&&d.atmosphericLight&&d.atmosphericDiffusion;}),
                                    check("illuminated_rain", "Illuminated rain and splashes", &s.illuminatedRain, "Nearby environmental lights illuminate existing rain and impact particles.", [](const Settings &d){return d.accelerated&&d.atmosphericLight&&d.weather;}),
                                    check("wet_surface_lighting", "Wet surface reflections", &s.wetSurfaceLighting, "Rain-exposed materials gain a restrained, material-dependent specular finish. Requires surface detail.", [](const Settings &d){return d.accelerated&&d.atmosphericLight&&d.weather&&d.detail;})}},
                          {"Baked at level load", {check("map_light_cache", "Cache map lighting", &s.mapLightCache, "Restore compatible lighting stages from disk on restart, save load or revisit. Changed stages recalculate and live lighting still updates. Cache limit: 1 GiB."), check("baked_lights", "Baked static lights", &s.bakedLights, "Torches, lamps and glowing textures light the whole level, baked at level load; nearby ones still flicker."), choice("lighting_model", "Illumination model", &s.lightingModel, {"Enhanced", "Source-driven Hybrid", "Physical Environment"}, {0, 1, 2}, "Enhanced preserves existing map lighting. Hybrid retains 25% of interior sector light and boosts fixture output. "
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             "Physical retains 5% and gives powered emissive fixtures full output at any sector brightness. "
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             "Requires accelerated 3D, baked static lights and emissive textures. Changing the model rebuilds affected lighting.",
                                                                                                                                                                                                                                                                                                                                                                                                                                                                          [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                          { return d.accelerated != 0 && d.bakedLights != 0 && d.emissive != 0; }),
                                                   check("window_light", "Diffuse window daylight", &s.windowLight, "Use baked geometric sky visibility for live diffuse window fill, independent of direct celestial light and lamps. Weather and sky colour affect it at runtime. Authored night maps retain outward lamp panels when baked lights are enabled.",
                                                         [](const Settings &d)
                                                         { return d.accelerated != 0; }),
                                                   slider("window_strength", "Window light strength", &s.windowStrength, 0.5, 2, 0.25, "Live inward skylight strength. Authored outward night lamp panels still rebuild when their strength changes.", [](const Settings &d)
                                                          { return d.accelerated != 0 && d.windowLight != 0; }),
                                                   check("dim_lit_rooms", "Darker rooms around lamps and windows", &s.dimLitRooms, "In Enhanced illumination, rooms that lamps, screens and windows light well lose part of their even light level, so the light "
                                                                                                                                   "visibly comes from them and the far corners fall darker. Baked at level load.",
                                                         [](const Settings &d)
                                                         { return d.bakedLights != 0 && !sourceDrivenLighting(d); }),
                                                   slider("unlit_darkening", "Darker rooms without lamps", &s.unlitDarkening, 0, 0.85, 0.05, "Remove residual even lighting from enclosed interiors in Enhanced illumination. Above 50%, extra darkness applies only "
                                                                                                                                             "where very little steady static light reaches the room; actual lamps, windows and shots still illuminate it. "
                                                                                                                                             "Changing this setting re-bakes lighting.",
                                                          [](const Settings &d)
                                                          { return d.bakedLights != 0 && d.dimLitRooms != 0 && !sourceDrivenLighting(d); }, {"Off", "5%", "10%", "15%", "20%", "25%", "30%", "35%", "40%", "45%", "50%", "55%", "60%", "65%", "70%", "75%", "80%", "85%"}),
                                                   check("sun_shadows", "Global celestial illumination", &s.sun, "Master switch for sunlight, optional moonlight and the Hell Blood Eclipse. OFF removes celestial direct light, bounce, sky fill and inward window light; local lamps, flashlight and lightning remain. Switching the source can require a lighting rebake."), check("moonlight", "Moonlight at night", &s.moonlight, "With Atmospheric cycle on, sunlight becomes a weaker cool moonlight at night using the same baked direction. With the cycle off, select the original permanent moonlight. Hell eclipse takes precedence.", [](const Settings &d) { return d.sun != 0; }), check("sun_cloud_shadows", "Dynamic cloud shadows", &s.sunCloudShadows, "Moving high and low HELLFORGE cloud decks project soft, spatially moving shadows onto direct sunlight, including window-lit surfaces and actors. Enable on maps using the HELLFORGE moving cloud-deck sky; disable for clear or painted-only skies.", [](const Settings &d) { return d.sun != 0; }), check("bounce_light", "Bounce light", &s.bounce, "Sunlit and lamp-lit surfaces tint and lift what faces them, including ceilings; baked at level load."), slider("solar_bounce_intensity", "Reflected daylight intensity", &s.solarBounceIntensity, 0, 100, 5, "Strength of separated solar bounce. Does not change artificial light bounce; requires the celestial auxiliary atlas.", [](const Settings &d){return d.sun&&d.bounce;}), slider("bounce_tint", "Room color from bounce", &s.bounceTint, 0, 4, 0.5, "Light from colored lamps, bounced around the room, tints its even light level too, so corners "
                                                                                                                                                                                                                                                                                                                                                                                                                             "the lamps never reach directly still take their color.",
                                                                                                                                                                                                                                                                                                                                                          [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                          { return d.bakedLights != 0 && d.bounce != 0; }),
                                                   check("sky_light", "Atmospheric skylight", &s.skyLight, "Live diffuse sky illumination uses the baked visible-sky fraction, episode atmosphere and active celestial source. Weather attenuates diffuse light more gently than direct light. Global celestial OFF removes the fill.", [](const Settings &d) { return d.sun != 0; }),
                                                   choice("doom2_sky_variant", "Cloudy sky atmosphere", &s.doom2SkyVariant, {"Original cloudy", "Clear breaks", "Dusk"}, {0, 1, 2}, "Manual preset for recognized stock SKY1, SKY4, RSKY1 and RSKY2 when Atmospheric cycle is off. With the cycle enabled, these skies vary automatically between clear, cloudy, twilight and night; heavy clouds suppress the direct solar beam. Immersive Sky and Deep sky required. Automatic while the cycle is active.", [](const Settings &d) { return d.doom2DeepSky!=0 && d.immersiveSky!=0 && !d.moonlight && !d.atmosphericClock; }),
                                                   check("mars_sky", "Mars planet view", &s.marsSky, "Optional fixed Mars disc instead of the visible sun on recognized Phobos and Deimos skies. Correct relative angular sizes; procedural terrain and artistic phases. Does not change world lighting or bake direction.", [](const Settings &d){return d.doom2DeepSky&&d.immersiveSky&&d.sunDisc&&d.sun&&(!d.moonlight||d.atmosphericClock);}),
                                                   check("baked_occlusion", "Ambient occlusion", &s.bakedAO, "Corners, ledges, stair risers and alcoves darken in light-level steps."), check("decoration_shadows", "Decoration shadows", &s.thingShadows, "Columns, trees and hanging bodies cast baked sun and lamp shadows shaped like their sprites. Changing it re-bakes the level."), check("texel_lighting", "Texel-aligned baked light", &s.texelLight, "Baked lights, sun patches and bounce blend smoothly but step per texture pixel, instead of in hard 4-5 unit map cells.")}},
                          {"Live light", {check("green_impact_fire", "Infernal green fire impacts", &s.greenImpactFire, "Hell Knight and Baron fireballs leave temporary green flames on walls and floors. Active only on maps with fewer than 200 monsters."), check("soft_light", "Light seams and contact shading", &s.softLight, "Blend sector light across openings and darken floors along walls."), check("light_flow", "Sector light flow", &s.lightFlow, "Brighter rooms light the floors and walls beyond their openings; flickering rooms flicker faintly next door."), check("door_light", "Door light spill", &s.doorLight, "Light from a brighter room spills through a door as it opens."), check("moving_relight", "Moving doors re-light", &s.movingRelight, "Baked lamp light, sunlight and local diffuse sky access follow doors, lifts and lowering walls: as a door rises, the light beyond it "
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              "steps in under the edge, re-baked around it in the background.",
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 { return d.bakedLights != 0 || d.sun != 0; }),
                                          choice("eye_adaptation", "Eye adaptation", &s.eyeAdaptation, {"Off", "Smooth", "Classic stepped"}, {0,1,2}, "Smooth uses continuous frame-time exposure with stabilized metering. Classic retains the old stepped response. Both preserve darkness limits.")}},
                          {"Flashlight and shadows", {slider("flashlight_tint", "Flashlight tint", &s.flashlightTintGain, 0, 2, 0.5, "Subtle target-color tint: left is off, middle is the default, right is stronger.", hasFlashlight), check("flashlight_monster_awareness", "Flashlight Alerts Monsters", &s.flashlightMonsterAwareness, "Idle monsters illuminated directly by your flashlight can detect you, even facing away. Single-player accelerated mode only.", [](const Settings &d)
                                                                                                                                                                                                                                               { return d.accelerated && Game_HasEffect(GAME_EFFECT_FLASHLIGHT); }),
                                                      check("classic_flashlight", "Classic flashlight", &s.classicFlashlight, "A shorter, warmer beam that works like Doom's own light levels: it brightens what it hits in "
                                                                                                                              "hard steps to a little past full brightness and no further, so monsters keep their palette colors.",
                                                            hasFlashlight),
                                                      check("stippled_shadows", "Stippled shadow edges", &s.stippledShadows, "The shadows walls, ledges and monsters throw in the flashlight stay hard but break into a coarse dither at the edge: "
                                                                                                                             "a pixel where the wall meets its shadow, wider the farther the shadow falls behind it.",
                                                            hasFlashlight),
                                                      check("flashlight_shadows", "Flashlight silhouettes", &s.flashlightShadows, "Things caught in the flashlight throw their sprite outline onto the wall behind them.", hasFlashlight), check("player_shadow", "Player shadow", &s.playerShadow, "Your own sprite's shadow from the sun or the strongest light above you."),
                                                      check("item_shadows", "Item shadows", &s.itemShadows, "Grounded pickups have contact shadows. Selected supplies also cast silhouettes from local lights and celestial illumination."),
                                                      slider("item_shadow_strength", "Item shadow strength", &s.itemShadowStrength, 0, 1, .05f, "Opacity of pickup contact and projected shadows.", [](const Settings &d) { return d.itemShadows != 0; })}}}},
            {"Atmosphere", {{"Footprints", {check("environmental_footprints", "Environmental Footprints", &s.environmentalFootprints, "Walking through water, blood or mud leaves a short trail on solid floors.", canUseFootprints), check("footprint_water", "Wet water footprints", &s.footprintWater, "Damp bootprints darken the floor and evaporate.", hasFootprints), check("footprint_blood", "Blood texture footprints", &s.footprintBlood, "Map-authored blood flats leave temporary pigment. Corpse pools use their own blood settings.", hasFootprints), check("footprint_mud", "Muddy footprints", &s.footprintMud, "Explicitly named mud flats leave temporary earth-colored tread marks.", hasFootprints), choice("footprint_persistence", "Footprint persistence", &s.footprintPersistence, {"Short", "Normal", "Long"}, {0, 1, 2}, "Sets the lifetime of newly deposited environmental prints.", hasFootprints)}}, {"Air", {check("fog", "Atmospheric fog", &s.fog, "Height fog and soft cloud layers derived from pits, liquids and damaging floors."), choice("fog_light_budget", "Local fog lights", &s.fogLightBudget, {"Performance", "Balanced", "High (Legacy)"}, {1, 2, 4}, "Sets how many nearby lights can glow through fog. High uses four, Balanced uses two, and Performance uses one. Height fog and mist density stay the same.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 { return d.accelerated && d.fog; }),
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             check("sun_shafts", "Natural Sunbeams", &s.sunShafts, "Aperture-shaped solar volumes with depth-clipped scattering. Needs sun shadows. Moon and eclipse retain classic shafts.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   { return d.sun != 0; }),
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             slider("solar_shaft_density", "Solar scattering density", &s.solarShaftDensity, 0, 100, 5, "Airborne solar scattering density. Does not affect surface sunlight.", [](const Settings &d){return d.sun&&d.sunShafts;}),
    check("sun_scatter", "Sunbeam scattering", &s.sunScatter, "Sunbeams glow brighter when you look toward the sun through them and fainter from behind, as dust scatters light onward.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   { return d.sun != 0 && d.sunShafts != 0; }),
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             choice("immersive_sky", "Immersive sky environment", &s.immersiveSky, {"Off (original sky)", "Auto (DOOM episodes)", "Rocky mountains", "Ice mountains", "Inferno", "Burning city"}, {0, 1, 2, 3, 4, 5}, "Cosmetic distant scenery and depth-separated clouds. Off preserves the original sky. Auto uses classic DOOM episode/map conventions; for replacement skies choose a profile or Off."), check("hell_blood_eclipse", "Hell Blood Eclipse", &s.hellBloodEclipse, "Replace the sky sun with a dark disc and crimson corona on recognized Hell skies with the Inferno profile. When global celestial illumination is enabled, the primary sky eclipse also supplies crimson directional world light.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    { return d.accelerated && (d.immersiveSky == 1 || d.immersiveSky == 4); }),
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             choice("eclipse_presentation", "Eclipse presentation", &s.eclipsePresentation, {"Classic", "Enhanced", "Horror"}, {0,1,2}, "Classic preserves the original eclipse; Enhanced adds an incandescent corona; Horror extends the crimson atmosphere. Also applies to automatic Hell eclipses."),
            slider("eclipse_corona_intensity", "Corona intensity", &s.eclipseCoronaIntensity, .25, 2, .05, "Visible coronal radiance, independent of world brightness.", [](const Settings &d){return d.accelerated&&d.eclipsePresentation>0;}),
            slider("eclipse_world_intensity", "Eclipse world intensity", &s.eclipseWorldIntensity, .5, 1.5, .05, "Directional eclipse illumination; updates dependent lighting caches.", [](const Settings &d){return d.accelerated&&d.eclipsePresentation>0;}),
            slider("eclipse_scatter_intensity", "Eclipse scattering", &s.eclipseScatterIntensity, 0, 2, .05, "Additional directional atmospheric diffusion.", [](const Settings &d){return d.accelerated&&d.eclipsePresentation>0&&d.fog;}),
            check("eclipse_living_corona", "Living corona and prominences", &s.eclipseLivingCorona, "Slow deterministic plasma animation.", [](const Settings &d){return d.accelerated&&d.eclipsePresentation>0;}),
            check("doom2_deep_sky", "Sky Environment 2.0", &s.doom2DeepSky, "Add moving cloud layers and depth to supported DOOM and DOOM II skies. Requires Immersive Sky Environment.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   { return d.accelerated && d.immersiveSky != 0; }),
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             check("sky_fire_smoke", "Sky Fire & Smoke", &s.skyFireSmoke, "Add animated fires and fire-lit smoke to supported sky artwork. Requires Sky Environment 2.0.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   { return d.accelerated && d.immersiveSky != 0 && d.doom2DeepSky; }),
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             check("sun_disc", "Sun / moon in the sky", &s.sunDisc, "Show the active ordinary sun or moon disc in the same direction as the baked light. The Hell Blood Eclipse has its own sky option."), check("dust_motes", "Dust motes", &s.dust, "Specks that glint in indoor sunbeams and the flashlight beam."), check("embers", "Embers", &s.embers, "A few sparks rise from torches and fires and cool as they climb; where the game's wind blows, it carries them off."), check("heat_haze", "Heat haze", &s.heatHaze, "Rows of pixels shimmer above lava, hot damaging floors and flames.")}},
                            {"Dystopian Ambient", {
                                choice("dystopian_profile", "Dystopian Ambient", &s.dystopianProfile,
                                    {"Off", "Auto", "Phobos / Starport", "Deimos / Colony", "Earth / Megacity", "Earth / Industry", "Hell / Inferno"}, {0,1,2,3,4,5,7},
                                    "Replace distant background scenery with Dystopian architecture while keeping the sky and weather systems. Off restores the normal scenery. Auto recognizes stock Inferno/Blood Hell and preserves unrecognized custom skies; manual profiles override. Requires Immersive Sky Environment and Sky Environment 2.0.", [](const Settings &d){return d.accelerated&&d.immersiveSky&&d.doom2DeepSky;}),
                                choice("dystopian_detail", "Architectural detail", &s.dystopianDetail, {"Low", "Medium", "High"}, {1,2,3}, "HD artwork plates retain the authored composition; lower quality groups projection distances and increases filtering.", [](const Settings &d){return d.accelerated&&d.immersiveSky&&d.doom2DeepSky&&d.dystopianProfile;}),
                                choice("dystopian_density", "Architectural density", &s.dystopianDensity, {"Sparse", "Balanced", "Dense"}, {0,1,2}, "Reserved compatibility setting. HD environments use fixed authored composition.", [](const Settings &){return false;}),
                                choice("dystopian_power", "Infrastructure power", &s.dystopianPower, {"Operational", "Abandoned", "Emergency", "Blackout"}, {0,1,2,3}, "Grouped power states for distant windows, signs, beacons and industrial exhaust. Permanent weathered material detail and abandoned-state tint.", [](const Settings &d){return d.accelerated&&d.immersiveSky&&d.doom2DeepSky&&d.dystopianProfile;}),
                                check("dystopian_lights", "Architectural emission", &s.dystopianLights, "Distant luminous surfaces; global Optical bloom controls the optical halo.", [](const Settings &d){return d.accelerated&&d.immersiveSky&&d.doom2DeepSky&&d.dystopianProfile;}),
                                check("dystopian_haze", "Illuminated architectural haze", &s.dystopianHaze, "Depth-separated atmospheric extinction and local light scattering. Requires global Fog.", [](const Settings &d){return d.accelerated&&d.immersiveSky&&d.doom2DeepSky&&d.dystopianProfile&&d.fog;}),
                                choice("dystopian_haze_intensity", "Architectural haze intensity", &s.dystopianHazeIntensity,
                                    {"Light", "Balanced", "Dense", "Cinematic"}, {50,100,150,200}, "Profile-specific distance extinction and illuminated haze. Requires Architectural haze and global Fog.", [](const Settings &d){return d.accelerated&&d.immersiveSky&&d.doom2DeepSky&&d.dystopianProfile&&d.fog&&d.dystopianHaze;}),
                                check("dystopian_motion", "Living infrastructure", &s.dystopianMotion, "Slow smoke, phased beacons and occasional grouped electrical flicker.", [](const Settings &d){return d.accelerated&&d.immersiveSky&&d.doom2DeepSky&&d.dystopianProfile;})}},
                            {"Decoration Immersion", {check("reactive_decorations", "Reactive Decorations", &s.reactiveDecorations, "Supported organic props react to gunfire, melee, projectile contacts and explosions; supported lamps retain their existing rules. "
                                                                                                                                    "Turning this off stops new damage. Organic damage persists in native saves; broken lamps reset on level or savegame load.",
                                                            [](const Settings &d)
                                                            { return d.accelerated != 0; }),
                                                      check("destructible_organic_decorations", "Destructible organic decorations", &s.destructibleOrganicDecorations, "Damage verified hanging, impaled and ground bodies. Fragments and blood follow existing gore settings.", [](const Settings &d)
                                                            { return d.accelerated && d.reactiveDecorations; }),
                                                      check("organic_impact_motion", "Organic impact movement", &s.organicImpactMotion, "Damped hanging body reactions; does not change collision.", [](const Settings &d){return d.accelerated && d.reactiveDecorations && d.destructibleOrganicDecorations;}),
                                                      check("organic_impact_blood", "Organic blood and gore", &s.organicImpactBlood, "Uses existing blood, spray and physical fragment limits.", [](const Settings &d){return d.accelerated && d.reactiveDecorations && d.destructibleOrganicDecorations;}),
                                                      check("organic_impact_sounds", "Organic reaction sounds", &s.organicImpactSounds, "Rate-limited wet impacts and occasional pain sounds for twitching victims.", [](const Settings &d){return d.accelerated && d.reactiveDecorations && d.destructibleOrganicDecorations;}),
                                                      choice("organic_destruction_intensity", "Organic destruction intensity", &s.organicDestructionIntensity, {"Reduced", "Natural", "Intense"}, {50, 100, 150}, "Scales cosmetic fragment count, not damage or food.", [](const Settings &d){return d.accelerated && d.reactiveDecorations && d.destructibleOrganicDecorations && d.organicImpactBlood;}),
                                                      check("destructible_light_fixtures", "Destructible light fixtures", &s.destructibleLightFixtures, "Break supported floor lamps and remove their light. Requires Shootable lights.", [](const Settings &d)
                                                            { return d.accelerated && d.reactiveDecorations && d.shootableLights; }),
                                                      check("decoration_ambience", "Decoration immersion", &s.decorationAmbience, "Purely cosmetic flies and worms around corpses and organic decorations, after a delay. "
                                                                                                                                  "Automatically disabled on maps with 200 or more monsters."),
                                                      choice("decoration_insects", "Corpse insects", &s.decorationInsects, {"Off", "Flies", "Flies and worms"}, {0, 1, 2}, "Flies may circle corpses or hanging and impaled remains. Worms crawl only over settled ground-level remains.", [](const Settings &d)
                                                             { return d.decorationAmbience != 0; }),
                                                      choice("decoration_delay", "Decay delay", &s.decorationDelay, {"Short", "Normal", "Long"}, {0, 1, 2}, "Random delay after monster death (or from level start for placed decorations): "
                                                                                                                                                            "Normal is 15-30 seconds for flies and 30-60 for worms.",
                                                             [](const Settings &d)
                                                             { return d.decorationAmbience != 0 && d.decorationInsects != 0; }),
                                                      check("corpse_decomposition", "Corpse decomposition", &s.corpseDecomposition, "Dried and discolored death artwork for selected Zombieman, Shotgun Guy, Imp, Pinky, Mancubus, "
                                                                                                                                    "Cacodemon, Hell Knight and Baron corpses. Spectre and Chaingunner are excluded. "
                                                                                                                                    "At Stage 2, selected corpses lose scavengers and associated blood pools. "
                                                                                                                                    "Zombiemen, Shotgun Guys, Imps and Pinkies can eventually become putrid remains. "
                                                                                                                                    "Independent of insects, disabled at 200 or more monsters, cosmetic only.",
                                                            [](const Settings &d)
                                                            { return d.accelerated != 0; }),
                                                      choice("corpse_decay_delay", "Decomposition begins after", &s.corpseDecayDelay, {"2 minutes", "5 minutes", "8 minutes", "10 minutes"}, {2, 5, 8, 10}, "Gameplay minutes after a corpse is detected in the map-wide scan. "
                                                                                                                                                                                                            "Stages 2 and 3 follow after 45 and 120 seconds. Putrid remains appear after 180 seconds where supported. "
                                                                                                                                                                                                            "Age resets after loading a save or changing maps.",
                                                             [](const Settings &d)
                                                             { return d.accelerated != 0 && d.corpseDecomposition != 0; })}},
                            {"Authored episode mood", {check("authored_episodes", "Use Authored Episode Mood", &s.authored, "Applies HELLFORGE's hand-authored lighting and weather mood to supported original-game maps. "
                                                                                                                "For Knee-Deep in the Dead this means a dark, rainy outdoor mood, a hidden sun and lit interiors shining outward through windows. "
                                                                                                                "This controls the authored map mood; themed atmosphere particles are selected separately below. It also gates automatic authored-profile detection. "
                                                                                                                "Custom WAD maps do not receive this authored mood; use Follow active SKY1/2/3 or a manual profile to opt them in.",
                                                         hasAuthored)}},
                            {"Themed atmosphere", {choice("episode_atmosphere", "Themed Atmosphere Profile", &s.episodeAtmosphere, {"Off", "Authored profile (automatic)", "Inferno (manual)", "Deimos (manual)", "Follow active SKY1/2/3", "Starport duststorm (manual)", "Burning City (manual)", "Blood Hell (manual)"}, {0, 1, 2, 3, 4, 5, 6, 7}, "Selects the environmental theme used by supported maps. Profiles add their own atmospheric presentation: Inferno ash and embers; "
                                                                                                                                                                                                                                                                                                                                   "Deimos windblown ice and dust; Starport sand and grit; Burning City smoke and ash; Blood Hell crimson droplets, cinders and haze. "
                                                                                                                                                                                                                                                                                                                                   "Authored profile (automatic) follows supported original-game episode/sky authoring when Use Authored Episode Mood is enabled. Follow active SKY1/2/3 explicitly opts custom WAD skies in; manual profiles also allow explicit selection. "
                                                                                                                                                                                                                                                                                                                                   "Off disables profile-driven atmospheric particles, precipitation, fog/haze and other profile-specific rendering, but does not disable independent Thunder & Lightning effects.",
                                                         [](const Settings &d)
                                                         { return d.accelerated != 0; }),
                                                  choice("episode_particles", "Themed Particle Density", &s.episodeParticles, {"Low", "Normal", "High"}, {0, 1, 2}, "Sets the bounded particle budgets for the selected profile. Inferno ash/embers: 48/12, 96/24, 128/32; Deimos ice/dust: 180/80, 320/144, 480/220; "
                                                                                                                                                                         "Starport fine sand/heavy grit: 80/16, 128/24, 160/32; "
                                                                                                                                                                         "Burning City smoke/ash: 16/24, 28/40, 40/56; "
                                                                                                                                                                         "Blood Hell droplets/embers: 64/12, 96/24, 120/32. "
                                                                                                                                                                         "Only open-sky sectors and swept sky-exposed paths are eligible.",
                                                         [](const Settings &d)
                                                         { return d.accelerated != 0 && d.episodeAtmosphere != 0; }),
                                                  choice("deimos_fog", "Deimos blizzard visibility", &s.deimosFog, {"Off", "Light", "Heavy", "Whiteout"}, {0, 1, 2, 3}, "Deimos-only outdoor distance fog. Light preserves distant detail; Heavy brings fog into the ice field; "
                                                                                                                                                                        "Whiteout sharply reduces outdoor sight lines. Does not change gameplay detection or enclosed-room fog. "
                                                                                                                                                                        "Requires Fog enabled. Independent of ice-particle density.",
                                                         [](const Settings &d)
                                                         { return d.accelerated != 0 && d.episodeAtmosphere != 0 && d.fog != 0; }),
                                                  check("episode_lightning", "Themed Episode Lightning", &s.episodeLightning, "Uses episode-specific lightning presentation: crimson in Inferno and Blood Hell, pale electric blue-white in Deimos. "
                                                                                                                              "Can enable dry thunderstorms on recognized Inferno, Deimos and Blood Hell maps. It remains available when Themed Atmosphere Profile is Off; "
                                                                                                                              "automatic stock-map identity uses Use Authored Episode Mood, while custom WADs need Follow active SKY1/2/3 or a manual profile.",
                                                        [](const Settings &d)
                                                        { return d.accelerated != 0; }),
                                                  check("inferno_tree_strikes", "Hell tree lightning strikes", &s.infernoTreeStrikes, "Lightning descends to the crown of eligible original outdoor dead trees (TRE1 or TRE2), then discharges down the trunk. "
                                                                                                                                      "Each strike replaces ordinary thunder with the close recording and has a 20% chance to ignite a 24-second cosmetic fire with drifting embers. "
                                                                                                                                      "Burned-out trees remain charcoal-dark until the level resets (up to 64 tracked). No actor damage or gameplay changes. "
                                                                                                                                      "Available on recognized Inferno or Blood Hell maps even when Themed Atmosphere Profile is Off. Automatic stock-map identity uses Use Authored Episode Mood. "
                                                                                                                                      "Requires Themed Episode Lightning, Thunderstorms and Visible lightning bolts.",
                                                        [](const Settings &d)
                                                        { return d.accelerated != 0 && d.episodeLightning != 0 &&
                                                                 d.stormMode != 0 && d.stormBolts != 0; }),
                                                  check("inferno_corpse_strikes", "Hell lightning resurrection", &s.infernoCorpseStrikes, "Lightning can raise a fallen monster under open sky in Inferno or Blood Hell. Requires Themed Episode Lightning, Thunderstorms and Visible lightning bolts.",
                                                        [](const Settings &d) { return d.accelerated && d.episodeLightning && d.stormMode && d.stormBolts; }),
                                                  check("storm_pixel_fire", "Enhanced Burning Wood", &s.stormPixelFire, "Burning trees use the enhanced pixel flames, glowing embers, smoke and charcoal presentation. Requires eligible Hell tree strikes.", [](const Settings &d)
                                                        { return d.accelerated && d.episodeLightning && d.stormMode &&
                                                                 d.stormBolts && d.infernoTreeStrikes; }),
                                                  choice("atmospheric_clock", "Atmospheric cycle", &s.atmosphericClock, {"Off - authored", "Dynamic day and night", "Real-world local time"}, {0, 1, 2}, "Optional natural-light cycle on recognized skies. Keeps celestial direction fixed, existing weather and artificial sources independent.", accelerated),
                                                  slider("atmospheric_cycle_minutes", "Full day duration (minutes)", &s.atmosphericCycleMinutes, 6, 60, 3, "Active gameplay minutes per complete day. Starts at noon and continues across maps during the running session.", [](const Settings &d){return d.accelerated && d.atmosphericClock==1;}),
                                                  choice("weather", "Rain", &s.weather, {"Never", "Authored episode rain", "Always", "Dynamic weather"}, {0, 1, 2, 3}, "Rain falls under the sky in streaks of whole pixels and splashes where it lands; drops gather and run down "
                                                                                                                                             "the outside of window glass, the ground darkens as it soaks, and you hear it. Authored episode rain follows the map's authored mood (DOOM's first episode). "
                                                                                                                                             "Always: on every map. Dynamic: weather fronts during play or on map entry in Phobos, Starport and Burning City. Other skies retain authored rain. Through a broken window the wind "
                                                                                                                                             "blows the rain in, and the floor and wall beneath it get wet."),
                                                  choice("rain_detail", "Rain detail", &s.rainDetail, {"Performance", "Balanced", "Immersive"}, {0, 1, 2}, "Bounded CPU and geometry cost. Sets distant rain density and nearby puddle, runoff and drip budgets. Blood washout is independent.", [](const Settings &d)
                                                         { return d.accelerated && d.weather; }),
                                                  check("rain_puddles", "Dynamic rain puddles", &s.rainPuddles, "Standing water collects on supported floors, with irregular edges, environmental sheen and impact ripples.", [](const Settings &d)
                                                        { return d.accelerated && d.weather; }),
                                                  check("rain_runoff", "Water runoff", &s.rainRunoff, "Fine surface-aligned streams follow wet steps, ledges and exposed roof lips. Blood Hell uses independent crimson runoff; no combat blood decals.", [](const Settings &d)
                                                        { return d.accelerated && (d.weather || d.episodeAtmosphere); }),
                                                  check("rain_dripping", "Window and ceiling dripping", &s.rainDripping, "Fine droplets from rain-soaked sills, ceiling cracks and exposed roof openings. Roof-edge blood rain uses separate cosmetic drainage.", [](const Settings &d)
                                                        { return d.accelerated && (d.weather || d.episodeAtmosphere); }),
                                                  check("weather_penetration", "Environmental penetration", &s.weatherPenetration, "Rain, wind and dust can enter through valid openings. Works without Window Glass. Intact glass blocks incoming weather.", [](const Settings &d)
                                                        { return d.accelerated && (d.weather || d.outdoorWind || d.episodeAtmosphere); }),
                                                  choice("storm_mode", "Thunderstorms", &s.stormMode, {"Off", "Subtle", "Normal", "Dramatic"}, {0, 1, 2, 3}, "Optional lightning and delayed close, medium or distant thunder with active rain, "
                                                                                                                                                             "or on a recognized dry Inferno, Deimos or Blood Hell map with Themed Episode Lightning. Themed Atmosphere Profile may be Off when Use Authored Episode Mood is enabled; Rain=Never stays dry.",
                                                         [](const Settings &d)
                                                         { return d.accelerated != 0 && (d.weather != 0 || d.episodeLightning != 0); }),
                                                  check("storm_strong_flashes", "Allow strong lightning flashes", &s.stormStrongFlashes, "Off limits the intensity of sky flashes and local lightning illumination.", [](const Settings &d)
                                                        { return d.accelerated != 0 && d.stormMode != 0 && (d.weather != 0 || d.episodeLightning != 0); }),
                                                  check("storm_bolts", "Visible lightning bolts", &s.stormBolts, "Procedural branching lightning in the sky and crown strikes on eligible trees. "
                                                                                                                 "Disable to retain diffuse flashes and thunder without visible forks.",
                                                        [](const Settings &d)
                                                        { return d.accelerated != 0 && d.stormMode != 0 && (d.weather != 0 || d.episodeLightning != 0); }),
                                                  check("storm_layered_lightning", "Layered mountain lightning", &s.stormLayeredLightning, "Places lightning between supported mountain layers.", [](const Settings &d)
                                                        { return d.accelerated && d.stormMode && d.stormBolts &&
                                                                 (d.weather || d.episodeLightning); }),
                                                  check("storm_environmental_light", "Environmental lightning illumination", &s.stormEnvironmentalLight, "Flashes light exposed surfaces and reach interiors through nearby openings.", [](const Settings &d)
                                                        { return d.accelerated && d.stormMode &&
                                                                 (d.weather || d.episodeLightning); }),
                                                  check("storm_atmosphere", "Advanced storm atmosphere", &s.stormAtmosphere, "Rainy thunderstorms build and fade with storm fronts, wind gusts, distant rain curtains and outdoor haze. "
                                                                                                                             "Storm wind sets the gust range. Dry episodes remain dry.",
                                                        [](const Settings &d)
                                                        { return d.accelerated != 0 && d.weather != 0 && d.stormMode != 0; }),
                                                  choice("storm_wind_mode", "Storm wind", &s.stormWindMode, {"Classic", "Dynamic", "Aggressive"}, {0, 1, 2}, "Varies wind speed and direction during rainy storms. Aggressive allows stronger gusts.", [](const Settings &d)
                                                         { return d.accelerated && d.weather && d.stormMode && d.stormAtmosphere; }),
                                                  slider("storm_volume", "Thunder volume", &s.stormVolume, 0, 100, 5, "Thunder level, in percent. The standard sound-effects volume remains authoritative.", [](const Settings &d)
                                                         { return d.accelerated != 0 && d.stormMode != 0 && (d.weather != 0 || d.episodeLightning != 0); }),
                                                  check("worn_plates", "Worn plates", &s.wornPlates, "Plain metal plates show years of use: grime packed into their seams, dull blotches, boot scuffs low down, "
                                                                                                     "and a duller sheen. Only on plates that are otherwise blank, such as the fronts of DOOM's computer desks."),
                                                  check("window_streaks", "Window streaks", &s.windowStreaks, "Rain has run down the outside walls below windows for years: dark ragged streaks from the sill, rusty on "
                                                                                                              "metal. Inside they start once rain blows in through a broken pane. Needs window glass.",
                                                        hasGlass)}},

                            {"Liquids", {choice("immersive_liquids", "Immersive liquid materials", &s.liquidMaterialQuality, {"Off", "Performance", "Balanced", "High"}, {0,1,2,3}, "Layered material relief, independent currents, wetness and internal glow. Off restores original rendering.", accelerated),
                                         slider("liquid_material_depth", "Apparent liquid depth", &s.liquidMaterialDepth, 0, 1, 0.1, "Controls optical subsurface displacement and raised material relief. Strongest in Balanced and High.", [](const Settings &d){return d.accelerated&&d.liquidMaterialQuality>=2;}),
                                         slider("liquid_material_motion", "Liquid surface movement", &s.liquidMaterialMotion, 0, 1, 0.1, "Controls procedural waves and current speed. Zero freezes new currents; static material relief remains. Original WAD animation and gameplay are unchanged.", [](const Settings &d){return d.accelerated&&d.liquidMaterialQuality>0;}),
                                         check("reflections", "Reflections", &s.reflections, "Mirror the scene in nearby water; renders the view a second time at half resolution."), check("retro_reflections", "Retro reflections (PS1 style)", &s.retroReflections, "Eighth resolution, hard pixels, Doom palette colors and a stepped wobble.", [](const Settings &d)
                                                                                                                                                                                            { return d.reflections != 0; }),
                                         check("caustics", "Caustics", &s.caustics, "Rippling light from eligible liquid floors on nearby walls. Opaque SLIME and BLOOD flats are excluded; water, nukage and lava remain eligible."), check("ceiling_caustics", "Caustics on ceilings", &s.ceilingCaustics, "The ripples also play on ceilings above eligible liquid floors; SLIME and BLOOD are excluded.", [](const Settings &d)
                                                                                                                                                                                                                             { return d.caustics != 0; }),
                                         check("caustics_computed", "Computed caustics", &s.causticsComputed, "The light the eligible liquid's waves actually gather, worked out from its flat when the level loads or caustics are enabled: soft near the liquid, "
                                                                                                              "sharp lines about 40 units up, broader above. Off shows the flat's own bright streaks.",
                                               [](const Settings &d)
                                               { return d.caustics != 0; }),
                                         check("caustics_grow", "Caustics grow with distance", &s.causticsGrow, "The shapes widen from 2 to 4 units per pixel the farther the light travels from the liquid; off keeps one unit per pixel like the floor.", [](const Settings &d)
                                               { return d.caustics != 0; }),
                                         check("caustics_angle", "Flashlight reflection angle", &s.causticsAngle, "A liquid surface reflects more of the beam the flatter it strikes: aiming across a pool lights the walls, aiming straight down barely does.", [](const Settings &d)
                                               { return d.caustics != 0; }),
                                         check("caustics_sway", "Caustic sway", &s.causticsSway, "The pattern sways with the wave slope, more the higher up the wall, like light dancing under a bridge.", [](const Settings &d)
                                               { return d.caustics != 0; }),
                                         check("caustics_sprites", "Caustics on monsters and things", &s.causticsSprites, "Monsters, items and decorations near eligible liquid floors catch the ripples too, in their own colors; SLIME and BLOOD are excluded.", [](const Settings &d)
                                               { return d.caustics != 0; }),
                                         check("caustics_shots", "Caustics from shots", &s.causticsShots, "Muzzle flashes and projectiles over liquids throw brief ripples on the walls around them, like the flashlight. Subtle next to their direct light.", [](const Settings &d)
                                               { return d.caustics != 0; }),
                                         check("damp_shores", "Damp shores", &s.dampShores, "Walls and banks just above water, nukage, slime and blood turn darker and damp up to a ragged line, "
                                                                                            "a little stained by the liquid. Lava stays dry."),
                                         check("glow_edges", "Glowing liquid edges", &s.glowEdges, "Walls running straight into nukage, slime or lava take the glowing strip the game paints on its own edge textures, "
                                                                                                   "like the NUKE24 steps, instead of only the walls a mapper gave that texture."),
                                         check("shore_ripples", "Shore ripples", &s.shoreRipples, "Liquids ripple where they meet walls, like the splash rings running along the shore: quick thin lines on water, "
                                                                                                  "slow broad ones on nukage and slime, slow glowing ones on lava, a still dark line on blood."),
                                         check("liquid_projectile_impacts", "Liquid projectile bursts", &s.liquidProjectileImpacts, "Projectiles hitting liquid throw colored spray and wall drips instead of a fireball. Rockets make large plumes; other projectiles make smaller splashes. Requires Splashes.", [](const Settings &d)
                                               { return d.splashes != 0; }),
                                         check("splashes", "Splashes", &s.splashes, "Ripple rings where things land, wade or are shot in liquids, and spouts where shots and projectiles hit them. "
                                                                                    "Things standing in liquids sink in, and blood and slime bubble. Acid and lava bubbling have separate controls."),
                                         check("texture_acid_bubbles", "Acid bubbles", &s.textureAcidBubbles, "Animated acid bubbles rise and pop, throwing droplets and expanding ripples."), check("texture_lava_bubbles", "Lava bubbles", &s.textureLavaBubbles, "Slow molten bubbles rise and burst, leaving broad glowing ripples.")}}}},
            {"Sound", {{"Music", {choice("music_device", "Music", &s.musicDevice,
#ifdef __APPLE__
                                         {"SoundFont", "OPL (FM)", "Mac synthesizer"}, {0, 1, 2},
#else
                                         {"SoundFont", "OPL (FM)"}, {0, 1},
#endif
                                         "SoundFont plays sampled General MIDI instruments, close to the Roland Sound Canvas the music was written on. "
                                         "OPL is the FM synthesis of DOS sound cards, with DOOM's own instrument set. "
                                         "A .sf2 bank put in the soundfonts folder beside doom.cfg replaces the bundled one.")}},
                       {"Effects", {choice("sfx_resampling", "Sample playback", &s.sfxResampling, {"Original", "Smooth", "Clean"}, {0, 1, 2}, "DOOM's effects are 11 kHz samples. Original holds each sample, raw and gritty, with a bright sizzle on top. "
                                                                                                                                              "Smooth blends between samples and keeps some edge. Clean filters the sizzle out entirely."),
                                    slider("sfx_treble", "Made-up treble", &s.sfxTreble, 0, 2, 0.25, "With Smooth or Clean, treble the samples never had is made up from their own top end as they play: "
                                                                                                     "overtones for tones, finer hiss for shots and blasts, without the metallic ring of held samples. "
                                                                                                     "At 100% about as bright as Original.",
                                           [](const Settings &d)
                                           { return d.sfxResampling != 0; }, {"Off", "25%", "50%", "75%", "100%", "125%", "150%", "175%", "200%"})}},
                       {"Made-up sounds", {check("made_impacts", "Sparks, dying lights and glass", &s.madeImpacts, "Sounds DOOM never had, made at startup in its own 8-bit style: machinery crackles where it is shot, "
                                                                                                                   "a lamp sputters out or a screen dies in static, and windows break."),
                                           choice("glass_sound", "Breaking glass", &s.glassSound, {"Shatter", "Fracture"}, {0, 1}, "Shatter: a hard crack, pieces rattling as the pane comes apart, a rush of splinters and the shards falling. "
                                                                                                                                   "Fracture: a crack front branching through the pane, hundreds of tiny cracks ringing the pieces they leave.",
                                                  [](const Settings &d)
                                                  { return d.madeImpacts != 0; }),
                                           check("footsteps", "Footsteps and splashes", &s.footsteps, "Your steps sound by what the floor is: stone, metal, wood, grass and carpet. In water you splash, "
                                                                                                      "in nukage, slime, blood and lava it gloops, and monsters wading through liquids splash too. "
                                                                                                      "Monsters on dry floors stay as silent as ever."),
                                           check("ambience", "Ambience", &s.ambience, "Lamps, door lights and computers hum, nukage and blood bubble, lava rumbles, fire crackles, water drips and wind blows "
                                                                                      "under the sky, heard dull through window glass until it is shot, where the map shows them. Only near ones are heard; "
                                                                                      "steady lamps barely, flickering ones buzz with their light, and shot-out fixtures go quiet. "
                                                                                      "Loud effects push it down for a moment."),
                                           check("living_acoustics", "Living Acoustics", &s.livingAcoustics, "Add profile OGG files to the LivingAcoustics folder and restart to enable these sounds.", [](const Settings &d){return d.ambience!=0 && Game_WadKind()==DOOM_WAD_DOOM && anyLivingProfileAvailable();}),
                                           slider("living_acoustics_volume", "Living Acoustics volume", &s.livingAcousticsVolume, 0, 1.5, .05, "Additional environmental layers, relative to ambience volume.", [](const Settings &d){return d.ambience && d.livingAcoustics && Game_WadKind()==DOOM_WAD_DOOM && anyLivingProfileAvailable();}),
                                           check("living_cavern", "Cavern acoustics", &s.livingCavern, "Resonant drips near enclosed rock surfaces.", [](const Settings &d){return d.ambience && d.livingAcoustics && Game_WadKind()==DOOM_WAD_DOOM && livingProfileAvailable(AMBIENT_CAVERN);}),
                                           check("living_organic", "Organic ambience", &s.livingOrganic, "Subtle organic pulses near flesh surfaces.", [](const Settings &d){return d.ambience && d.livingAcoustics && Game_WadKind()==DOOM_WAD_DOOM && livingProfileAvailable(AMBIENT_ORGANIC);}),
                                           check("living_infernal", "Infernal ambience", &s.livingInfernal, "Low atmospheric tones near demonic marble.", [](const Settings &d){return d.ambience && d.livingAcoustics && Game_WadKind()==DOOM_WAD_DOOM && livingProfileAvailable(AMBIENT_INFERNAL);}),
                                           check("living_radioactive", "Radioactive detail", &s.livingRadioactive, "Sparse Geiger-like ticks near nukage.", [](const Settings &d){return d.ambience && d.livingAcoustics && Game_WadKind()==DOOM_WAD_DOOM && livingProfileAvailable(AMBIENT_RADIOACTIVE);}),
                                           check("living_electrical", "Electrical resonance", &s.livingElectrical, "Additional machine resonance near active computer surfaces.", [](const Settings &d){return d.ambience && d.livingAcoustics && Game_WadKind()==DOOM_WAD_DOOM && livingProfileAvailable(AMBIENT_ELECTRICAL);}),
                                           check("dynamic_wind_ambience", "Dynamic wind ambience", &s.dynamicWindAmbience, "Quiet wind intervals and smoothly changing gusts. Rain increases wind loudness. Off restores the original constant wind field.", [](const Settings &d){return d.ambience!=0;}),
                                           check("hidden_machinery", "Machinery behind walls", &s.hiddenMachinery, "Occasional muffled pipes, vents and machinery during quiet moments."), check("adjacent_reverb", "Echoes from adjoining halls", &s.adjacentReverb, "Hear larger halls through nearby openings. Requires room acoustics."), check("alternative_computer_sounds", "Alternative computer sounds", &s.alternativeComputerSounds, "Computers use a narrow machine hum, hard-drive seeks and relay chatter as an alternative to their original bleeps.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                                    { return d.ambience != 0; }),
                                           slider("ambience_amount", "Ambience volume", &s.ambienceAmount, 0.25, 2, 0.25, "How loud the ambience is next to the effects.", [](const Settings &d)
                                                  { return d.ambience != 0; }, {"25%", "50%", "75%", "100%", "125%", "150%", "175%", "200%"})}},
                       {"Rooms", {check("near_miss_sounds", "Near-miss bullet sounds", &s.nearMissSounds, "Distant enemy bullets whizz when they pass close without hitting you."), check("room_acoustics", "Room acoustics", &s.roomAcoustics, "Sounds echo off the walls around you and ring on in a tail measured from the room: corridors slap back, "
                                                                                                                                                                                                                                                "big metal halls boom, wooden rooms stay dull and the outdoors almost dry."),
                                  slider("reverb_amount", "Echo and reverb", &s.reverbAmount, 0.25, 2, 0.25, "How loud the echoes and the tail are next to the sound itself.", [](const Settings &d)
                                         { return d.roomAcoustics != 0; }, {"25%", "50%", "75%", "100%", "125%", "150%", "175%", "200%"})}},
                       {"Hearing", {check("muffle_walls", "Muffled behind walls", &s.muffleWalls, "Sounds you can't see come through muffled, the more the longer their way round through the map's openings, "
                                                                                                  "more through closed doors and window glass, most through solid walls. Walls take their treble, not their loudness."),
                                    check("muffle_distance", "Duller with distance", &s.muffleDistance, "Far sounds lose their treble, the way they do through air."), check("natural_falloff", "Natural distance falloff", &s.naturalFalloff, "Far sounds fade the way they do in air, losing half their strength each time the distance doubles, "
                                                                                                                                                                                                                                               "so a monster across the room sounds across the room. Gunfire and blasts carry farther, faint and dull. "
                                                                                                                                                                                                                                               "Off: DOOM's straight fade, still loud at mid range.",
                                                                                                                                                                             hasFalloff)}}}},
            {"Performance", {{"Monster visibility", {check("ambush_sight_reuse", "Ambush sight reuse", &s.ambushSightReuse, "Reduce redundant monster visibility checks without changing hearing, activation or reactions. Works with destructible maps. Disabled during demos and multiplayer.")}}, {"Sprite preparation", {check("sprite_frustum_filter", "Conservative sprite filtering", &s.spriteFiltering, "Skips off-camera sprite work only when artwork and shadow bounds are safely outside view. Mirrors, reflections, flashlight silhouettes and uncertain effects keep normal rendering. Monster simulation is unchanged.", [](const Settings &d)
                                                                                                                                                                                                                                                                                                                                   { return d.accelerated != 0; })}},
                             {"Cheaper light work", {check("bake_only_lights", "Bake-only static lights", &s.bakeOnlyLights, "Torches, lamps and glowing textures stop costing per-frame light work: their flicker, bump detail and gloss come from the bake, "
                                                                                                                             "and lava and nukage pools glow as one light each. Shots, explosions and the flashlight stay dynamic. Changing it re-bakes the level.",
                                                           [](const Settings &d)
                                                           { return d.bakedLights != 0; }),
                                                     check("grid_sprite_light", "Grid lighting for monsters", &s.gridSpriteLight, "Monsters and items take static light, and the light their shadow falls from, from a grid baked at level load "
                                                                                                                                  "instead of tracing rays every frame.",
                                                           [](const Settings &d)
                                                           { return d.bakedLights != 0; }),
                                                     check("unoccluded_surface_lights", "Unblocked glowing-texture light", &s.unoccludedSurfaceLights, "Light from lamp strips and glowing flats skips the wall tests per pixel. Cheaper near light panels, "
                                                                                                                                                       "but their highlights can show on shiny surfaces through walls.",
                                                           [](const Settings &d)
                                                           { return d.emissive != 0 && d.bakeOnlyLights == 0; }),
                                                     check("fewer_surface_lights", "Fewer glowing-texture lights", &s.fewerSurfaceLights, "Only the 8 nearest lamp strips and glowing flats light their surroundings per pixel, not 24. Cheaper in rooms "
                                                                                                                                          "full of light panels; farther ones keep their baked glow but lose their moving highlights.",
                                                           [](const Settings &d)
                                                           { return d.emissive != 0 && d.bakeOnlyLights == 0; })}}}}};
        // The weapon menu is generated from the same native module registry.
        OptionSection weaponModules{"Availability", {check("wcf_enabled", "Enable weapon categories", &s.wcfEnabled,
            "Single-player Doom; optional weapon modules share the existing native slots and ammunition. Enable before collecting map weapon pickups.", accelerated)}};
        for(unsigned id=1;id<32;++id)if(const auto *module=P_WcfDefinition(id))
            weaponModules.options.push_back(check(module->settingKey,module->menuTitle,&s.wcfModules[id],module->help,
                [](const Settings &d){return d.accelerated&&d.wcfEnabled;}));
        weaponModules.options.push_back(check("wcf_arcwire_flight_disruption", "ArcWire Flight Disruption", &s.arcWireFlightDisruption,
            "ArcWire permanently grounds surviving Cacodemons and Pain Elementals above damaging lava or acid. Requires Monster Environmental Damage. Resurrection restores flight. Single-player only.",
            [](const Settings &d){return d.accelerated&&d.wcfEnabled&&d.wcfModules[7]&&d.monsterEnvironmentDamage;}));
        weaponModules.options.push_back(slider("wcf_pickup_chance","Alternative map pickups (%)",&s.wcfPickupChance,0,100,1,
            "Stable map-placement conversion; applies to uncollected original weapon pickups. Stock monster drops unchanged.",
            [](const Settings &d){return d.accelerated&&d.wcfEnabled;}));
        weaponModules.options.push_back(slider("wcf_dual_backpack_chance","Dual Berettas backpack chance (%)",&s.wcfBackpackChance,0,100,1,
            "Independent deterministic backpack bonus.",[](const Settings &d){return d.accelerated&&d.wcfEnabled;}));
        weaponModules.options.push_back(choice("wcf_sniper_zoom","Sniper magnification",&s.wcfSniperZoom,{"4x","6x"},{4,6},
            "Right mouse toggles the optic; scope lowers for bolt operation.",[](const Settings &d){return d.accelerated&&d.wcfEnabled;}));
        tabs.push_back({"Weapon Categories", {std::move(weaponModules)}});
        // Independent pages use the existing tab navigation, persistence and draft.
        auto allowed = +[](const Settings &) -> bool
        { return !netgame && !demoplayback && !demorecording && !arcade_active; };
        auto &e = s.encounter;
        tabs.push_back({"ENCOUNTER DIRECTOR", {{"Single-player encounter controls", {check("encounter_director_enabled", "Enable Encounter Director", &e.enabled, "Master control for all four modules. Default off. Active streaming drains pending originals at its bounded tic budget when disabled; live originals are never deleted. Network games/demos bypass.", allowed), check("encounter_randomize_monsters", "Initial Monster Randomization", &e.monsters, "One-for-one original monsters at map start. Enable before starting/restarting a map. Population and protected encounters are preserved.", allowed), check("encounter_reinforcements_enabled", "Dynamic Reinforcements", &e.reinforcements, "Adds bounded, out-of-sight monsters at original map spawn locations. May be enabled during play. This adds monsters; it does not stream or reduce the original population.", allowed), check("encounter_randomize_items", "Item Randomization", &e.items, "One-for-one original pickups at map start, using independent category pools. Keys and unknown progression items remain intact.", allowed), check("", "Original Monster Streaming", &e.stream, "Fourth independent module. Configure on ED Population. Apply before restarting the map; remote dormant monsters cannot wake until activated.", allowed)}}}});
        tabs.push_back({"ED Monsters", {{"MONSTER RANDOMIZATION - next map", {check("", "Enable Monster Randomization", &e.monsters, "Also requires the master Encounter Director switch. Applies once before the first simulation tic of a new map.", allowed), slider("encounter_randomization_strength", "Randomization Strength (%)", &e.strength, 0, 100, 1, "Probability and threat breadth of eligible substitutions; never changes original monster count.", allowed), choice("encounter_preserve_bosses", "Preserve Bosses", &e.bossProtection, {"Off", "Bosses", "Strict"}, {0, 1, 2}, "Strict also preserves minibosses. Progression/boss-death actors, unique and unrecognized scripted actors are always protected.", allowed), check("encounter_threat_weighted", "Threat-Weighted Selection", &e.weighted, "Prefer similar threat costs. Flying/ground and kill-count compatibility restrictions always apply.", allowed)}}, {"Original population and progression are always protected", {}}}});
        tabs.push_back({"ED Reinforcements", {{"DYNAMIC REINFORCEMENTS", {check("", "Enable Reinforcements", &e.reinforcements, "Requires Encounter Director. Limits apply to additional monsters, not original map monsters.", allowed), slider("encounter_min_spawn_distance", "Minimum Spawn Distance", &e.minDistance, 64, 8191, 1, "World units from every living player. Applied maximum is always greater than minimum.", allowed), slider("encounter_max_spawn_distance", "Maximum Spawn Distance", &e.maxDistance, 65, 8192, 1, "World units from every living player. Cheap distance rejection precedes line-of-sight work.", allowed), slider("encounter_min_group_size", "Minimum Group Size", &e.minGroup, 1, 16, 1, "Desired group minimum; blocked locations, adaptive pacing and hard budgets may produce a smaller group.", allowed), slider("encounter_max_group_size", "Maximum Group Size", &e.maxGroup, 1, 16, 1, "Hard upper bound per reinforcement event.", allowed), slider("encounter_min_spawn_interval", "Minimum Interval (seconds)", &e.minInterval, 5, 600, 1, "Simulation time between events; pauses and menus do not advance it.", allowed), slider("encounter_max_spawn_interval", "Maximum Interval (seconds)", &e.maxInterval, 5, 600, 1, "Next interval is independently selected with the director random stream.", allowed), slider("encounter_max_active_additional", "Maximum Active Additional", &e.maxActive, 1, 64, 1, "Living director monsters allowed before more may spawn. Original monsters are never removed.", allowed), slider("encounter_max_total_additional", "Maximum Additional per Map", &e.maxTotal, 1, 256, 1, "Lifetime number issued this map. Killing monsters or toggling the director never resets this budget.", allowed), slider("encounter_max_threat", "Maximum Additional Threat", &e.maxThreat, 1, 256, 1, "Threat budget for living additional monsters; heavy monsters cost more than Imps.", allowed), check("encounter_no_spawns_behind", "No Spawns Behind Player", &e.noBehind, "Uses movement direction above one unit/tic, otherwise facing. A candidate must be in the forward half-plane.", allowed), check("encounter_adaptive_pacing", "Adaptive Reinforcement Pacing", &e.adaptive, "Low health/armor increases delays and reduces group/threat budgets; severe distress pauses reinforcements.", allowed), check("encounter_pause_for_boss", "Pause During Boss Encounters", &e.pauseBoss, "Suspend additions around a living boss with an active target.", allowed)}}, {"Never spawn in player LOS - mandatory", {}}}});
        tabs.push_back({"ED Items", {{"ITEM RANDOMIZER - next map", {check("", "Enable Item Randomization", &e.items, "Requires Encounter Director and independently selected categories. Original item count is preserved.", allowed), check("encounter_randomize_ammo", "Randomize Ammo", &e.ammo, "Separate ammo-family pools preserve weapon/ammo compatibility.", allowed), check("encounter_randomize_armor", "Randomize Armor", &e.armor, "Replace eligible armor only with available armor classes.", allowed), check("encounter_randomize_health", "Randomize Health", &e.health, "Replace eligible health pickups only within the health pool.", allowed), check("encounter_randomize_powerups", "Randomize Powerups", &e.powerups, "Compatible powerups only. Suits, invulnerability, berserk and unknown objective effects remain protected.", allowed), check("encounter_randomize_weapons", "Randomize Weapons", &e.weapons, "Conservative ammo/progression tiers; retain at least one of each original weapon class.", allowed), check("encounter_randomize_custom_inventory", "Randomize Custom Inventory", &e.customInventory, "Custom inventory randomization may produce unpredictable results with gameplay mods. Only compatible and explicitly safe inventory classes will be randomized. Unknown classes stay unchanged.", allowed), check("encounter_exclude_counted_items", "Exclude Counted Items", &e.excludeCounted, "Protect MF_COUNTITEM pickups from substitutions by default.", allowed), slider("encounter_item_coverage", "Item Randomization Coverage (%)", &e.coverage, 0, 100, 1, "Percentage of eligible original placements considered. No items are added or deleted.", allowed)}}, {"Keys, quest items and progression are always protected", {}}}});
        auto packs = +[](const Settings &d) -> bool
        { return !netgame && !demoplayback && !demorecording && !arcade_active && d.encounter.streamPolicy != 0; };
        auto unavailable = +[](const Settings &) -> bool
        { return false; };
        auto initialCount = +[](const Settings &d) -> bool
        { return !netgame && !demoplayback && !demorecording && !arcade_active && d.encounter.initialBudgetMode == 0; };
        auto initialPercent = +[](const Settings &d) -> bool
        { return !netgame && !demoplayback && !demorecording && !arcade_active && d.encounter.initialBudgetMode == 1; };
        tabs.push_back({"ED Population", {{"ORIGINAL MONSTERS - next map/restart", {check("encounter_stream_original_monsters", "Original Monster Streaming", &e.stream, "Requires Director. Default off. Performance changes encounters: dormant originals cannot hear shots or fight. Apply budget and safety mode before map restart. Master off uses a bounded drain.", allowed), choice("encounter_stream_initial_budget_mode", "Initial Budget Type", &e.initialBudgetMode, {"Count", "Percent"}, {0, 1}, "Next map/restart. Count filtered original monsters, not THINGS, replacements or reinforcements.", allowed), slider("encounter_stream_initial_count", "Initial Monster Count", &e.initialMonsterCount, 0, 1000000, 100, "Desired initial originals. Clamp to filtered map population. Mandatory originals may exceed this target; nearest authored locations are selected first.", initialCount), slider("encounter_stream_initial_percent", "Initial Monster Percentage", &e.initialMonsterPercent, 1, 100, .5, "Next map: percentage of filtered original monsters, rounded up. Half-percent precision; 12.5% of 4317 is 540, not 500.", initialPercent), choice("encounter_stream_population_policy", "Population Safety Mode", &e.populationPolicy, {"Compatibility", "Performance"}, {0, 1}, "Next map. Compatibility exceeds the target without an occlusion proof. Performance stages ordinary visible monsters too: temporary absence/pop-in is possible. Never freezes gameplay.", allowed), choice("encounter_stream_policy", "Activation Policy", &e.streamPolicy, {"Proximity / Progress", "Timed Packs", "Hybrid"}, {0, 1, 2}, "Next map. Proximity responds to progress/deaths; Timed responds to its clock; Hybrid uses both. Performance never expands the budget just because a monster might be visible.", allowed), slider("encounter_stream_activate_distance", "Activation Distance", &e.activateDistance, 128, 8190, 1, "Priority range for ordinary candidates; Performance still obeys packs. Compatibility loads uncertain visible regions eagerly at map start.", allowed), slider("encounter_stream_prefetch_distance", "Prefetch Distance", &e.prefetchDistance, 129, 8191, 1, "Query nearby spatial bins and queue authored locations before approaching doors/corners.", allowed), slider("encounter_stream_max_spawns_per_tic", "Normal Spawn Budget", &e.spawnBudget, 1, 64, 1, "Default 8 attempts per tic, including master-off drain. Initial map construction is separate; Performance never adds render-driven spawns.", allowed), slider("encounter_stream_pack_size", "Spawn Pack Size", &e.packSize, 1, 64, 1, "Originals per pack; also bounded by attempts/tic. Proximity uses progress/deaths; Timed uses the interval; Hybrid uses both.", allowed), slider("encounter_stream_pack_interval", "Pack Interval (seconds)", &e.packInterval, .5, 60, .5, "Only nearby/visited/linked encounter regions enter timed packs. Credits do not accumulate into unlimited catch-up waves.", packs), slider("encounter_stream_soft_active_limit", "Soft Active Target", &e.softLimit, 1, 8192, 1, "Post-start routine packs pause at max(this value, actual initial live originals). Deaths free slots; progress can override. Never removes a living original.", allowed), check("encounter_stream_safe_stasis", "Safe Distant Stasis (unavailable)", &e.safeStasis, "Not implemented: no live monster AI, physics or combat is frozen.", unavailable), slider("encounter_stream_stasis_distance", "Stasis Distance (reserved)", &e.stasisDistance, 130, 8192, 1, "Reserved for a separately validated safe stasis implementation.", unavailable)}}}});
        std::vector<Option> advanced = {
            slider("encounter_random_seed", "Custom Random Seed", &e.seed, 0, 16777215, 1, "0 uses an automatic session/map seed; positive integers reproduce selection on the same map/settings. Applies next map.", allowed),
            slider("encounter_max_local_threat", "Maximum Local Encounter Threat", &e.maxLocalThreat, 1, 512, 1, "Nearby existing plus additional monster pressure blocks new groups when already crowded.", allowed),
            slider("encounter_max_spawn_attempts", "Maximum Attempts per Event", &e.maxAttempts, 1, 64, 1, "Bounded candidate attempts. Failure skips the event until the next normal interval.", allowed)};
        advanced.push_back(check("encounter_debug", "Display Director Debug Information", &e.debug, "Aggregate population/pack statistics in the game log once per second; no per-actor logging.", allowed));
        static const char *threatKeys[] = {"encounter_threat_zombieman", "encounter_threat_shotgun_guy", "encounter_threat_chaingunner", "encounter_threat_imp", "encounter_threat_pinky", "encounter_threat_spectre", "encounter_threat_lost_soul", "encounter_threat_cacodemon", "encounter_threat_hell_knight", "encounter_threat_baron", "encounter_threat_mancubus", "encounter_threat_arachnotron", "encounter_threat_revenant", "encounter_threat_archvile", "encounter_threat_pain_elemental", "encounter_threat_cyberdemon", "encounter_threat_spider"};
        static const char *threatNames[] = {"Zombieman threat", "Shotgun guy threat", "Chaingunner threat", "Imp threat", "Pinky threat", "Spectre threat", "Lost Soul threat", "Cacodemon threat", "Hell Knight threat", "Baron threat", "Mancubus threat", "Arachnotron threat", "Revenant threat", "Arch-vile threat", "Pain Elemental threat", "Cyberdemon threat", "Spider Mastermind threat"};
        std::vector<Option> threats;
        for (int i = 0; i < 17; ++i)
            threats.push_back(slider(threatKeys[i], threatNames[i], &e.threatCosts[i], 1, 128, 1, "Director classification/budget cost only. Does not change the monster's damage, speed, health or behavior.", allowed));
        tabs.push_back({"ED Advanced", {{"ADVANCED", std::move(advanced)}, {"Threat tuning", std::move(threats)}}});
        for (auto &tab : tabs)
            for (auto &section : tab.sections)
                for (auto &option : section.options)
                {
                    std::string key = option.key;
                    if (key == "fluid_firing_smoke" || key == "fluid_reload_smoke" || key == "fluid_hot_smoke" || key == "fluid_indoor_smoke" || key == "fluid_saw_smoke" || key == "fluid_saw_blood" || key == "fluid_idle_gestures" || key == "fluid_rocket_fire" || key == "fluid_bare_hands" || key == "fluid_fast_pistol" || key == "fluid_gloves")
                        option.enabled = [](const Settings &d)
                        { return d.fluidWeapons != 0; };
                    if (key.find("fluid_glove_") == 0 || key.find("fluid_shade_") == 0)
                        option.enabled = [](const Settings &d)
                        { return d.fluidWeapons && d.fluidGloves == 7; };
                    if (key == "through_walls" || key == "breach_doors")
                        option.enabled = [](const Settings &d)
                        { return d.breakableWalls != 0; };
                    if (key == "progressive_glass" || key == "glass_reflections" || key == "glass_quality" || key == "glass_thermal" || key == "glass_persistence" || key == "glass_acoustics")
                        option.enabled = [](const Settings &d)
                        { return d.windowGlass && hasGlass(d); };
                }
        // Keep combat controls separate from the large destruction section.
        OptionTab combat{"Combat", {}};
        for (auto &tab : tabs)
            if (std::string(tab.title) == "Effects")
            {
                tab.title = "Destruction";
                for (auto it = tab.sections.begin(); it != tab.sections.end();)
                {
                    if (std::string(it->title) == "Combat")
                    {
                        combat.sections.push_back(std::move(*it));
                        it = tab.sections.erase(it);
                    }
                    else
                        ++it;
                }
            }
        if (!combat.sections.empty())
            tabs.insert(tabs.begin() + 3, std::move(combat));
        auto key = [&](const char *name, const char *title, int *value)
        {
            Option option{};
            option.kind = OptionKind::Key;
            option.key = name;
            option.title = title;
            option.flag = value;
            option.tip = "Press Enter, then a key. Escape cancels; Delete clears. Choose an unused key. Q, F and function keys are reserved. Hold to peek; release to return to center.";
            option.enabled = [](const Settings &d)
            { return d.accelerated && d.cornerPeek; };
            return option;
        };
        const auto visorAvailable=[](const Settings &d){return d.accelerated&&d.immersiveVisor;};
        const auto equipAvailable=[](const Settings &d){return d.accelerated&&d.equipmentInventory;};
        tabs.push_back({"Abyssal",{{"Abyssal Creatures",{
            check("abyssal_enabled","Enable Abyssal Creatures",&s.abyssalCreatures,"Experimental native variants. Applies at the next map/restart; saved encounters retain their saved gameplay policy. Single-player DOOM only."),
            check("abyssal_dark_soul","DarkLostSoul (Rare)",&s.abyssalDarkSoul,"Revenants can release a rare purple Lost Soul. Applies next map.",[](const Settings &d){return d.abyssalCreatures!=0;}),
            slider("abyssal_chance","Revenant emergence chance (%)",&s.abyssalSpawnChance,0,20,1,"Chance per eligible death. Maximum three successful releases per map. Applies next map.",[](const Settings &d){return d.abyssalCreatures&&d.abyssalDarkSoul;}),
            choice("abyssal_active_limit","Maximum active DarkLostSouls",&s.abyssalActiveLimit,{"1","2","3"},{1,2,3},"Includes pending releases. Applies next map.",[](const Settings &d){return d.abyssalCreatures&&d.abyssalDarkSoul;}),
            check("abyssal_predation","Lost Soul predation",&s.abyssalPredation,"Bounded nearby searches; interruptible feeding. Applies next map."),
            check("abyssal_contact_fire","Abyssal contact fire",&s.abyssalFire,"A short, non-stacking supernatural burn. Applies next map."),
            check("abyssal_explosive_immunity","Explosive immunity",&s.abyssalImmunity,"Immune to direct rockets and concussion splash, not energy or ordinary fire. Applies next map."),
            check("abyssal_visuals","Abyssal flames and environmental lighting",&s.abyssalVisuals,"Live visual option. Existing Emissive, Bloom and Glow switches remain authoritative.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_scanner","Reveal Abyssal identity in MK-II",&s.abyssalScanner,"Live scanner label with native variant health and rarity.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_ghoul_enabled","Ghoul (Legendary)",&s.ghoulEnabled,"One Legendary encounter per eligible map; independent of DarkLostSoul. Applies next map.",[](const Settings &d){return d.abyssalCreatures!=0;}),
            slider("abyssal_ghoul_chance","Legendary encounter chance (%)",&s.ghoulChance,0,10,.1,"One deterministic roll per map with eligible decorations; -forceghoul overrides the roll for development.",[](const Settings &d){return d.abyssalCreatures&&d.ghoulEnabled;}),
            slider("abyssal_ghoul_health","Arch-vile health multiplier",&s.ghoulHealthMultiplier,1,6,.25,"Uses the configured native Arch-vile spawn health. Applies next map."),
            check("abyssal_ghoul_raise","Triple resurrection",&s.ghoulRaise,"At most four rituals and twelve restored actors. Applies next map."),
            slider("abyssal_ghoul_raise_seconds","Resurrection cooldown (s)",&s.ghoulRaiseSeconds,6,30,1,"Applies next map.",[](const Settings &d){return d.abyssalCreatures&&d.ghoulEnabled&&d.ghoulRaise;}),
            check("abyssal_ghoul_summon","Infernal Baron summoning",&s.ghoulSummon,"Three total, at most two living summons. Applies next map."),
            slider("abyssal_ghoul_summon_seconds","Summoning cooldown (s)",&s.ghoulSummonSeconds,15,60,1,"Applies next map.",[](const Settings &d){return d.abyssalCreatures&&d.ghoulEnabled&&d.ghoulSummon;}),
            check("abyssal_ghoul_aura","Black supernatural aura",&s.ghoulAura,"Live cosmetic smoke shroud.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_ghoul_pitch","Abyssal Pitch blood",&s.ghoulPitchBlood,"Black oily biological liquid artwork.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_ghoul_trail","Persistent oil traces",&s.ghoulTrail,"Non-damaging grounded traces, independent of barrel oil.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_ghoul_lighting","Crimson fire and portal lighting",&s.ghoulLighting,"Crimson VILE artwork and violet TFOG artwork, using existing optical effects.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_bloody_enabled","BloodyLostSoul (Common)",&s.bloodySoulEnabled,"Night-only Mancubus emergence. Applies next map.",[](const Settings &d){return d.abyssalCreatures!=0;}),
            slider("abyssal_bloody_chance","Mancubus emergence chance (%)",&s.bloodySoulChance,0,40,1,"Eligible nighttime deaths only. -forcebloodysoul bypasses the probability roll.",[](const Settings &d){return d.abyssalCreatures&&d.bloodySoulEnabled;}),
            choice("abyssal_bloody_limit","Maximum active BloodyLostSouls",&s.bloodySoulLimit,{"1","2","3","4","5","6","7","8"},{1,2,3,4,5,6,7,8},"Includes pending emergences; eight successful releases per map."),
            slider("abyssal_bloody_speed","BloodyLostSoul pursuit speed",&s.bloodySoulSpeed,1,2,.05,"Actor-specific native movement multiplier. Applies next map."),
            check("abyssal_bloody_shot","Corrupted-blood ranged attack",&s.bloodySoulShot,"Independent native projectile profile. Applies next map."),
            check("abyssal_bloody_burn","Corrupted-blood burning",&s.bloodySoulBurn,"Three-second non-stacking thermal status. Applies next map."),
            check("abyssal_bloody_visor","Corrupted visor contamination",&s.bloodySoulVisor,"BCONT contamination from confirmed damage to the player.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_bloody_lighting","Corrupted crimson artwork and lights",&s.bloodySoulLighting,"Dark-red liquid coating, eye-mask treatment and local emission.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_bloody_liquid","Corrupted liquid droplets and deposits",&s.bloodySoulLiquid,"Cosmetic particles and floor splats; no damaging floor hazards.",[](const Settings &d){return d.accelerated!=0;}),
            check("abyssal_hellrevenant_enabled","HellRevenant (Legendary)",&s.hellRevenantEnabled,"Night portal after all effective Revenants are defeated. Applies next map."),
            slider("abyssal_hellrevenant_chance","HellRevenant encounter chance (%)",&s.hellRevenantChance,0,10,.5,"One roll after population completion; -forcehellrevenant bypasses probability."),
            slider("abyssal_hellrevenant_health","HellRevenant health multiplier",&s.hellRevenantHealth,1,6,.25,"Multiplies effective Revenant health."),
            check("abyssal_hellrevenant_fury","Nightmare frenzy aura",&s.hellRevenantFury,"Localized player-directed fury; no global difficulty changes."),
            slider("abyssal_hellrevenant_radius","Frenzy radius",&s.hellRevenantRadius,128,640,32,"Native world units."),
            slider("abyssal_hellrevenant_speed","Frenzy movement multiplier",&s.hellRevenantFurySpeed,1,1.75,.05,"Individual movement only."),
            check("abyssal_hellrevenant_lighting","Smoldering flames and aura lighting",&s.hellRevenantLighting,"Crimson-violet fire and portal presentation."),
            check("abyssal_marine_enabled","DemonMarine (Rare)",&s.demonMarineEnabled,"Rain-only original Shotgun Guy replacements. Applies next map."),
            slider("abyssal_marine_chance","DemonMarine encounter chance (%)",&s.demonMarineChance,0,25,1,"One roll after sustained rain; -forcedemonmarine bypasses probability."),
            choice("abyssal_marine_limit","Maximum DemonMarine replacements",&s.demonMarineLimit,{"1","2"},{1,2},"Preserves original monster population."),
            slider("abyssal_marine_health","DemonMarine health",&s.demonMarineHealth,60,400,10,"Native hit points."),
            slider("abyssal_marine_rain","Minimum rainfall (%)",&s.demonMarineRain,5,60,5,"Three consecutive seconds of qualifying rainfall."),
            check("abyssal_marine_lighting","Corrupted armor and plasma lighting",&s.demonMarineLighting,"Dark armor and green plasma illumination.")
        }},{"Monster Modules",{
            check("abyssal_abaddon_enabled","Abaddon (Unique)",&s.abaddonEnabled,"Requires validated monsters/abaddon/assets.pk3. If unavailable, native Cacodemons remain unchanged. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_ABADDON);}),
            slider("abyssal_abaddon_chance","Abaddon map chance (%)",&s.abaddonChance,0,100,1,"One original Cacodemon replacement per eligible map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.abaddonEnabled&&P_AbyssalModuleAvailable(ABYSSAL_ABADDON);}),
            check("abyssal_azazel_enabled","Azazel (Legendary)",&s.azazelEnabled,"Requires validated monsters/azazel/assets.pk3. Bounded portal after an eligible Baron death. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_AZAZEL);}),
            slider("abyssal_azazel_chance","Azazel map chance (%)",&s.azazelChance,0,100,1,"One roll after an eligible Baron death; progression-critical stock finales excluded.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.azazelEnabled&&P_AbyssalModuleAvailable(ABYSSAL_AZAZEL);}),
            check("abyssal_azazel_night_only","Azazel: night-only portals",&s.azazelNightOnly,"Requires the active atmospheric night state; applies to new and pending portals."),
            check("abyssal_azazel_explosive_resistance","Azazel: explosive immunity",&s.azazelExplosiveResistance,"Uses the native explosive deflection pathway."),
            check("abyssal_blood_ghost_enabled","Blood Ghost (Rare)",&s.bloodGhostEnabled,"Eligible map-placed dead marine; manifests when approached. Requires validated assets. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_BLOOD_GHOST);}),
            slider("abyssal_blood_ghost_chance","Blood Ghost encounter chance (%)",&s.bloodGhostChance,0,100,1,"Eligible map-placed dead marine; manifests when approached.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.bloodGhostEnabled&&P_AbyssalModuleAvailable(ABYSSAL_BLOOD_GHOST);}),
            check("abyssal_carrionnette_enabled","Carrionnette (Rare)",&s.carrionnetteEnabled,"Revenant death; reserved corpses excluded. Requires validated assets. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_CARRIONNETTE);}),
            slider("abyssal_carrionnette_chance","Carrionnette encounter chance (%)",&s.carrionnetteChance,0,100,1,"Revenant death; reserved corpses excluded.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.carrionnetteEnabled&&P_AbyssalModuleAvailable(ABYSSAL_CARRIONNETTE);}),
            check("abyssal_imptrite_enabled","ImpTrite (Rare)",&s.impTriteEnabled,"Confirmed original Imp extreme death. Requires validated assets. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_IMPTRITE);}),
            slider("abyssal_imptrite_chance","ImpTrite encounter chance (%)",&s.impTriteChance,0,100,1,"Confirmed original Imp extreme death.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.impTriteEnabled&&P_AbyssalModuleAvailable(ABYSSAL_IMPTRITE);}),
            check("abyssal_blot_enabled","Blot (Unique)",&s.blotEnabled,"Dark cursed wall; nearby monsters gain double movement speed. Requires validated assets. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_BLOT);}),
            slider("abyssal_blot_chance","Blot encounter chance (%)",&s.blotChance,0,100,1,"Dark cursed wall; nearby monsters gain double movement speed.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.blotEnabled&&P_AbyssalModuleAvailable(ABYSSAL_BLOT);}),
            check("abyssal_fleshwizard_enabled","FleshWizard (Unique)",&s.fleshWizardEnabled,"Nighttime unlit water; empowers up to four monsters. Requires validated assets. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_FLESHWIZARD);}),
            slider("abyssal_fleshwizard_chance","FleshWizard encounter chance (%)",&s.fleshWizardChance,0,100,1,"Nighttime unlit water; empowers up to four monsters.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.fleshWizardEnabled&&P_AbyssalModuleAvailable(ABYSSAL_FLESHWIZARD);}),
            check("abyssal_slimeworm_enabled","SlimeWorm (Unique)",&s.slimeWormEnabled,"Mud and slime pools; aggressive predator and corpse feeding. Requires validated assets. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_SLIMEWORM);}),
            slider("abyssal_slimeworm_chance","SlimeWorm encounter chance (%)",&s.slimeWormChance,0,100,1,"Mud and slime pools; aggressive predator and corpse feeding.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.slimeWormEnabled&&P_AbyssalModuleAvailable(ABYSSAL_SLIMEWORM);}),
            check("abyssal_smallrat_enabled","SmallRat (Rare)",&s.smallRatEnabled,"Dark corpse scavenger; defensive bite. Requires validated assets. Applies next map.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&P_AbyssalModuleAvailable(ABYSSAL_SMALLRAT);}),
            slider("abyssal_smallrat_chance","SmallRat encounter chance (%)",&s.smallRatChance,0,100,1,"Dark corpse scavenger; defensive bite.",[](const Settings &d){return d.accelerated&&d.abyssalCreatures&&d.smallRatEnabled&&P_AbyssalModuleAvailable(ABYSSAL_SMALLRAT);})
        }},{"DROPITEMS",{
            check("dropitems_enabled","Enable Abyssal item rewards",&s.dropItems,"Rarity loot replaces variant-specific drops. Applies next map."),
            slider("dropitems_common","Common drop chance (%)",&s.dropCommon,0,100,5,"One small ammo pickup or Berserk."),
            slider("dropitems_rare","Rare drop chance (%)",&s.dropRare,0,100,5,"Soul Sphere."),
            slider("dropitems_unique","Unique drop chance (%)",&s.dropUnique,0,100,5,"Soul Sphere and Invisibility."),
            slider("dropitems_legendary","Legendary drop chance (%)",&s.dropLegendary,0,100,5,"Megasphere or Invulnerability."),
            slider("dropitems_bullets","Bullet relative weight",&s.dropBullets,0,100,5,"Relative ammunition weight within Common rewards."),
            slider("dropitems_shells","Shell relative weight",&s.dropShells,0,100,5,"Relative ammunition weight within Common rewards."),
            slider("dropitems_rockets","Rocket relative weight",&s.dropRockets,0,100,5,"Relative ammunition weight within Common rewards."),
            slider("dropitems_cells","Cell relative weight",&s.dropCells,0,100,5,"Relative ammunition weight within Common rewards."),
            slider("dropitems_berserk","Common Berserk weighting (%)",&s.dropBerserk,0,100,5,"Conditional reward weight before compatibility filtering."),
            slider("dropitems_mega","Legendary Megasphere weighting (%)",&s.dropMega,0,100,5,"Non-commercial WADs use Invulnerability."),
            check("dropitems_infighting","Allow monster-infighting rewards",&s.dropItemsInfighting,"Player-attributed deaths only by default. Applies next map."),
            check("dropitems_particles","Rarity emergence particles",&s.dropItemsParticles,"Temporary reward particles; live visual option."),
            check("dropitems_lights","Temporary reward illumination",&s.dropItemsLights,"Bounded native item lights; live visual option."),
            check("dropitems_scanner","MK-II reward identification",&s.dropItemsScanner,"Shows rarity and source for directly visible rewards.")
        }}}});
        tabs.push_back({"Visor",{{"Immersive Visor",{
            check("visor_enabled","Immersive HUD visor",&s.immersiveVisor,"Approved helmet frame, cyan trim, optical glass and unified live instruments. Does not change gameplay.",[](const Settings &d){return d.accelerated!=0;}),
            slider("visor_led_intensity","Frame LED intensity",&s.visorLedIntensity,0,1,.05,"Independent illuminated trim. Low health turns it red; critical health pulses gently.",visorAvailable),
            check("visor_curve","Curved visor",&s.visorCurve,"Subtle peripheral refraction.",visorAvailable),
            slider("visor_curvature","Curvature intensity",&s.visorCurvature,0,1,.05,"Preserves the central aiming area.",visorAvailable),
            check("visor_chromatic","Reuse chromatic aberration",&s.visorChromatic,"Use the existing enabled chromatic effect on the glass perimeter.",visorAvailable),
            check("visor_death_fx","Death visor damage",&s.visorDeathFX,"Keep the visor visible on death with fractured glass and persistent blood runoff. Resets when a living player returns.",visorAvailable),
            check("visor_glass","Glass edges",&s.visorGlass,"Peripheral shading and glass sheen.",visorAvailable),
            slider("visor_glass_strength","Glass intensity",&s.visorGlassStrength,0,1,.05,"Controls glass shading.",visorAvailable),
            check("visor_blood","Close-range impact contamination",&s.visorBlood,"Temporary cosmetic contamination from eligible fatal shotgun contacts.",visorAvailable),
            slider("visor_blood_strength","Contamination intensity",&s.visorBloodStrength,0,1,.05,"Controls peripheral overlay opacity.",visorAvailable),
            choice("visor_artwork","Contamination artwork",&s.visorBcont,{"Classic","BCONT"},{0,1},"Classic procedural stains or layered authored masks.",visorAvailable),
            check("visor_blood_runoff","Dynamic blood runoff",&s.visorBloodRunoff,"Anchored stains develop gravity-driven trails.",visorAvailable),
            slider("visor_blood_lifetime","Contamination lifetime (seconds)",&s.visorBloodLifetime,3,25,1,"Maximum natural stain lifetime; water rain clears faster.",visorAvailable),
            check("visor_liquid_glass","Dynamic droplets and runoff",&s.visorLiquidGlass,"Refractive beads and moving liquid; Off restores original streaks.",visorAvailable),
            choice("visor_liquid_quality","Droplet quality",&s.visorLiquidQuality,{"Performance","Balanced","High"},{0,1,2},"One to three procedural bead grids; two or four stain slots.",visorAvailable),
            slider("visor_refraction","Water refraction intensity",&s.visorRefraction,0,1,.05,"Controls two-dimensional displacement through droplets.",visorAvailable),
            check("visor_rain","Rain streaks",&s.visorRain,"Exposed rain wets the glass; shelter dries it.",visorAvailable),
            slider("visor_rain_strength","Rain streak intensity",&s.visorRainStrength,0,1,.05,"Controls glass runoff visibility.",visorAvailable),
            slider("visor_drying","Drying time (seconds)",&s.visorDrySeconds,1,10,1,"Time to dry a fully wet visor in shelter.",visorAvailable)
        }}}});
        tabs.push_back({"Equipment",{{"Stored equipment",{
            check("equipment_inventory","Stored Night Amplifier",&s.equipmentInventory,"Optional gameplay change: collect PVISA0 devices; map backpacks have a 15% chance to contain MK-II. Every backpack fully recharges an owned amplifier. Single-player Doom only.",[](const Settings &d){return d.accelerated!=0;}),
            choice("equipment_mode","Amplifier rendering",&s.equipmentMode,{"Auto","Adaptive","Classic"},{0,1,2},"Auto uses adaptive vision with Enhanced illumination; otherwise the original power colormap.",equipAvailable),
            check("equipment_spectral","MK-II spectral vision",&s.equipmentSpectral,"Highlights bleeding monsters and biological traces in violet; reveals Spectres with a soft red aura.",equipAvailable),
            check("equipment_scanner","MK-II health scanner",&s.equipmentScanner,"Displays live target health above the lower visor sill, clear of the aiming area.",equipAvailable),
            choice("equipment_scanner_position","Scanner position",&s.equipmentScannerPosition,{"Lower center","Above ammo"},{0,1},"Center just above the visor sill and keys, or place above ammunition.",equipAvailable),
            equipmentBinding(s,false),equipmentBinding(s,true),specialBinding(s,false),specialBinding(s,true)
        }}}});
        tabs.push_back({"Controls", {{"Corner peeking", {check("corner_peek", "Corner peeking", &s.cornerPeek, "Hold the left/right peek keys to lean around a corner with a gentle 12-degree view tilt; release to return. Walls stop the camera. Shots originate from the collision-checked leaning view, keeping the crosshair centered. Disabled in demos and multiplayer.", [](const Settings &d)
                                                               { return d.accelerated != 0; }),
                                                         key("peek_left", "Peek left", &s.peekLeft), key("peek_right", "Peek right", &s.peekRight)}}}});
        tabs.push_back({"SPEEDRUN", {{"Session overlay", {check("speedrun_hud", "Enable Speedrun HUD", &s.speedrunHUD, "Optional session statistics. Counters continue while hidden; saves do not roll back session history.", [](const Settings &d)
                                                                { return d.accelerated != 0; }),
                                                          check("speedrun_only", "Speedrun HUD only", &s.speedrunOnly, "Hide the standard HUD, crosshair and gameplay notices. Menus, the automap, and the weapon wheel remain available.", [](const Settings &d)
                                                                { return d.accelerated && d.speedrunHUD; }),
                                                          slider("speedrun_background_opacity", "Background opacity", &s.speedrunBackgroundOpacity, 0, 100, 5, "Speedrun panel background only. 0% shows the text without a dark box; 100% is fully opaque.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD; }),
                                                          choice("speedrun_color_mode", "Information colors", &s.speedrunColorMode, {"Classic", "Colored", "Dynamic"}, {0, 1, 2}, "Classic preserves the original colors. Colored uses semantic colors. Dynamic also reflects player state.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD; }),
                                                          slider("speedrun_color_intensity", "Color intensity", &s.speedrunColorIntensity, 50, 100, 5, "Mixes semantic colors with neutral HUD text.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD && d.speedrunColorMode != 0; }),
                                                          check("speedrun_text_shadow", "Text shadow", &s.speedrunTextShadow, "Adds a one-pixel dark shadow behind Speedrun text.", [](const Settings &d)
                                                                { return d.accelerated && d.speedrunHUD; }),
                                                          choice("speedrun_layout", "Info layout", &s.speedrunLayout, {"Column", "Row", "Split Columns"}, {0, 1, 2}, "Row wraps when needed. Split Columns puts map and run stats on the left and player stats on the right.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD; }),
                                                          slider("speedrun_x", "X adjustment", &s.speedrunX, -100, 100, 1, "Moves the panel horizontally. In Split Columns this moves the map and run column.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD; }),
                                                          slider("speedrun_y", "Y adjustment", &s.speedrunY, -100, 100, 1, "Moves the panel vertically. In Split Columns this moves the map and run column.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD; }),
                                                          choice("speedrun_anchor", "Overlay position", &s.speedrunAnchor, {"Upper left", "Upper right", "Lower left", "Lower right"}, {0, 1, 2, 3}, "Sets the panel's anchor. In Split Columns, the map column uses only the upper or lower position on the left.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD; }),
                                                          choice("speedrun_player_anchor", "Player column position", &s.speedrunPlayerAnchor, {"Upper right", "Lower right"}, {1, 3}, "Sets the independent anchor for the right column.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD && d.speedrunLayout == 2; }),
                                                          slider("speedrun_player_x", "Player X adjustment", &s.speedrunPlayerX, -100, 100, 1, "Moves the player column horizontally on the right half of the screen.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD && d.speedrunLayout == 2; }),
                                                          slider("speedrun_player_y", "Player Y adjustment", &s.speedrunPlayerY, -100, 100, 1, "Moves the player column vertically without moving the map column.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD && d.speedrunLayout == 2; }),
                                                          check("speedrun_map_name", "Map name", &s.speedrunMapName, "Shows the current map number.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_attempts", "Map Attempts", &s.speedrunAttempts, "Each playable map load/restart/checkpoint begins one attempt.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_deaths", "Map Deaths", &s.speedrunDeaths, "Actual player deaths this map visit.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_killstreak", "Killstreak", &s.speedrunStreak, "Player-credited monster kills this attempt, including owned damage-over-time kills.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_attempt_time", "Current Attempt Time", &s.speedrunAttemptTime, "Simulation gameplay time; freezes at player death until a new attempt.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_runtime", "Gameplay Runtime", &s.speedrunRuntime, "Session simulation time, including active world ticks while dead; excludes pause, stopped menus, loading and intermission.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_damage_dealt", "Total Damage Dealt", &s.speedrunDealt, "Session monster HP actually removed by player-owned attacks. Excludes overkill and duplicate notifications.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_damage_taken", "Total Damage Taken", &s.speedrunTaken, "Session player HP lost after armor and protection.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_secrets", "Secrets", &s.speedrunSecrets, "Secrets found out of the map total.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_items", "Items", &s.speedrunItems, "Items collected out of the map total.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_health", "Health", &s.speedrunHealth, "Current player health.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_armor", "Armor", &s.speedrunArmor, "Current player armor.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_ammo", "Ammo", &s.speedrunAmmo, "Current and maximum ammo for the equipped weapon.", [](const Settings &d)
                                                                { return d.speedrunHUD != 0; }),
                                                          check("speedrun_keys", "Keys", &s.speedrunKeys, "Shows collected blue, yellow and red keys.", [](const Settings &d)
                                                                { return d.accelerated && d.speedrunHUD; }),
                                                          choice("speedrun_key_display", "Key display", &s.speedrunKeyDisplay, {"Compact", "Cards / Skulls"}, {0, 1}, "Compact combines matching colors. Cards / Skulls distinguishes all six keys.", [](const Settings &d)
                                                                 { return d.accelerated && d.speedrunHUD && d.speedrunKeys; })}}}});
        return tabs;
    }

    static void xmlAttribute(std::ostream &out, const char *name, const char *value)
    {
        if (!value || !*value) return;
        out << ' ' << name << "=\"";
        for (const char *p = value; *p; ++p)
            switch (*p)
            {
            case '&': out << "&amp;"; break;
            case '<': out << "&lt;"; break;
            case '>': out << "&gt;"; break;
            case '"': out << "&quot;"; break;
            case '\n': out << "&#10;"; break;
            case '\r': out << "&#13;"; break;
            case '\t': out << "&#9;"; break;
            default: out << *p; break;
            }
        out << '"';
    }

    extern "C" int I_ExportLauncherSettings(const char *path)
    {
        try
        {
            Settings defaults{};
            auto source = optionTabs(defaults);
            // The Director places the same toggle on the overview and on its
            // module page. Only one placement owns the saved key.
            std::vector<std::pair<const int *, const char *>> savedFlags;
            for (const auto &tab : source)
                for (const auto &section : tab.sections)
                    for (const auto &option : section.options)
                        if (option.flag && option.key && *option.key)
                            savedFlags.emplace_back(option.flag, option.key);
            auto layout = settingsLayout(std::move(source));
            std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
            out.imbue(std::locale::classic());
            out << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<settings layout=\"F4\">\n";
            for (const auto &tab : layout)
                for (const auto &page : tab.pages)
                    for (const auto &section : page.sections)
                        for (const auto &option : section.options)
                        {
                            if (option.kind == OptionKind::Action) continue;
                            const char *key = option.key;
                            bool alias = !key || !*key;
                            if (alias)
                            {
                                auto match = std::find_if(savedFlags.begin(), savedFlags.end(),
                                    [&](const auto &saved) { return saved.first == option.flag; });
                                if (match == savedFlags.end()) continue;
                                key = match->second;
                            }
                            const char *kinds[] = {"check", "choice", "slider", "", "key"};
                            out << "  <option";
                            xmlAttribute(out, "key", key);
                            xmlAttribute(out, "title", option.title);
                            xmlAttribute(out, "category", tab.title);
                            xmlAttribute(out, "page", page.title);
                            xmlAttribute(out, "section", section.title);
                            xmlAttribute(out, "kind", kinds[static_cast<int>(option.kind)]);
                            xmlAttribute(out, "hint", option.tip);
                            xmlAttribute(out, "cost", option.cost);
                            if (alias) out << " alias=\"true\"";
                            if (option.enabled == unavailable) out << " readonly=\"true\"";
                            if (option.kind == OptionKind::Slider)
                            {
                                out << " min=\"" << option.low << "\" step=\"" << option.step << '"';
                                // MSAA's upper bound is discovered when the GPU starts.
                                if (strcmp(key, "msaa")) out << " max=\"" << option.high << '"';
                                if (option.items.empty()) { out << " />\n"; continue; }
                            }
                            else if (option.kind == OptionKind::Key)
                            {
                                out << " min=\"0\" max=\"" << SDL_SCANCODE_COUNT - 1 << "\" />\n";
                                continue;
                            }
                            out << ">\n";
                            auto item = [&](double value, const char *label)
                            {
                                out << "    <choice value=\"" << value << '"';
                                xmlAttribute(out, "label", label);
                                out << " />\n";
                            };
                            if (option.kind == OptionKind::Check) { item(0, "Off"); item(1, "On"); }
                            else for (size_t i = 0; i < option.items.size(); ++i)
                                item(option.kind == OptionKind::Choice ? option.values.at(i) : option.low + i * option.step,
                                    option.items[i]);
                            out << "  </option>\n";
                        }
            out << "</settings>\n";
            out.close();
            return out ? 0 : 1;
        }
        catch (const std::exception &error)
        {
            fprintf(stderr, "Could not export launcher settings: %s\n", error.what());
            return 1;
        }
    }

    namespace
    {
        template <class Visit>
        void eachOption(Settings &s, Visit visit)
        {
            for (OptionTab &tab : optionTabs(s))
                for (OptionSection &section : tab.sections)
                    for (Option &option : section.options)
                        if (option.key && *option.key && option.kind != OptionKind::Action)
                            visit(option);
        }
    }
    // graphics.cfg from before the combined Combat choices: the old switches' values, until finishReading
    // turns them into the choices a file without those keys still lacks.
    static double oldDeath[4] = {1, 1, 0, 0}, oldHit[2] = {1, 1}, oldBlood[3] = {1, 1, 1}; // varied, falls, ragdoll, blast; motion, flinch; blood, spray, shine
    static bool readOld[3], readNew[3];
    // A legacy graphics.cfg used 1..3 multipliers and 60..200 HP.
    // Only fields actually present in that file are migrated, once per read.
    static AbyssalHealthMigration abyssalHealthMigration;
    void readOption(Settings &s, const char *key, double value)
    {
        // Retired Lunar setting ID must never select another profile, even when
        // reloading a configuration into an already configured Settings object.
        if (!strcmp(key,"dystopian_profile")&&value==6) {s.dystopianProfile=0;return;}
        if (!strcmp(key,"hud_style")&&value==2) {s.hudStyle=1;return;}
        if (!strcmp(key,"hud_face")&&value==2) {s.hudFace=1;return;}
        if(abyssalHealthMigration.observe(key,value))return;
        if (P_WeakpointReadBalance(key, value))
            return;
        static const char *const olds[][4] = {{"varied_deaths", "death_falls", "death_ragdoll", "death_blast"}, {"death_motion", "hit_flinch"}, {"blood", "blood_spray", "blood_shine"}};
        double *into[] = {oldDeath, oldHit, oldBlood};
        static const char *const news[] = {"deaths", "hit_reactions", "blood_level"};
        for (int g = 0; g < 3; ++g)
        {
            for (int k = 0; k < 4 && olds[g][k]; ++k)
                if (!strcmp(key, olds[g][k]))
                {
                    into[g][k] = value;
                    readOld[g] = true;
                }
            if (!strcmp(key, news[g]))
                readNew[g] = true;
        }
        eachOption(s, [&](Option &option)
                   {
        if(strcmp(option.key,key))return;
        if(option.kind==OptionKind::Check)*option.flag=value!=0;
        else if(option.kind==OptionKind::Key){
            if(option.flag==&s.plasmaProfileKey && value==SDL_SCANCODE_R)return;
            if(value==0||(value==std::floor(value)&&value>0&&value<SDL_SCANCODE_COUNT&&validPeekBinding((int)value)))*option.flag=(int)value;
        }
        else if(option.kind==OptionKind::Choice) {if(!strcmp(option.key,"medikit_overflow"))*option.flag=HEALTH_RECOVERY_CLASSIC;for(int v:option.values)if(v==value)*option.flag=v;}
        else if(!strcmp(option.key,"encounter_stream_initial_count"))*option.number=(float)std::clamp(std::round(value),1.,1000000.);
        else *option.number=option.snap(value); });
    }
    void finishReading(Settings &s)
    {
        abyssalHealthMigration.finish(s.ghoulHealthMultiplier,s.hellRevenantHealth,s.demonMarineHealth);
        if(s.dystopianProfile==6)s.dystopianProfile=0;
        s.opticalGlowIntensity=opticalGlowStrength(s.opticalGlowIntensity);
        ED_ValidateConfig(&s.encounter);
        if (s.plasmaProfileKey == s.peekLeft || s.plasmaProfileKey == s.peekRight)
            s.plasmaProfileKey = 0;
        auto conflict=[&](int key){return !validEquipmentBinding(key)||key==s.peekLeft||key==s.peekRight||key==s.plasmaProfileKey;};
        if(conflict(s.equipmentKey))s.equipmentKey=0;
        if(conflict(s.equipmentModeKey)||s.equipmentModeKey==s.equipmentKey)s.equipmentModeKey=0;
        if(conflict(s.specialDeployKey)||s.specialDeployKey==s.equipmentKey||s.specialDeployKey==s.equipmentModeKey)s.specialDeployKey=0;
        if(conflict(s.specialSwitchKey)||s.specialSwitchKey==s.equipmentKey||s.specialSwitchKey==s.equipmentModeKey||s.specialSwitchKey==s.specialDeployKey)s.specialSwitchKey=0;
        if (readOld[0] && !readNew[0])
            s.deaths = !oldDeath[0] ? 0 : oldDeath[2] ? (oldDeath[3] ? 4 : 3)
                                      : oldDeath[1]   ? 2
                                                      : 1;
        if (readOld[1] && !readNew[1])
            s.hitReactions = oldHit[0] || oldHit[1];
        if (readOld[2] && !readNew[2])
            s.bloodLevel = !oldBlood[0] ? 0 : oldBlood[1] || oldBlood[2] ? 2
                                                                         : 1;
        for (int g = 0; g < 3; ++g)
            readOld[g] = readNew[g] = false;
    }
    template <class Write>
    static void formatOptions(Settings &s, Write write)
    {
        write("abyssal_health_balance_version 2\n");
        eachOption(s, [&](Option &option)
                   {
        char line[128];
        if(option.kind==OptionKind::Slider)std::snprintf(line,sizeof(line),
            !strcmp(option.key,"encounter_random_seed")?"%s %.9g\n":"%s %g\n",option.key,*option.number);
        else std::snprintf(line,sizeof(line),"%s %d\n",option.key,*option.flag);
        write(line); });
    }
    void writeOptions(FILE *file, Settings &s)
    {
        P_WeakpointWriteBalance(file);
        formatOptions(s, [&](const char *line)
                      { fputs(line, file); });
    }
    std::string serializeOptions(Settings &s)
    {
        std::string text;
        P_WeakpointVisitBalance([](const char *key, int value, void *output)
                                {
        auto &options=*static_cast<std::string*>(output);
        options+=key;options+=' ';options+=std::to_string(value);options+='\n'; }, &text);
        formatOptions(s, [&](const char *line)
                      { text += line; });
        return text;
    }
}
