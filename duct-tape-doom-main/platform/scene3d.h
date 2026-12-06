/* Platform-neutral 3D scene: map geometry, lights, effects and settings built
   at runtime from the loaded WAD. A GPU backend uploads and draws the result. */
#ifndef DOOM_SCENE3D_H
#define DOOM_SCENE3D_H
#include "../linuxdoom-1.10/p_encounter.h"
#include "../linuxdoom-1.10/p_drop_policy.h"
#include "../linuxdoom-1.10/p_health_recovery.h"
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <unordered_map>
#include <vector>
#include "shaders/vertex_modes.h"
#include "shaders/sky_artwork.h"
extern "C" {
#include "doomtype.h"
}
#include "flash_lighting.h"
#include "lighting_model.h"
#include "celestial_lighting.h"
#include "material_light_policy.h"
#include "optical_glow.h"
#include "lens_flare.h"
#include "i_render3d.h"

struct SDL_Window;
// Defined by the backend; the scene only holds and passes references.
struct GpuTexture;
using GpuTextureRef=std::shared_ptr<GpuTexture>;
enum class GpuFormat { R8, RG8, RGBA8, RGBA16Uint };

// Backend hooks used while the scene builds its resources.
// levels>1: pixels holds that many mip levels packed tightly one after another.
GpuTextureRef gpuCreateTexture(GpuFormat format,int width,int height,const void *pixels,int bytesPerRow,int levels=1);
// Bake textures use 2D arrays, even when only the base layer is present.
GpuTextureRef gpuCreateBakeTexture(int width,int height,const void *base,const void *celestial);
// Replaces rects (x, y, width, height) of a texture with the same rects of
// pixels, an image of the texture's size; the rest keeps its contents.
// Returns true once the upload has been queued.
bool gpuUpdateTexture(const GpuTextureRef &texture,GpuFormat format,const std::vector<std::array<int,4>> &rects,const void *pixels,int bytesPerRow,int layer=0);
// Reads an emissive mask image as value*alpha in [0,1]; false if unreadable or the wrong size.
bool platformReadMask(const char *path,int width,int height,std::vector<float> &values);
// The most MSAA samples the GPU offers for the world targets (1: none).
int gpuMaxSamples();

namespace doom3d {
namespace performance { struct Frame; struct Evidence; }
constexpr float doomPi=3.14159265358979323846f;
inline float units(int value) { return value/65536.0f; }
struct Point { float x,y; };
// sunU/sunV: texel in the wall bake atlas, or -1 for surfaces without one.
// statics: on sprites with bake-only lights, the static light's direction
// (x, y, z as unorm bytes) and how much of it comes from that direction (w);
// on walls, a seed per wall section so their uneven tiles differ (tiles.glsl).
// lampTint: the sector light's color from the lamps around a sprite (lampTint
// in baked_lighting.h), unorm bytes; white for surfaces, which compute their own.
struct Vertex { float x,y,z,u,v,light; unsigned mode; float red=0,green=0,blue=0; unsigned lightMask[2]={}; float sunU=-1,sunV=0; unsigned statics=0; unsigned lampTint=0xFFFFFFFFu; };
// right.w: where the wear records start in the sector buffer (0: none);
// forward.w, up.w: how wet the windows and the ground under the sky are.
// mood: x how bright the sky is drawn (the episode's mood, Game_Mood).
// fx: exposure, sky light tint; fx2: render-target pixels per Doom pixel,
// sky light level (0: off); texFilter: sharp bilinear edge softness in texels, palette mipmaps (0: off);
// flicker: the current light of the baked flicker groups, group 0 steady.
// equipmentVision: vision mode, adaptive mode, direct solar dazzle, reflected solar glare.
struct Uniforms { float eye[4],right[4],forward[4],up[4],projection[4],effects[4],materials[4],flashlightTint[4],fog[4],map[4],water[4],sun[4],bake[4],fx[4],fx2[4],texFilter[4],outdoor[4],haze[4],mood[4],weather[4],style[4],flicker[4][4],atmosphericLight[4],eclipseLight[4],equipmentVision[4]; };
static_assert(sizeof(Vertex)==64&&sizeof(Uniforms)==448,"Shader buffer layout");
using Flash=doom_flash_t;
// 63 lights keep the FlashSet uniform block under 4 KB and fit the 64-bit light masks.
constexpr unsigned maxLights=63;
struct FlashSet { unsigned count=0,reserved[3]={}; Flash lights[maxLights]={}; };
using LightBlocker=doom_light_blocker_t;
static_assert(sizeof(Flash)==64&&sizeof(FlashSet)==4048&&sizeof(LightBlocker)==32,"Flash shader layout");
struct FogLights { unsigned count=0,indices[4]={},padding[3]={}; };
static_assert(sizeof(FogLights)==32,"Fog shader layout");
bool voxelDetected();
struct Settings {
    encounter_config_t encounter=ED_DefaultConfig();
    int nearMissSounds=1;
    int enhancedAutomap=0;
    int fullscreen=0;
    int hudStyle=0,hudFace=1,hudLayout=0;
    int immersiveVisor=0,visorCurve=1,visorChromatic=1,visorGlass=1,visorBlood=1,visorRain=1;
    int visorBcont=1,visorBloodRunoff=1,visorLiquidGlass=1,visorLiquidQuality=1,visorDeathFX=1;
    float visorBloodLifetime=12.f,visorRefraction=.65f;
    float visorLedIntensity=.8f;
    float visorCurvature=.25f,visorGlassStrength=.35f,visorBloodStrength=.85f,visorRainStrength=.6f,visorDrySeconds=4.f;
    int equipmentInventory=0,equipmentMode=0,equipmentSpectral=1,equipmentScanner=1,equipmentScannerPosition=0;
    int specialDeployKey=10,specialSwitchKey=11; // SDL G/H
    int equipmentKey=25,equipmentModeKey=5; // SDL scancodes V and B; validated by settings.

