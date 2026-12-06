// Real F4 handlers and CPU painter. No GPU windows or image captures.
extern "C" {
#include "../platform/audio/made_bank.h"
}
extern "C" const made_sample_t *MadeBank_Loop(int, int) { return nullptr; }
extern "C" int Game_WadKind() { return 0; }
extern "C" {
#include "p_local.h"
#include "d_main.h"
#include "m_argv.h"
#include "sounds.h"
}
#include "../platform/settings_menu.cpp"
#include <map>
#include <set>
static int applied=0,checks=0;
static bool opticalOnly=false;
namespace doom3d {Settings settings;void settingsChanged(){++applied;}bool voxelDetected(){return false;}}
int gpuMaxSamples(){return 8;}
extern "C" {
int Game_HasEffect(game_effect){return 1;}
int Game_FontLump(int c){char name[16];snprintf(name,sizeof(name),"STCFN%03d",c);return W_CheckNumForName(name);}
int Game_FontSpacing(){return 1;}
int Game_MenuSound(game_menu_sound){return sfx_swtchn;}
}
static void check(bool ok,const char *message){++checks;if(!ok){fprintf(stderr,"FAIL F4: %s\n",message);std::exit(1);}}
static void choose(const char *key){check(selectSetting(key),"setting reachable");}
static void type(const char *s){for(;*s;++s)I_Render3DSettingsKey(*s==' '?SDL_SCANCODE_SPACE:SDL_SCANCODE_A+*s-'a',0);}
static void paint(){std::vector<unsigned> pixels((size_t)width*height);I_Render3DSettingsDraw(pixels.data());check(pixels.front()==backdrop&&pixels.back()==backdrop,"plain painter borders");}
static void runDystopian(){
 R_BeforeTic=nullptr;
 settings.accelerated=1;
 settings.immersiveSky=1;
 settings.doom2DeepSky=1;
 I_Render3DSettingsMenu();
 choose("dystopian_detail");
 check(panel.draft.dystopianProfile==0&&panel.draft.dystopianDetail==3&&!selectedOption().isEnabled(panel.draft),
       "Dystopian Ambient defaults off and retains High detail");
 choose("dystopian_profile");
 I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);
 choose("dystopian_detail");
 check(selectedOption().isEnabled(panel.draft)&&!strcmp(currentPage().title,"Dystopian Ambient"),
       "Auto enables the Dystopian Ambient detail control");
 I_Render3DSettingsKey(SDL_SCANCODE_LEFT,0);
 check(panel.draft.dystopianDetail==2,"F4 selects Medium architectural detail");
 I_Render3DSettingsKey(SDL_SCANCODE_LEFT,0);
 check(panel.draft.dystopianDetail==1,"F4 selects the Low procedural tier");
 I_Render3DSettingsKey(SDL_SCANCODE_F4,0);
 check(!panel.open&&applied==1&&settings.dystopianProfile==1&&settings.dystopianDetail==1,
       "F4 applies the architectural profile and detail");
 FILE *file=tmpfile();
 check(file!=nullptr,"isolated architectural profile");
 writeOptions(file,settings);
 rewind(file);
 Settings restored;
 char line[512],key[128];
 double value;
 while(fgets(line,sizeof(line),file))
  if(sscanf(line,"%127s %lf",key,&value)==2)readOption(restored,key,value);
 fclose(file);
 finishReading(restored);
 check(restored.dystopianProfile==1&&restored.dystopianDetail==1,"architectural settings round-trip");
 printf("PASS Dystopian Ambient F4: %d checks\n",checks);
 std::exit(0);
}
static void run(){
 R_BeforeTic=nullptr;I_Render3DSettingsMenu();check(panel.tabs.size()==16&&panel.tabs.size()<=(size_t)visibleLines,"all categories fit sidebar");
 std::map<std::string,Option> registry;std::set<std::string> seen;
 for(auto &t:optionTabs(panel.draft))for(auto &s:t.sections)for(auto &o:s.options)if(o.key&&*o.key)check(registry.emplace(o.key,o).second,"unique registry keys");
 for(size_t t=0;t<panel.tabs.size();++t){selectTab((int)t);int n=(int)currentPages().size();check(n>0,"category has sections");
  for(int p=0;p<n;++p){selectPage(p);check(hasSelection(),"page has controls");
   for(auto &s:currentPage().sections)for(auto &o:s.options)if(o.key&&*o.key){check(seen.insert(o.key).second,"setting appears once");const auto &a=registry.at(o.key);check(o.kind==a.kind&&o.flag==a.flag&&o.number==a.number&&o.enabled==a.enabled&&o.values==a.values&&o.low==a.low&&o.high==a.high&&o.step==a.step,"binding, dependencies and ranges retained");}
   loadFont();check(pageTabEdge(0)==leftColumn*cellWidth&&pageTabEdge(n)==rightColumn*cellWidth,"sub-tabs fit pane");paint();
   I_Render3DSettingsKey(SDL_SCANCODE_E,0);check(panel.page==(p+1)%n,"E wraps sections");I_Render3DSettingsKey(SDL_SCANCODE_Q,0);check(panel.page==p,"Q reverses sections");
   int next=(p+1)%n;I_Render3DSettingsClick((pageTabEdge(next)+pageTabEdge(next+1))/2,cellHeight+8,1);check(panel.page==next,"mouse sub-tab selection");
   if(n>1){check(selectedOption().flag==&panel.page,"controller-accessible page choice");I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);check(panel.page==(next+1)%n,"choice changes page");}
  }
 }
 check(seen.size()==registry.size(),"all settings reachable exactly once");
 Settings optics;
 check(!optics.opticalGlow&&optics.opticalGlowIntensity==.35f&&optics.opticalBloom==1&&
       optics.opticalBloomIntensity==.65f,"old profiles keep independent optical defaults");
 const auto &glowToggle=registry.at("optical_glow"),&glowIntensity=registry.at("optical_glow_intensity");
 optics.accelerated=optics.emissive=1;
 check(glowToggle.isEnabled(optics)&&!glowIntensity.isEnabled(optics),"Glow dependent controls");
 readOption(optics,"optical_bloom",0);
 readOption(optics,"optical_glow",1);
 readOption(optics,"optical_glow_intensity",4);
 check(glowIntensity.isEnabled(optics)&&optics.opticalGlowIntensity==1.5f,"Glow intensity clamps with Bloom off");
 FILE *opticalFile=tmpfile();
 check(opticalFile!=nullptr,"isolated optical settings");
 writeOptions(opticalFile,optics);
 rewind(opticalFile);
 Settings opticalReload;
 char opticalLine[512],opticalKey[128];double opticalValue;
 while(fgets(opticalLine,sizeof(opticalLine),opticalFile))
   if(sscanf(opticalLine,"%127s %lf",opticalKey,&opticalValue)==2)readOption(opticalReload,opticalKey,opticalValue);
 fclose(opticalFile);
 finishReading(opticalReload);
 check(opticalReload.opticalGlow==1&&opticalReload.opticalBloom==0&&
       opticalReload.opticalGlowIntensity==1.5f,"independent optical settings round-trip");
 if(opticalOnly) {
  panel.draft.accelerated=panel.draft.emissive=panel.draft.opticalGlow=1;
  panel.draft.opticalGlowIntensity=1.5f;
  choose("optical_glow_intensity");
  check(!strcmp(panel.tabs[panel.tab].title,"Lighting")&&
        !strcmp(currentPage().title,"Optical effects"),"Glow is in the optical group");
  I_Render3DSettingsKey(SDL_SCANCODE_R,0);
  check(panel.draft.opticalGlowIntensity==.35f,"F4 resets intensity to its default");
  choose("optical_glow");
  I_Render3DSettingsKey(SDL_SCANCODE_R,0);
  check(!panel.draft.opticalGlow,"F4 resets Glow to Off");
  printf("PASS Optical Glow F4 settings\n");
  std::exit(0);
 }
 Settings ammunition;
 check(!ammunition.fluidAmmunition&&ammunition.fluidAmmoHud&&ammunition.fluidAmmoNotices&&
       ammunition.fluidAmmoArtwork&&ammunition.fluidAmmoSound&&ammunition.fluidSlugChance==5,
       "older profiles default to Fluid Ammunition off with a five-percent box chance");
 const auto &ammoMaster=registry.at("fluid_ammunition");
 const auto &ammoHud=registry.at("fluid_ammo_hud");
 const auto &ammoSound=registry.at("fluid_ammo_sound");
 check(!ammoMaster.isEnabled(ammunition),"ammunition requires the artwork pack");
 ammunition.fluidAmmoAssets=true;
 ammunition.accelerated=1;
 check(ammoMaster.isEnabled(ammunition)&&!ammoHud.isEnabled(ammunition),"ammunition children depend on the master");
 readOption(ammunition,"fluid_ammunition",1);
 readOption(ammunition,"fluid_ammo_artwork",0);
 readOption(ammunition,"fluid_slug_chance",25);
 check(ammoHud.isEnabled(ammunition)&&ammoSound.isEnabled(ammunition)&&
       !ammunition.fluidAmmoArtwork&&ammunition.fluidSlugChance==25,"ammunition settings deserialize");
 ammunition.fluidSounds=0;
 check(!ammoSound.isEnabled(ammunition)&&ammoHud.isEnabled(ammunition),"audio also requires Fluid Weapons SFX");
 Settings plasma;
 check(!plasma.fluidPlasma && plasma.fluidPlasmaProfile==2 && !plasma.plasmaProfileKey &&
       plasma.fluidPlasmaFx && plasma.fluidPlasmaSound && plasma.fluidPlasmaPixels,
       "older profiles default to Fluid Plasma off with an unbound mode action");
 const auto &plasmaMaster=registry.at("fluid_plasma");
 const auto &plasmaBinding=registry.at("key_plasma_profile");
 check(!plasmaMaster.isEnabled(plasma),"plasma requires artwork");
 plasma.accelerated=1;plasma.fluidPlasmaAssets=true;
 readOption(plasma,"fluid_plasma",1);
 readOption(plasma,"key_plasma_profile",SDL_SCANCODE_V);
 check(plasmaMaster.isEnabled(plasma) && plasmaBinding.isEnabled(plasma) &&
       plasma.plasmaProfileKey==SDL_SCANCODE_V && !plasma.fluidAmmunition,"independent plasma controls");
 readOption(plasma,"fluid_plasma_profile",0);
 check(!plasmaBinding.isEnabled(plasma) && plasma.fluidPlasmaProfile==0,"fixed profile disables mode binding");
 Settings footprintDefaults;
 check(!footprintDefaults.environmentalFootprints&&footprintDefaults.footprintWater&&
       footprintDefaults.footprintBlood&&footprintDefaults.footprintMud&&footprintDefaults.footprintPersistence==1,
       "Footprints default off with all materials and Normal persistence selected");
 const auto &master=registry.at("environmental_footprints");
 const auto &water=registry.at("footprint_water");
 check(!water.isEnabled(footprintDefaults),"Footprint children depend on the master");
 readOption(footprintDefaults,"environmental_footprints",1);
 footprintDefaults.accelerated=1;footprintDefaults.blood=0;
 check(master.isEnabled(footprintDefaults)&&water.isEnabled(footprintDefaults),"Footprints are independent of global blood");
 footprintDefaults.accelerated=0;
 check(!master.isEnabled(footprintDefaults)&&!water.isEnabled(footprintDefaults),"Classic disables footprint controls");
 readOption(footprintDefaults,"footprint_water",0);
 check(!footprintDefaults.footprintWater&&footprintDefaults.footprintBlood&&footprintDefaults.footprintMud,
       "Footprint material choices are independent");
 readOption(footprintDefaults,"footprint_persistence",2);
 readOption(footprintDefaults,"footprint_persistence",3);
 check(footprintDefaults.footprintPersistence==2,"Invalid footprint persistence leaves the previous valid choice");
 choose("environmental_footprints");
 check(!strcmp(panel.tabs[panel.tab].title,"Atmosphere"),"Footprints appear in Atmosphere");
 Settings illumination;
 check(illumination.lightingModel==doom_lighting_model::Enhanced,"older profiles default to Enhanced");
 for(int model:{0,1,2}) {
  readOption(illumination,"lighting_model",model);
  check(illumination.lightingModel==model,"illumination presets deserialize");
 }
 readOption(illumination,"lighting_model",3);
 check(illumination.lightingModel==2,"invalid illumination choice is ignored");
 choose("lighting_model");check(!strcmp(panel.tabs[panel.tab].title,"Lighting"),"illumination choice is on the Lighting tab");
 panel.draft.accelerated=panel.draft.bakedLights=panel.draft.emissive=1;
 I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);
 check(panel.draft.lightingModel==2&&settings.lightingModel==0,"F4 selects Physical in the draft");
 for(int Settings::*prerequisite:{&Settings::accelerated,&Settings::bakedLights,&Settings::emissive}) {
  panel.draft.*prerequisite=0;
  check(!selectedOption().isEnabled(panel.draft)&&effectiveLightingModel(panel.draft)==0,"missing prerequisite falls back to Enhanced");
  I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);
  check(panel.draft.lightingModel==2,"disabled control preserves the requested model");
  panel.draft.*prerequisite=1;
  check(effectiveLightingModel(panel.draft)==2,"restored prerequisite restores Physical");
 }
 panel.draft.dimLitRooms=1;
 for(const char *key:{"dim_lit_rooms","unlit_darkening"}) {
  choose(key);check(!selectedOption().isEnabled(panel.draft),"source-driven mode disables Enhanced room controls");
 }
 choose("lighting_model");I_Render3DSettingsKey(SDL_SCANCODE_R,0);
 check(panel.draft.lightingModel==0&&panel.draft.dimLitRooms,"reset restores Enhanced and preserves room controls");
 choose("unlit_darkening");check(selectedOption().isEnabled(panel.draft),"Enhanced restores interaction with room controls");
 FILE *illuminationFile=tmpfile();check(illuminationFile!=nullptr,"isolated illumination profile");
 writeOptions(illuminationFile,illumination);rewind(illuminationFile);
 Settings restoredIllumination;char illuminationLine[512];int storedModel=-1;
 while(fgets(illuminationLine,sizeof(illuminationLine),illuminationFile))
  if(sscanf(illuminationLine,"lighting_model %d",&storedModel)==1)break;
 fclose(illuminationFile);readOption(restoredIllumination,"lighting_model",storedModel);
 check(restoredIllumination.lightingModel==2,"illumination choice round-trips");
 Settings kh3;
 check(kh3.wounds==1,"wounds default to Classic");
 for(int mode:{0,1,2}) {
  readOption(kh3,"wounds",mode);
  check(kh3.wounds==mode,"all three wound presentation values deserialize");
 }
 readOption(kh3,"wounds",3);
 check(kh3.wounds==2,"invalid wound presentation values are ignored");
 kh3.accelerated=1;kh3.blood=1;kh3.goreFragments=1;kh3.goreHeads=1;kh3.goreLevel=1;
 for(const char *key:{"gore_recognizable_gibs","gore_fatal_appearance"}) {
  check(*registry.at(key).flag==1&&!registry.at(key).isEnabled(kh3),"new gore options default on behind Horror");
  kh3.goreLevel=2;
  check(registry.at(key).isEnabled(kh3),"new gore options are available in Horror");
  kh3.goreLevel=1;
 }
 check(Settings{}.acidSplatters==1&&Settings{}.acidMonsterCoating==1&&!Settings{}.corrosiveBarrels,"acid visual defaults preserve the master default");
 choose("acid_splatters");check(!strcmp(panel.tabs[panel.tab].title,"Combat")&&!strcmp(currentPage().title,"Barrels"),"acid settings appear with barrel controls");
 Settings acidSettings;acidSettings.accelerated=1;check(!selectedOption().isEnabled(acidSettings),"acid visuals require their master");
 acidSettings.corrosiveBarrels=1;check(selectedOption().isEnabled(acidSettings),"acid visuals enable with their master");
 choose("acid_monster_coating");acidSettings.acidSplatters=0;check(!selectedOption().isEnabled(acidSettings)&&acidSettings.acidMonsterCoating==1,"disabled parent preserves coating preference");
 readOption(acidSettings,"acid_splatters",0);readOption(acidSettings,"acid_monster_coating",0);
 check(!acidSettings.acidSplatters&&!acidSettings.acidMonsterCoating,"acid settings deserialize through the canonical registry");
 choose("physical_bodies");check(!strcmp(panel.tabs[panel.tab].title,"Combat")&&!strcmp(currentPage().title,"Deaths"),"Physical Bodies is under Combat / Deaths");
 Settings physical;physical.accelerated=1;
 check(!physical.deathRagdoll&&!physical.physicalBodies&&physical.physicalBodyContacts&&physical.physicalBodyStableCards,"Physical Bodies defaults to Legacy");
 readOption(physical,"physical_bodies",2);
 check(!selectedOption().isEnabled(physical)&&!physical.deathRagdoll,"Physical Bodies never enables ragdoll deaths");
 readOption(physical,"ragdoll_deaths",1);fitGame(physical);
 check(selectedOption().isEnabled(physical)&&physicalBodiesEnabled(physical)&&physical.physicalBodies==2,"Physical Bodies enables with explicit ragdoll deaths");
 choose("fatal_headshot_effects");
 check(!strcmp(currentPage().title,"Deaths")&&selectedOption().isEnabled(physical)&&!physical.fatalHeadshotEffects,
       "Find locates Fatal Headshot Effects alongside Ragdoll deaths, defaulting to Off");
 readOption(physical,"fatal_headshot_effects",1);
 check(physical.fatalHeadshotEffects==1,"Natural headshot mode deserializes");
 readOption(physical,"fatal_headshot_effects",2);
 check(physical.fatalHeadshotEffects==2,"Horror headshot mode deserializes");
 physical.deathRagdoll=0;
 check(!selectedOption().isEnabled(physical)&&physical.fatalHeadshotEffects==2,"Ragdoll toggle preserves the headshot mode preference");
 choose("physical_body_stable_cards");physical.accelerated=0;
 check(!selectedOption().isEnabled(physical)&&physical.physicalBodyStableCards,"software renderer preserves the stable sprite preference");
 Settings environment;
 environment.accelerated=1;
 check(environment.environmentalCorpseReactions&&environment.lavaCorpseCombustion&&
       environment.hazardousSurfaceBloodSuppression&&environment.environmentalGibletReactions&&
       environment.environmentalCorpseReactionSpeed==1&&!environment.acidCorpseDissolution,
       "Environmental defaults preserve the existing acid preference");
 choose("environmental_corpse_reaction_speed");
 readOption(environment,"environmental_corpse_reaction_speed",2);
 check(environment.environmentalCorpseReactionSpeed==2&&selectedOption().isEnabled(environment),
       "Fast environmental reaction speed loads through the native registry");
 readOption(environment,"environmental_corpse_reactions",0);
 check(!selectedOption().isEnabled(environment)&&environment.environmentalCorpseReactionSpeed==2,
       "Master switch gates the speed control and retains its preference");
 auto original=panel.tabs;for(int i=0;i<25;++i){auto t=panel.tabs[0];t.title="Extra category";panel.tabs.push_back(std::move(t));}selectTab((int)panel.tabs.size()-1);check(panel.tab-panel.tabScroll<visibleLines,"sidebar overflow scrolls");I_Render3DSettingsClick(24,listRow*cellHeight+8,1);check(panel.tab==panel.tabScroll,"sidebar click after scroll");panel.tabs=std::move(original);selectTab(0);paint();
 choose("window_strength");check(!strcmp(panel.tabs[panel.tab].title,"Lighting")&&!strcmp(currentPage().title,"Windows"),"window settings located correctly");panel.draft.bakedLights=0;panel.draft.windowLight=1;float strength=panel.draft.windowStrength;check(!selectedOption().isEnabled(panel.draft)&&dependencyHint(selectedOption()).find("Lighting / Baked")!=std::string::npos,"dependency points to correct sub-tab");I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);check(panel.draft.windowStrength==strength,"disabled controls locked");
 choose("fov");I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);I_Render3DSettingsKey(SDL_SCANCODE_TAB,0);check(panel.draft.fov==95&&settings.fov==90,"navigation preserves draft only");choose("fov");I_Render3DSettingsKey(SDL_SCANCODE_R,0);check(panel.draft.fov==90,"reset default");I_Render3DSettingsKey(SDL_SCANCODE_F10,0);check(!panel.open&&applied==0&&settings.bakedLights,"discard draft");
 check(I_TestSettingsControls()==1,"real key binding and dependency controls");
 I_Render3DSettingsMenu();I_Render3DSettingsKey(SDL_SCANCODE_F,0);type("baked light");check(panel.finding&&hasSelection(),"word search");bool found=false;for(size_t i=0;i<panel.lines.size();++i)if(!strcmp(panel.lines[i].option->key,"baked_lights")){panel.selected=(int)i;found=true;break;}check(found&&panel.lines[panel.selected].location=="Lighting / Baked","search location breadcrumb");I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);int before=panel.draft.bakedLights;I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);check(panel.draft.bakedLights==!before&&settings.bakedLights==before,"search edits real draft");I_Render3DSettingsKey(SDL_SCANCODE_R,0);check(panel.draft.bakedLights==before,"search reset");I_Render3DSettingsKey(SDL_SCANCODE_ESCAPE,0);check(panel.open&&!searching(),"Escape exits find without apply");
 I_Render3DSettingsKey(SDL_SCANCODE_F,0);type("window");I_Render3DSettingsKey(SDL_SCANCODE_MINUS,1);type("strength");check(panel.lines.size()==1&&!strcmp(panel.lines[0].option->key,"window_strength"),"config key search supports underscore");I_Render3DSettingsKey(SDL_SCANCODE_ESCAPE,0);
 I_Render3DSettingsKey(SDL_SCANCODE_F,0);type("qerzxy");check(panel.lines.empty(),"empty search state");paint();I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);for(int key:{SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_HOME,SDL_SCANCODE_END,SDL_SCANCODE_R,SDL_SCANCODE_RIGHT})I_Render3DSettingsKey(key,0);check(!hasSelection()&&panel.open,"empty search navigation safe");I_Render3DSettingsKey(SDL_SCANCODE_F10,0);check(applied==0,"discard from find");
 I_Render3DSettingsMenu();choose("immersive_sky");for(int i=0;i<6;++i)I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);check(panel.draft.immersiveSky==0,"six sky profiles cycle");choose("hell_blood_eclipse");check(!panel.draft.hellBloodEclipse&&!selectedOption().isEnabled(panel.draft),"eclipse defaults off and needs immersive sky");choose("immersive_sky");I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);choose("hell_blood_eclipse");check(selectedOption().isEnabled(panel.draft),"eclipse supports Auto");I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);
 check(!registry.count("artwork_sky_depth")&&!registry.count("atmospheric_cloud_depth"),"superseded sky controls removed");
 choose("sky_fire_smoke");check(!panel.draft.skyFireSmoke&&!selectedOption().isEnabled(panel.draft),"sky fire defaults off and requires Deep Sky");
 choose("doom2_deep_sky");check(!panel.draft.doom2DeepSky&&selectedOption().isEnabled(panel.draft),"Sky Environment 2.0 defaults off and supports Auto");
 Settings withoutSky=panel.draft;withoutSky.immersiveSky=0;check(!selectedOption().isEnabled(withoutSky),"Sky Environment 2.0 requires immersive sky");
 readOption(withoutSky,"artwork_sky_depth",1);readOption(withoutSky,"atmospheric_cloud_depth",1);
 check(!withoutSky.doom2DeepSky,"removed flags do not change Sky Environment 2.0");
 I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);
 choose("sky_fire_smoke");check(selectedOption().isEnabled(panel.draft),"Deep Sky enables editing sky fire");
 I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);
 Settings withoutDeepSky=panel.draft;withoutDeepSky.doom2DeepSky=0;
 check(withoutDeepSky.skyFireSmoke&&!selectedOption().isEnabled(withoutDeepSky),"sky fire preference is independent of Deep Sky");
 choose("living_surfaces");I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);choose("living_intensity");I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);
 choose("speedrun_hud");I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);choose("speedrun_layout");I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);
 choose("gore_body_damage");check(!strcmp(panel.tabs[panel.tab].title,"Combat")&&!strcmp(currentPage().title,"Gore"),"Body damage is under Combat / Gore");
 check(*selectedOption().flag==1,"Body damage defaults on");
 panel.draft.accelerated=1;panel.draft.blood=1;panel.draft.goreLevel=1;
 check(selectedOption().isEnabled(panel.draft),"Body damage is editable in Enhanced mode");
 I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);
 choose("monster_weapon_drops");I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);I_Render3DSettingsKey(SDL_SCANCODE_RIGHT,0);I_Render3DSettingsKey(SDL_SCANCODE_F4,0);check(!panel.open&&applied==1&&settings.doom2DeepSky&&settings.hellBloodEclipse&&settings.livingSurfaces&&settings.livingIntensity==3&&settings.speedrunLayout==2&&settings.monsterWeaponDrops==MONSTER_DROPS_SCARCE,"F4 applies cross-category edits");
 FILE *file=tmpfile();check(file!=nullptr,"isolated profile");writeOptions(file,settings);rewind(file);Settings restored;char line[512],key[128];double value;std::set<std::string> written;while(fgets(line,sizeof(line),file))if(sscanf(line,"%127s %lf",key,&value)==2){check(written.insert(key).second,"writer keys unique");readOption(restored,key,value);}fclose(file);finishReading(restored);check(restored.doom2DeepSky&&restored.hellBloodEclipse&&restored.livingSurfaces&&restored.livingIntensity==3&&restored.speedrunLayout==2&&restored.monsterWeaponDrops==MONSTER_DROPS_SCARCE,"profile values round-trip");
 I_Render3DSettingsMenu();choose("encounter_director_enabled");I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);choose("encounter_debug");bool reset=false;for(size_t i=0;i<panel.lines.size();++i)if(panel.lines[i].option&&panel.lines[i].option->action==resetDirectorDraft){panel.selected=(int)i;reset=true;break;}check(reset,"director reset retained");panel.draft.fov=100;I_Render3DSettingsKey(SDL_SCANCODE_RETURN,0);check(!panel.draft.encounter.enabled&&panel.draft.fov==100,"director reset isolated");I_Render3DSettingsKey(SDL_SCANCODE_F10,0);
 check(!written.count("artwork_sky_depth")&&!written.count("atmospheric_cloud_depth"),"removed flags omitted when saving");
 check(settings.doom2DeepSky&&restored.doom2DeepSky&&written.count("doom2_deep_sky"),"Sky Environment 2.0 keeps the existing profile key");
 check(settings.skyFireSmoke&&restored.skyFireSmoke&&written.count("sky_fire_smoke"),"sky fire applies and persists");
 check(!settings.goreBodyDamage&&!restored.goreBodyDamage&&written.count("gore_body_damage"),
       "Body damage applies and persists");
 check(written.count("environmental_footprints")&&written.count("footprint_water")&&written.count("footprint_blood")&&
       written.count("footprint_mud")&&written.count("footprint_persistence")&&
       restored.environmentalFootprints==settings.environmentalFootprints&&
       restored.footprintWater==settings.footprintWater&&restored.footprintBlood==settings.footprintBlood&&
       restored.footprintMud==settings.footprintMud&&restored.footprintPersistence==settings.footprintPersistence,
       "All footprint values round-trip through the canonical registry");
 check(!registry.count("gore_limbs")&&!written.count("gore_limbs"),"Unsupported limb control is hidden");
 printf("PASS F4 rework: %d checks, %zu settings, %zu categories\n",checks,registry.size(),panel.tabs.size());fflush(stdout);std::exit(0);
}
int main(int argc,char**argv){bool dystopian=argc==3&&!strcmp(argv[2],"--dystopian");opticalOnly=argc==3&&!strcmp(argv[2],"--optical-glow");if(argc!=2&&!dystopian&&!opticalOnly)return 2;char app[]="settings-navigation",iwad[]="-iwad",warp[]="-warp",one[]="1",checkmap[]="-checkbigmap",nomusic[]="-nomusic",nosound[]="-nosound",cfg[]="-config",path[]="navigation-doom.cfg";char*args[]={app,iwad,argv[1],warp,one,checkmap,nomusic,nosound,cfg,path};myargc=10;myargv=args;R_BeforeTic=dystopian?runDystopian:run;D_DoomMain();return 0;}