    float hudScale=100,hudBackgroundOpacity=75,speedrunBackgroundOpacity=80;
    int accelerated=1, widescreen=1, crosshair=1, look=1, retro=0, fps=1, scale=100;
    int invertLook=0; // Mouse look: moving the mouse forward tilts the view down.
    int classicAim=0; // With mouse look: bullets autoaim at a monster in front as in DOOM, following the view only with none.
    int quickConfirm=1; // Quicksave and quickload ask before overwriting or loading.
    float msaa=0; // Geometry edge anti-aliasing: 0 off, then 2x, 4x and 8x MSAA (capped by gpuMaxSamples).
    // Walls and floors: 0 crisp pixels, 1 smooth (bilinear), 2 sharp bilinear
    // (flat texels, edges blended over sharpSoftness texels plus a pixel).
    int filter=0;
    float sharpSoftness=0;
    int paletteMips=0; // Palette-snapped mip levels for distant walls and floors when smooth or sharp.
    float fov=90;
    float flashlightTintGain=1;
    int emissive=1, fog=1, palette=0;
    int adaptiveEmissive=0; // Optional custom fixtures; latched at map preparation.
    int opticalBloom=1; // 0 off, 1 selective, 2 legacy; independent of emissive lighting.
    float opticalBloomIntensity=.65f;
    // Cosmetic weather/light coupling. Existing Fog, Glow, weather and
    // surface-detail switches remain authoritative.
    int atmosphericLight=1, atmosphericLightQuality=1;
    int atmosphericScattering=1, atmosphericDiffusion=1, illuminatedRain=1, wetSurfaceLighting=1;
    float atmosphericScatterStrength=1.f, atmosphericDiffusionStrength=1.f;
    int opticalGlow=0;
    float opticalGlowIntensity=kDefaultOpticalGlowIntensity;
    int celestialGlare=1; // Solar dazzle, including the visible sky halo.
    float solarDazzleIntensity=65.f;
    int solarReflectedGlare=1;
    float solarReflectionIntensity=55.f;
    int lensFlare=1,solarLensFlare=1,emissiveLensFlare=1,lensFlareStyle=0,lensFlareSources=3;
    float solarLensIntensity=65.f,emissiveLensIntensity=35.f,lensFlareStreak=30.f,lensFlareGhost=50.f;
    int lensArchitecture=1,lensDecoration=1,lensItems=1,lensFire=0;
    float lensArchitectureIntensity=75.f,lensDecorationIntensity=65.f,lensItemIntensity=25.f;
    int fogLightBudget=4;
    int voxelModels=1,voxelEyes=1;
    int keyPickupHands=1;
    int helmetFace=0;
    int cornerPeek=1,peekLeft=29,peekRight=6; // SDL scancodes Z / C.
    int chromaticAberration=0;
    float chromaticAberrationIntensity=35.f;
    float chromaticAberrationCoverage=75.f;
    int chromaticTerrorPulse=0;
    int chromaticDamageResponse=1,chromaticLowHealth=1;
    int ps2Style=0; // Optional chunky texture / stepped-lighting preset.
    int detail=1; // Derived normal maps and palette gloss.
    int livingSurfaces=0,livingIntensity=2,livingMorph=1,livingPulse=1,livingWetness=1;
    int textureWallBlood=1,textureWallAmbience=1,textureSkullEyes=1,textureReactiveEyes=1;
    int textureChainedBaron=1;
    int textureAcidBubbles=1,textureLavaBubbles=1;
    int variedHighlights=1; // Gloss highlights tighten on smooth artwork and spread on busy artwork, per palette ramp.
    int unevenTiles=1; // Tiles painted into floors each lie a little crooked, with a lit or shadowed lip where they meet.
    int unevenWalls=1; // The same for the tiles, plates and bricks painted into walls and ceilings.
    int softLight=1; // Light seam blending and edge contact shading.
    // Opt-in; 0 legacy, 1 performance, 2 balanced, 3 high.
    int liquidMaterialQuality=0;
    float liquidMaterialDepth=0.5f,liquidMaterialMotion=0.65f;
    int reflections=1; // Mirrored scene on water.
    int retroReflections=1; // Eighth resolution, palette colors, stepped wobble.
    int spriteFilter=0; // 0: crisp, 1: bilinear.
    int sun=1; // Master solar daylight: direct sun, sky fill and inward daylight through windows.
    int moonlight=0; // Night-only in cycle mode, permanent otherwise; Hell eclipse takes precedence.
    int sunCloudShadows=0; // Project the moving HELLFORGE cloud-deck field onto direct sunlight; off on painted/clear skies.
    int mapLightCache=1; // Persistent numeric lighting bakes; no live effects.
    int bakedLights=1; // Static lights baked at level load; nearby dynamic copies add flicker and detail.
    int lightingModel=doom_lighting_model::Enhanced;
    int windowLight=1; // Runtime diffuse sky fill through baked visible-sky access; authored outward lamps remain baked.
    float windowStrength=1; // How brightly window light shines in (0.5-2).
    int dimLitRooms=1; // Rooms the baked lamps and windows light well lose part of their flat sector light.
    float unlitDarkening=0.25f; // With dimLitRooms: the least share of flat light any indoor room loses (0-0.5).
    float solarBounceIntensity=60.f; // Separate reflected solar energy, 0..100.
    int bounce=1; // Light bounced from sunlit and lit surfaces, baked at level load.
    float bounceTint=3; // With bounce: how strongly bounced lamp light colors the sector light around it (0-4).
    int caustics=1; // Rippling light from liquids on nearby walls.
    // Experimental effects, each separately switchable.
    // F4's combined choices; fitGame sets the switches below them from these.
    int deaths=0; // Deaths: 0 the game's frames, 1 varied, 2 procedural falls, 3 ragdolls, 4 ragdolls Hollywood (flying, punch, spins).
    int hitReactions=1; // Hit reactions: death reactions and hit flinches.
    int bloodLevel=2; // Blood: 0 off, 1 splats and pools, 2 full (spray, shine).
    int bloodBcont=1; // Alternate authored splats, independent of visor.
    int blood=1; // Splats on floors and walls from hitscan hits; pools under corpses.
    int bloodSpray=1; // With blood: hits and kills throw drops that land as splats; wounds drip, sliding bodies smear, bodies thrown into walls splash them.
    int severeBloodspill=0;
    int bloodShine=1; // Fresh blood glints under dynamic lights, then dries matte.
    int deathMotion=0; // Optional deaths jolt with the killing blow's push and height.
    int wounds=1; // Hitscan hits shoot holes through monsters' sprites, rimmed with blood; drawing only.
    // M1: only stock Zombieman/Shotgun Guy, close lethal shotgun hits, <200 map monsters.
    int goreLevel=1; // 0 Classic, 1 Enhanced, 2 Horror.
    int goreKineticImpact=1,goreStickyFragments=1,goreSoftDeformation=1,goreWetDeposits=1,goreImpactAudio=1;
    float goreImpactStrength=1.f;
    int goreHeads=1; // Burst on concentrated confirmed head pellets; no detached head art.
    int goreFragments=1; // Small directional procedural flesh pieces, capped globally.
    int goreRecognizableGibs=1; // Featured Horror artwork within existing bursts.
    int goreFatalAppearance=1; // Deepen compatible Horror corpse artwork.
    int goreWallBlood=1; // Larger collision-driven splashes and drips.
    int goreBodyDamage=1;
    int deathFalls=0; // Optional procedural falls: 0 off, 1 by hit, 2 legs, 3 chest, 4 head.
    int deathRagdoll=0; // Rigged monsters fall as ragdolls instead: the pain drawing raised into a relief on a small skeleton the hit knocks over.
    int fatalHeadshotEffects=0;
    int deathGuided=1; // With deathRagdoll: chest blasts from the front sometimes play the shot death on strings (hand rigs that fit it: the zombieman).
    int deathBlast=0; // With deathRagdoll: explosions (rockets, barrels, the BFG) send bodies flying, glancing off walls until they land.
    int physicalBodies=0; // Legacy, Natural, Cinematic.
    int physicalBodyContacts=1;
    int physicalBodyStableCards=1;
    int deathFaceViewer=0; // With deathDirector: a monster killed facing away turns toward the eye before its death frames.
    int deathDirector=0; // Optional varied staggers and turns from the monster's own frames.
    int dropItems=1,dropItemsInfighting=0,dropItemsParticles=1,dropItemsLights=1,dropItemsScanner=1;
    float dropCommon=80,dropRare=100,dropUnique=100,dropLegendary=100,dropBullets=25,dropShells=30,dropRockets=15,dropCells=20,dropBerserk=10,dropMega=50;
    int abyssalCreatures=0, abyssalDarkSoul=1, abyssalActiveLimit=2;
    float abyssalSpawnChance=5;
    int abyssalPredation=1, abyssalFire=1, abyssalImmunity=1, abyssalVisuals=1, abyssalScanner=1;
    int ghoulEnabled=1, ghoulRaise=1, ghoulSummon=1, ghoulAura=1, ghoulPitchBlood=1, ghoulTrail=1, ghoulLighting=1;
    float ghoulChance=1.f, ghoulHealthMultiplier=4.f, ghoulRaiseSeconds=12.f, ghoulSummonSeconds=25.f;
    int bloodySoulEnabled=1, bloodySoulLimit=4, bloodySoulShot=1, bloodySoulBurn=1;
    int bloodySoulVisor=1, bloodySoulLighting=1, bloodySoulLiquid=1;
    float bloodySoulChance=20.f,bloodySoulSpeed=1.5f;
    int hellRevenantEnabled=1,hellRevenantFury=1,hellRevenantLighting=1;
    float hellRevenantChance=3.f,hellRevenantHealth=4.f,hellRevenantRadius=384.f,hellRevenantFurySpeed=1.25f;
    int demonMarineEnabled=1,demonMarineLimit=2,demonMarineLighting=1;
    int abaddonEnabled=1,azazelEnabled=1;
    int azazelNightOnly=0,azazelExplosiveResistance=0;
    float abaddonChance=8.f,azazelChance=2.f;
    int blotEnabled=1; float blotChance=6.f;
    int fleshWizardEnabled=1; float fleshWizardChance=5.f;
    int slimeWormEnabled=1; float slimeWormChance=8.f;
    int smallRatEnabled=1; float smallRatChance=15.f;
    int bloodGhostEnabled=1; float bloodGhostChance=10.f;
    int carrionnetteEnabled=1; float carrionnetteChance=8.f;
    int impTriteEnabled=1; float impTriteChance=12.f;
    float demonMarineChance=8.f,demonMarineHealth=240.f,demonMarineRain=15.f;
    int kineticFeedback=1, kineticCamera=1;
    int kineticShotgun=1, kineticSuperShotgun=1, kineticRocket=1, kineticBFG=1;
    float kineticCameraStrength=1.f;
    int kineticBody=1, kineticAudio=1, kineticPunch=1;
    float kineticBodyStrength=1.f, kineticVolume=.75f;
    int hitFlinch=1; // Living monsters flinch from hits, leaning with the push.
    float bodyMotionStrength=1; // How far death reactions and flinches throw the body (0.5-3).
    int flashlightShadows=1; // Things in the flashlight beam cast their silhouette on the wall behind.
    int flashlightMonsterAwareness=1;
    int classicFlashlight=1; // A shorter, warmer beam that raises light in steps to a little past full brightness, never further.
    int stippledShadows=1; // The flashlight's shadow edges, from walls and things, break into an ordered-dither stipple instead of a clean line.
     int softShotShadows=1; // Shots, projectiles and barrels light from a small body: shadow edges step per texel and soften into a dither.
    int softSprites=1; // Explosions and puffs stop slicing into walls; dithered toward floors.
    int heatHaze=0; // Stepped raster shimmer above lava, hot floors and flames.
    int eyeAdaptation=1; // 0 off, 1 smooth (default), 2 classic stepped.
    int splashes=1; // Ripple rings where things land or walk in liquids, spouts where shots hit them; bubbles and sinking in thick ones.
    int environmentalFootprints=0, footprintWater=1, footprintBlood=1, footprintMud=1;
    int footprintPersistence=1; // Short, Normal, Long
    int environmentEffects=1,pressureWaves=1,settlingDust=1,debrisLiquids=1,liquidRunoff=0,electricalDamage=1,rocketChunks=1;
    int hangingFragments=1,chainCollapses=1,collapseSize=12,effectBudget=128;
    int outdoorWind=1;
    float outdoorWindDensity=1;
    int dust=1; // Specks glinting in sunbeams and the flashlight beam.
    int embers=1; // A few sparks rising from flames, blown along by the game's wind.
    int authored=1; // Use Authored Episode Mood (Game_Mood): hand-picked lighting/weather for supported original maps; Off: derived look.
    int weather=1; // Rain: 0 never, 1 authored, 2 always, 3 dynamic weather.
    int atmosphericClock=0; // 0 authored, 1 gameplay clock, 2 computer local time.
    float atmosphericCycleMinutes=12.f;
    int stormMode=0; // 0 Off, 1 subtle, 2 normal, 3 dramatic; rain or a supported dry episode profile.
    int stormStrongFlashes=1; // Reduce lightning intensity for photosensitivity.
    int stormBolts=1; // World-anchored procedural sky bolts, Off for simple flashes.
    float stormVolume=75; // Thunder sample gain percentage, also respects SFX volume.
    int rainDetail=1; // Performance, Balanced, Immersive.
    int rainPuddles=1;
    int rainRunoff=1;
    int rainDripping=1;
    int weatherPenetration=1;
    int stormLayeredLightning=1;
    int stormEnvironmentalLight=1;
    int stormPixelFire=1;
    int stormWindMode=1;
    int stormAtmosphere=1; // Milestone C: gradual fronts, gusts, distant rain curtains and outdoor haze.
    int episodeAtmosphere=1; // Themed atmosphere effects profile: 0 Off, 1 authored, 2 Inferno, 3 Deimos, 4 follow SKY1/2/3, 5 Starport, 6 City, 7 Blood Hell.
    int episodeParticles=1; // 0 Low, 1 Normal, 2 High; capped episode particle budgets.
    int deimosFog=2; // D2.2: 0 Off, 1 Light, 2 Heavy (default), 3 Whiteout; Deimos only.
    int episodeLightning=1; // Episode-specific lightning presentation and dry storms; independent of the atmosphere effects profile.
    int infernoTreeStrikes=1; // D3: cosmetic, sky-exposed dead-tree strikes in Inferno/Blood Hell; no damage.
    int infernoCorpseStrikes=1;
    int immersiveSky=0; // Milestone C sky profiles: 0 Off, 1 Auto, 2 Rocky, 3 Ice, 4 Inferno, 5 City.
    int hellBloodEclipse=0;
    int eclipsePresentation=1,eclipseLivingCorona=1;
    float eclipseCoronaIntensity=1.f,eclipseWorldIntensity=1.f,eclipseScatterIntensity=1.f;
    int doom2DeepSky=0;
    // Dystopian Ambient 1.0: presentation only, independent of gameplay RNG.
    int dystopianProfile=0; // Off, Auto, Phobos, Deimos, Earth, Industrial, retired ID 6, Inferno.
    int dystopianDetail=3, dystopianDensity=0, dystopianPower=1;
    int dystopianLights=1, dystopianHaze=1, dystopianMotion=1;
    int dystopianHazeIntensity=100; // Architectural atmosphere, percent; old on/off remains authoritative.
    int doom2SkyVariant=0; // Stock SKY1/SKY4/RSKY1/RSKY2: manual when atmospheric cycle is off.
    int marsSky=0; // Optional fixed Mars disc, visual only, on recognized SKY1/SKY2.
    int skyFireSmoke=0;
    int reactiveDecorations=0;
    int destructibleOrganicDecorations=1;
    int organicImpactMotion=1,organicImpactBlood=1,organicImpactSounds=1;
    int organicDestructionIntensity=100; // Visual budget scaling only.
    int organicDecorationFeeding=0;
    int destructibleLightFixtures=1;
    int decorationAmbience=0; // Cosmetic corpse/decor ambience; off by default.
    int decorationInsects=2; // 0 Off, 1 Flies, 2 Flies and worms.
    int decorationDelay=1; // 0 Short, 1 Normal, 2 Long.
    int corpseDecomposition=0; // Independent cosmetic corpse drying, Off by default.
    int corpseDecayDelay=5; // Minutes until drying begins: 2, 5, 8 or 10.
    int wornPlates=1; // Plain metal plates (Game_WornPlate) show years of use: grime in the seams, dull blotches, scuffs near the floor.
    int windowStreaks=1; // Dark rain runs down the outside walls below windows, rusty on metal; inside too once rain blows through a broken one.
    int playerShadow=1; // The player's own sprite shadow from the sun or a strong light.
    int itemShadows=1;
    float itemShadowStrength=1.f;
    int doorLight=1; // Light from a bright room spills through a door as it opens.
    int movingRelight=1; // Baked lamp light, sun and local sky access refresh around moving sectors.
    int texelLight=1; // Baked light, sun and bounce blend per texture pixel instead of hard map cells.
    int skyLight=1; // Live atmospheric fill, using baked geometric sky visibility.
    int bakedAO=1; // Corners, ledges and alcoves darken, baked at level load.
    int thingShadows=1; // Decorations (columns, trees, hanging bodies) cast baked shadows.
    int lightFlow=1; // Brighter sectors light their neighbors through openings, flicker included.
    int ceilingCaustics=1; // Liquid caustics also ripple on the ceilings above.
    int causticsComputed=1; // Caustics are the light the liquid flat's waves gather, sharpening with distance from the water.
    int causticsGrow=1; // Caustic shapes grow from 2 to 4 units per texel with distance from the water.
    int causticsAngle=1; // Flashlight caustics follow how much the water reflects at the beam's angle.
    int causticsSway=1; // Caustics sway with the wave slope, more the farther the light travels.
    int causticsSprites=1; // Monsters and things near liquids catch the caustics too.
    int causticsShots=0; // Muzzle flashes and projectiles over liquids throw caustics, not just the flashlight.
    int dampShores=1; // Walls and banks just above liquids turn darker and damp up to a ragged line.
    int glowEdges=1; // Walls meeting nukage, slime or lava take the strip the game paints on its edge textures.
    int shoreRipples=1; // Liquids ripple a little where they meet walls, each in its own way.
    int sunDisc=1; // A faint sun in the sky where the baked sunlight comes from.
    int sunShafts=1; // Soft sunbeams slanting down through ceiling holes and windows, with the dust motes in them.
    float solarShaftDensity=40.f; // Natural solar volume density, 0..100.
    int sunScatter=1; // Sunbeams glow brighter seen toward the sun and fainter from behind it.
    int glossyScreens=1; // Monitor glass found in computer textures bulges, refracts the screen behind it and catches light.
    int liveReadouts=1; // The LED readouts painted into computer textures change their cells now and then (doom_screen_readouts).
    int glowingEyes=1; // The eyes painted into monster artwork glow in the dark, with bloom (sprite_eyes.h).
    int demonsImmersion=0;
    int cacodemonSaliva=1;
    int cacodemonAttackVapor=1;
    int painElementalEmbers=1;
    int windowGlass=1; // Windows found in the map get glass that reflects and shatters when shot through.
    int gunImpacts=1;
    int criticalParts=0; // Single-player sprite-based human headshots, player bullets only.
    int enhancedWeakPoints=0,weaponVulnerabilities=0,localizedInjuries=0;
    int elementalDot=0,combatMessages=0;
    int monsterEnvironmentDamage=0,monsterHazardAvoidance=1,acidCorpseDissolution=0;
    int environmentalCorpseReactions=1,lavaCorpseCombustion=1,hazardousSurfaceBloodSuppression=1;
    int environmentalGibletReactions=1,environmentalCorpseReactionSpeed=1;
    int acidSplatters=1,acidMonsterCoating=1;
    int corrosiveBarrels=0; // Persistent acid leaks and damaging pools from explosive barrels; classic behavior when off.
    int incendiaryBarrels=0;
    int speedrunHUD=0,speedrunAttempts=1,speedrunDeaths=1,speedrunStreak=1,speedrunAttemptTime=1,speedrunRuntime=1,speedrunDealt=1,speedrunTaken=1,speedrunAnchor=0,speedrunLayout=0;
    int speedrunOnly=0,speedrunMapName=1,speedrunSecrets=0,speedrunItems=0,speedrunHealth=0,speedrunArmor=0,speedrunAmmo=0;
    // Speedrun HUD 2.0: presentation only; Classic preserves existing appearance.
    int speedrunColorMode=0; // 0 Classic, 1 Colored, 2 Dynamic
    float speedrunColorIntensity=100;
    int speedrunKeys=0,speedrunKeyDisplay=0,speedrunTextShadow=0;
    int speedrunPlayerAnchor=1;
    float speedrunPlayerX=0,speedrunPlayerY=0;
    float speedrunX=0,speedrunY=0;
    int elementalCombatFX=0,advancedMonsterReactions=0;
    int eyeInjuries=0;
    int visibleEyeInjuries=1;
    int monsterBleeding=0,headshotFrenzy=0,monsterMetalSparks=1,headshotFeedback=2,headshotSound=1,monsterFeeding=0;
    int monsterSkinDamage=0; // Optional stock-art-only cosmetic torso/limb damage, derived from current HP.
    int breakableWalls=1;
    int throughWalls=0;
    int breachDoors=0;
    int keyArena=0,arenaRadius=512,monsterRecovery=1,boostChaingun=0;
    int monsterWeaponDrops=MONSTER_DROPS_CLASSIC;
    int healthRecovery=HEALTH_RECOVERY_CLASSIC;
    int doorBlowout=0;
    int keyDoorShield=1,switchDoorShield=1;
    int wallDamage=250;
    int deeperDig=0;
    int monsterSurfaceDamage=1;
    int playerSurfaceDamage=1;
    int doorSparks=1; // Cosmetic sparks along opening door tracks.
    int shootableLights=1; // Experiment: tech walls spark when shot; shots into a lamp or screen break its fixture and re-bake its light.
    int killShotsCarry=1; // With shootableLights: a hitscan shot that kills its target carries on to spark and break lights behind it.
    int glassReflections=1; // Experiment: the nearest window mirrors the world, drawn again like the liquid reflection.
    int weaponLighting=1; // The weapon's painted sheen and light come out at load; lights around the player relight it.
    int fluidGloves=0; int fluidBareHands=1; int fluidFastPistol=1;
    int combatNotices=1;
    int deathLoadLastSave=0,mapAutosave=0;
    int monsterHibernation=1,swarmDebug=0;
    int performanceTrace=0,performanceTraceTarget=60,performanceTraceMode=2;
    int performanceTraceDuration=500,performanceTraceDetail=1,performanceTraceAutoExport=1;
    int spriteFiltering=1;
    int ambushSightReuse=1;
    int fluidWeapons=1,fluidSounds=1,fluidMonsters=1;
    int wcfEnabled=0;
    int arcWireFlightDisruption=0;
    float wcfPickupChance=25.f,wcfBackpackChance=25.f;
    int wcfSniperZoom=4;
    std::array<int,32> wcfModules=[] { std::array<int,32> values{};values.fill(1);values[0]=0;return values; }();
    int fluidAmmunition=0,fluidAmmoHud=1,fluidAmmoNotices=1,fluidAmmoArtwork=1,fluidAmmoSound=1;
    float fluidSlugChance=5;
    int boloEnabled=1,boloArtwork=1,boloBleeding=1;
    float boloCapacity=12,boloChance=5;
    int hellfireEnabled=1,hellfireBlind=1,hellfireVisuals=1,hellfireChar=1,hellfireSteam=1,hellfireDrop=0;
    float hellfireCapacity=12,hellfireChance=5,hellfireBurn=5,hellfireBlindDuration=2;
    int infernalFX=1,infernalQuality=1,infernalSurface=1,infernalHeat=1,infernalStyle=2;
    float infernalDensity=40,infernalTurbulence=45,infernalSmoke=20,infernalEmission=40;
    bool fluidAmmoAssets=false;
    int fluidPlasma=0,fluidPlasmaProfile=2,fluidPlasmaHud=1;
    int fluidPlasmaFx=1,fluidPlasmaSound=1,fluidPlasmaPixels=1,plasmaProfileKey=0;
    bool fluidPlasmaAssets=false;
    int fireballWallMelt=1;
    float fireballWallMeltIntensity=75.f;
    int greenImpactFire=0;
    int revenantSoulRelease=0;
    int fluidRocketFire=1;
    int fluidFiringSmoke=1,fluidReloadSmoke=1,fluidHotSmoke=1,fluidSmokeBio=0,fluidIndoorSmoke=0;
    float fluidSmokeDuration=2;
    int fluidSawSmoke=1,fluidSawBlood=1,fluidIdleGestures=1;
    int materialRubble=1;
    int liquidProjectileImpacts=1;
    int progressiveGlass=1,glassQuality=2,glassThermal=1,glassPersistence=1,glassAcoustics=1,hiddenMachinery=1,adjacentReverb=1;
    int persistentPursuit=0,aggressiveAI=0,advancedTactics=0,impFireballAvoidance=0,monsterPatrols=0;
    int monsterSightRange=0,adaptiveSightProcessing=0,largeMapAttackGroups=0;
    int enhancedInvisibility=1; // Block ordinary idle acquisition while the powerup is active.
    float fluidGloveRed=239,fluidGloveGreen=239,fluidGloveBlue=239;
    float fluidShadeRed=2,fluidShadeGreen=2,fluidShadeBlue=2;
    // Sound, though graphics.cfg keeps it: the mixer is told in applySettings.
    int musicDevice=0; // What plays the music: 0 SoundFont, 1 OPL FM, 2 the Mac's own synthesizer.
    int sfxResampling=0; // Effects between their samples: 0 held (original sizzle), 1 cubic, 2 windowed sinc.
    float sfxTreble=1; // Made-up treble above the samples' own band, past Original playback (0-2).
    int roomAcoustics=1; // Echoes and a reverb tail measured from the room around the player.
    float reverbAmount=1; // How loud the echoes and tail are (0-2).
    int muffleWalls=1; // Sounds out of sight are muffled, more behind closed doors.
    int muffleDistance=1; // Far sounds lose their treble.
    int naturalFalloff=1; // Far sounds fade as in air (half as strong per doubled distance), not in DOOM's straight line.
    int madeImpacts=1; // Made-up sounds for sparks, lamps and screens dying, and glass breaking (audio/made_bank.h).
    int glassSound=0; // Which breaking glass: 0 the shatter, 1 the fracture (a branching crack front).
    int livingAcoustics=1;
    float livingAcousticsVolume=.65f;
    int livingCavern=1, livingOrganic=1, livingInfernal=1, livingRadioactive=1, livingElectrical=1;
    int dynamicWindAmbience=1; // Optional quiet intervals and storm-linked gusts.
    int ambience=1; // Lamps, machines, liquids, fire and wind sound where the map's textures show them.
    int alternativeComputerSounds=0; // Machine hum, hard-drive seeks and relay chatter in place of the computer bleeps.
    float ambienceAmount=1; // How loud the ambience is next to the effects (0-2).
    int footsteps=1; // The player's footsteps by floor, splashes in liquids, monsters splashing as they wade.
    // Performance: cheaper stand-ins for per-frame light work.
    int bakeOnlyLights=0; // Static lights only in the bake, with its light direction and flicker groups; pools as area lights.
    int gridSpriteLight=0; // Things take static light and their shadow light from a grid baked at level load.
    int unoccludedSurfaceLights=0; // Glowing textures' dynamic light skips wall tests; its gloss can show through walls.
    int fewerSurfaceLights=0; // Only the 8 nearest glowing-texture lights stay dynamic, not 24.
};
inline bool advancedGoreMode(const Settings &s) {return s.goreLevel==1||s.goreLevel==2;}
inline int effectiveLightingModel(const Settings &s) {
    return doom_lighting_model::effectiveModel(s.lightingModel,s.accelerated!=0,s.bakedLights!=0,s.emissive!=0);
}
inline bool sourceDrivenLighting(const Settings &s) {
    return doom_lighting_model::sourceDriven(effectiveLightingModel(s));
}
inline bool ragdollDeathsEnabled(const Settings &s) {return s.accelerated&&s.deathRagdoll;}
inline bool physicalBodiesEnabled(const Settings &s) {
    return ragdollDeathsEnabled(s)&&s.physicalBodies>=1&&s.physicalBodies<=2;
}
inline bool horrorGoreMode(const Settings &s) {return s.goreLevel==2;}

// glassFrame: on textures with monitor screens, where each glass pixel sits
// on its screen (see screen_glass.h); null otherwise. relief: on walls and
// flats, the bump slope and grain the shader shades them with (withRelief).
enum class SkyArtwork {
    Unknown,
    ColdMountains=SKY_ART_COLD_MOUNTAINS, RedMountains=SKY_ART_RED_MOUNTAINS,
    Inferno=SKY_ART_INFERNO, OrangeClouds=SKY_ART_ORANGE_CLOUDS, BrownClouds=SKY_ART_BROWN_CLOUDS,
    BurningCity=SKY_ART_BURNING_CITY, BloodHell=SKY_ART_BLOOD_HELL, Count
};
struct WallAmbienceRegion {
    std::array<int,4> bounds; // Half-open composite texel rectangle.
    bool bleeding;
    int bloodTint=0;
    bool chainedBaron=false;
};
struct Image {
    float emissionScale=1.f;
    bool recessedDownlight=false;
    std::array<std::array<float,3>,4> downlightBulbs{}; // U, V and relative output per bulb.
    int accentMaskKey=0;
    float accentCenterV=0.f;
    // R8 optical-only sprite mask, or a wall mask with eye texels removed.
    GpuTextureRef opticalMask;
    bool opticalMaskAttempted=false, opticalWallFiltered=false;
    std::vector<byte> opticalWallMask;
    // Optical-only metadata: never participates in light bake or world emission.
    GpuTextureRef lensWallMask;
    doom_lens::Anchor lensAnchor{},lensWallAnchor{};
    bool lensNamedFixture=false;
    float lensRegionWeight=0.f;
    bool opaque=true; SkyArtwork skyArtwork=SkyArtwork::Unknown; uint64_t skyPalette=0,skyFingerprint=0; unsigned livingProfile=0,livingVariant=0; std::array<int,4> livingBounds{}; std::vector<byte> pixels; GpuTextureRef texture,glassFrame,relief; int width=0,height=0,left=0,top=0; std::array<float,3> glow={1,1,1}; float glowWeight=0,glowHeight=0.85f; std::array<float,3> emissionColor={}; float emissionWeight=0,emissionCoverage=0,emissionU=0,emissionV=0; std::vector<byte> emission,screens,eyeDamageMask; std::vector<WallAmbienceRegion> wallAmbience; bool wallEyes=false; std::array<float,3> average={},brightest={}; bool averaged=false,brightened=false; bool leaded=false,liquidEmitter=false,switchIndicator=false;
    doom_material_light::Kind lightMaterial=doom_material_light::Kind::None;
    uint64_t explicitEmissionHash=0;
    doom_adaptive_kind adaptiveEmission=DOOM_ADAPTIVE_NONE;
    bool signalLED=false;
    int demonMouthEntry=-2; // Original sprite artwork: -2 unchecked, -1 unsupported, otherwise a stock table index.
};

// Frame profiling for the performance smoke test (I_Render3DProfile).
struct Profile { bool enabled=false; unsigned skip=0; const char *screenshotPath=nullptr; I_Render3DFrameProfile frame={}; };
extern Profile profile;

extern Settings settings;
extern CelestialSource activeCelestial;
extern float sunWeatherFactor;
float liveCelestialTransmission(); // Shared direct celestial weather/clock envelope.
// Optional atmospheric presentation controls for the sky backend.
bool atmosphericOpticsActive();
bool atmosphericRainActive();
float atmosphericCloudCoverage();
float atmosphericNightStars(const Image &sky);
float atmosphericTwilight(const Image &sky);
float atmosphericMoonShare();
float atmosphericSkyStorm();
std::array<float,3> marsSkyOptics(const Image &sky,bool deimosHD=false); // radius, visibility, phase
bool automaticCloudSky(const Image &sky);
extern SDL_Window *gameWindow;
extern FlashSet flashes;
// What the GPU gets: flashes with first/count into lightWords, the blockers
// and their per-direction slices (buildLightWords in scene3d/lights.cpp).
extern FlashSet gpuFlashes;
extern std::vector<std::array<uint32_t,4>> lightWords;
extern unsigned glassMaterialBase;
extern FogLights fogLights;
// The relit weapon's surroundings: ahead, behind, right, left, up, down (weaponDraws).
extern float weaponProbe[24];
extern std::vector<LightBlocker> lightBlockers;
/* Texture keys: wall index >=0, WAD lump = -1-lump. */
extern std::unordered_map<int,Image> images;
// Stable identities for independently rebuilt mesh sections. Offsets describe
// this frame's CPU batches; GPU residency validates the final vertex bytes.
struct VoxelInstance {
 int meshKey,imageKey;
 float origin[4],pivotLight[4],rotation[4],baked[4],localEye[4];
 unsigned shading[4];
};
extern std::vector<VoxelInstance> voxelDraws,voxelMirrorDraws;
std::vector<Vertex> voxelMesh(int key);
struct VertexSection {uint64_t id;size_t first,count;unsigned revision;uint64_t maskStamp=0;};
extern std::map<const std::vector<Vertex>*,std::vector<VertexSection>> vertexSections;
extern std::map<int,std::vector<Vertex>> batches,shadowBatches,decalBatches,effectBatches,effectAddBatches;
// The sprites of the glass mirror pass, seen from the mirrored eye, the
// player's own included (addThing in scene3d/geometry.cpp).
extern std::map<int,std::vector<Vertex>> mirrorBatches;
struct TranslucentWorldBatch {int texture;float distance;std::vector<Vertex> vertices;};
extern std::vector<TranslucentWorldBatch> translucentWorld;
extern std::map<int,std::vector<Vertex>> transferredSkies;
extern std::vector<Vertex> mistVertices,particleVertices,heatVertices;
// HDR-only rubble emission, depth tested before the bloom blur.
extern std::vector<Vertex> rubbleEmissionVertices,infernalEmissionVertices;
// Liquid crests (splash rings, shore ripples): brighten what is under them by
// one plus their color (crestPipeline).
extern std::vector<Vertex> crestVertices;
// Sunbeam ribbons, drawn additively in the mist pass.
extern std::vector<Vertex> shaftVertices;
// Sky ceilings and sky walls, drawn into depth with the sky shader.
extern std::vector<Vertex> skyVertices;
// Window panes (scene3d/windows.cpp), blended over the finished world by glass.frag.
extern std::vector<Vertex> glassVertices;
// With glass reflections: whether the world is mirrored in a window this
// frame, that pane's plane (unit normal toward the eye, offset), and how far
// it has faded in from its probe since it became the mirror (0-1).
extern bool glassMirrorActive;
extern float glassMirrorPlane[4],glassMirrorFade;
// Glass reflection probes: cube maps captured from in front of each window
// on each side, for panes without the live mirror. at: where; low/high: the
// room's box, which reflected rays are projected onto for parallax. The
// backend renders glassCaptures this frame into its probe atlas, which it
// reallocates when glassProbeSerial changes.
constexpr size_t maxGlassProbes=64;
constexpr int glassProbeSize=64;
struct GlassProbe { float at[3],low[3],high[3]; };
extern std::vector<GlassProbe> glassProbes;
extern std::vector<int> glassCaptures;
extern unsigned glassProbeSerial;
// Counts settings changes, so what is built from them (probes) can redo it.
extern unsigned settingsSerial;
extern GpuTextureRef seamTexture,contactTexture,cloudTexture,wallBakeTexture,flatLightTexture,causticTexture,causticPattern,shoreTexture;
// Bake-only lights: where static light comes from, per wall atlas texel and
// floor/ceiling cell (see bakeLights).
extern GpuTextureRef wallDirectionTexture,flatDirectionTexture;
extern float reflectionPlane;
extern bool reflectionActive;
extern bool worldPending,screenshotPending,flashlightOn;
extern float pitch;

// Screen layout of the world view and the 4:3 HUD in render-target pixels.
struct FrameView {
    Uniforms camera;
    float uiX,uiY,uiWidth,uiHeight,worldX,worldY,worldW,worldH;
    OpticalPassPolicy optical;
    // Full-image UV, strength and source-specific visibility probe geometry.
    std::array<doom_lens::Projected,doom_lens::slots> lensSources{};
    float chromaticDisplacement;
    float visor[4],visorFilm[4]; // curve, edge, water, blood; time, blood age, seed, enabled + crimson film
    float visorLiquid[4],visorWetState[4],visorStainPos[4][4],visorStainData[4][4];
    bool visorActive;
    float overlayRects[3][4]; // Two speedrun panels and the crosshair, in render-target pixels.
};
// frameMean and cycleMean (liquid flats only): the shown frames' average color
// at the crossfade, and the whole animation's; cycleMean's alpha is how much
// of the artwork's contrast stays far away (0: not a liquid, no fade);
// frameMean's alpha packs material bits 0-3, worn-plate bit 4 and optional
// Living Surface profile above bit 4 (surfaceBinding in scene3d/scene.cpp).
// For a profiled nonliquid, frameMean.rgb and cycleMean.r hold the patch rectangle; cycleMean.g holds its variant.
void prepareOpticalWallMask(Image &image);
float lensWallEligibility(const Image &image);
struct SurfaceBinding { Image *image,*next; float blend; std::array<float,4> frameMean{},cycleMean{}; bool poolBloom=false; std::array<float,4> wallEyeViewer{}; };
struct SpriteDraw { const Image *image; std::vector<Vertex> vertices; bool additive=false; };

// Lifecycle: init reads options and graphics.cfg, the backend may override
// them, then applySettings installs the engine hooks.
void sceneInit(SDL_Window *window);
void sceneShutdown();
void applySettings();
void settingsChanged();
void buildCloudTexture();
// Small procedural liquid material maps; reset with all renderer images.
const GpuTextureRef &liquidDetailMap(unsigned kind);
// Binary HD scenery resources; bitmask includes main and transferred skies.
const std::array<GpuTextureRef,2> &hdArtworkFor(int profile);
void retainHDArtwork(unsigned required);
void resetHDArtwork();
void prepareMarsArtwork();
void resetMarsArtwork();
extern GpuTextureRef marsArtwork;
Image &wallImage(int index);
const GpuTextureRef &skyDepthTexture(const Image &sky);
struct SkyPaintedScenery {
    GpuTextureRef texture;
    float firstRow=0;
};
const SkyPaintedScenery *skyPaintedScenery(const Image &sky);
struct SkyAtmosphereProfile;
struct SkyFireSmokeGpuBlock;
// Atlas and projection data shared by every pass that draws a depth scene.
struct SkyDepthScene {
    GpuTextureRef atlas;
    std::array<float,4> shells{}; // middle/near radii, then their radial thicknesses
    float firstRow=0;             // normalized source row of the highest solid texel
    float farRadius=0,farFirstRow=0; // optional distant scenery in the same atlas
    enum class Style : uint8_t { City, Mountains, ShapedTerrain };
    Style style=Style::City;
    float backdropOpacity=0;
    float terrainExtinction=0;
    std::array<float,2> duskAngles{}; // stable shaped-terrain valley yaw/elevation, radians
    const SkyAtmosphereProfile *atmosphere=nullptr;
    std::shared_ptr<const SkyFireSmokeGpuBlock> mist;
};
const SkyDepthScene &skyDepthScene(const Image &sky);
extern std::array<float,3> skyDepthOrigin;
Image &lumpImage(int lump,bool flat);
// Builds the camera, layout and (when the world is visible) all geometry and lights.
FrameView prepareFrame(int width,int height,performance::Frame *trace=nullptr);
void applyPerformanceTraceSettings();
void capturePerformanceView(performance::Frame &frame,const Uniforms &camera);
void capturePerformanceEvidence(const performance::Frame &frame,const Uniforms &camera,performance::Evidence &evidence);
// Level loading (loading.cpp): when loadPending, the backend calls
// runLoading before drawing the frame. It does the frame's level building
// and bakes while show draws the loading screen (level or other title, the
// current stage, 0-1 done), from the calling thread, a few times a second.
using LoadingShow=void(*)(const char *title,const char *stage,float fraction);
bool loadPending();
void runLoading(int width,int height,LoadingShow show);
struct SpeedrunAtlasPanel { int x=0,width=0,height=0; };
extern std::array<SpeedrunAtlasPanel,2> speedrunAtlasPanels;
inline bool speedrunOnlyHud(const Settings &s) {return s.accelerated&&s.speedrunHUD&&s.speedrunOnly;}
std::vector<unsigned> hudPixels(const unsigned *pixels,int renderW,int renderH);
extern GpuTextureRef keyHandTextures[6];
extern float keyHandAspect[6],keyHandVisible,keyWeaponDrop;
extern int keyHandIndex;
extern float cornerPeekRoll;
extern float cornerPeekAim[2];
extern GpuTextureRef toastyTexture,romeroTexture;
extern GpuTextureRef arcadePodiumTexture;
extern float romeroAge,romeroAspect;
extern int romeroCorner;
extern float toastyVisible,toastyAspect;
std::vector<std::array<float,4>> sectorInfo();
SurfaceBinding surfaceBinding(int key);
std::vector<SpriteDraw> weaponDraws(const Uniforms &camera);
std::vector<Vertex> crosshairVertices(float worldW,float worldH);
void screenQuad(std::vector<Vertex> &out,float x,float y,float w,float h,float u0,float v0,float u1,float v1,float light=1,unsigned mode=MODE_SCREEN);
// 32Ã‚Â³ nearest-palette lookup, BGRA, indexed (b*32+g)*32+r.
std::vector<unsigned> paletteLUTColors(const unsigned *palette);
bool renderCheckDue();
void saveScreenshot(const void *bgra,int width,int height,int stride);
void updateTitle(int width,int height,const char *renderer);
} // namespace doom3d
#endif



