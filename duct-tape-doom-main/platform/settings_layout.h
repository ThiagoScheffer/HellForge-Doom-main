#ifndef DOOM_SETTINGS_LAYOUT_H
#define DOOM_SETTINGS_LAYOUT_H
#include "settings_panel.h"
#include <initializer_list>
#include <utility>
namespace doom3d {
inline bool settingIs(const char *key,std::initializer_list<const char*> keys) {
    for(const char *candidate:keys)if(!strcmp(key,candidate))return true;
    return false;
}
inline const char *thunderSection(const char *key) {
    if(settingIs(key,{"storm_mode","storm_volume"}))return "Thunderstorms";
    if(settingIs(key,{"inferno_tree_strikes","storm_pixel_fire"}))return "Tree interactions";
    return "Lightning";
}
inline int thunderSectionOrder(const char *title) {
    if(!strcmp(title,"Thunderstorms"))return 0;
    if(!strcmp(title,"Lightning"))return 1;
    return 2;
}
inline int thunderOptionOrder(const char *key) {
    const char *order[]={"storm_mode","storm_strong_flashes","storm_bolts",
        "storm_layered_lightning","storm_environmental_light","episode_lightning",
        "inferno_tree_strikes","storm_pixel_fire","storm_volume"};
    for(int i=0;i<int(sizeof(order)/sizeof(order[0]));++i)
        if(!strcmp(key,order[i]))return i;
    return 100;
}
// Only placement changes here. The original Option keeps its Settings pointer,
// dependency predicate, valid values, help and persistence key.
inline std::pair<const char*,const char*> settingLocation(const Option &o,const char *tab,const char *section) {
    const char *k=o.key?o.key:"";
    if(!strncmp(k,"abyssal_",8))return {"Monsters","Abyssal Creatures"};
    if(!strncmp(k,"visor_",6))return {"HUD","Immersive Visor"};
    if(!strncmp(k,"equipment_",10))return {"Mods","Equipment"};
    if(!strncmp(k,"wcf_",4))return {"Mods","Weapon Categories"};
    if(!strncmp(k,"kinetic_",8))return {"Combat","Feedback"};
    if(!strcmp(tab,"Game"))return {"Game","Maps"};
    if(!strcmp(tab,"Multiplayer"))return {"Multiplayer","LAN"};
    if(settingIs(k,{"quick_confirm","death_load_last_save"}))return {"Game","Saving"};
    if(settingIs(k,{"look","invert_look","classic_aim","crosshair"}))return {"Controls","Aiming"};
    if(!strcmp(tab,"Controls"))return {"Controls","Peeking"};
    if(settingIs(k,{"hud_face","helmet_face"}))return {"HUD","Portrait"};
    if(settingIs(k,{"combat_notices","combat_event_messages","key_pickup_hands"}))return {"HUD","Feedback"};
    if(!strncmp(k,"hud_",4))return {"HUD","Layout"};
    if(!strcmp(tab,"SPEEDRUN")) {
        if(settingIs(k,{"speedrun_hud","speedrun_only","speedrun_background_opacity","speedrun_layout","speedrun_x","speedrun_y","speedrun_anchor","speedrun_player_anchor","speedrun_player_x","speedrun_player_y"}))return {"HUD","Speedrun"};
        return {"HUD","Run stats"};
    }
    if(settingIs(k,{"fps","swarm_debug"})||!strncmp(k,"performance_trace",17))return {"Performance","Diagnostics"};
    if(settingIs(k,{"monster_hibernation","ambush_sight_reuse"}))return {"Performance","Monsters"};
    if(!strcmp(k,"sprite_frustum_filter"))return {"Performance","Visibility"};
    if(!strcmp(tab,"Performance"))return {"Performance","Lights"};
    if(!strcmp(tab,"Display")&&!strcmp(section,"Terror Immersion"))return {tab,section};
    if(!strcmp(tab,"Display"))return {"Display",!strcmp(section,"Retro look")?"Filters":settingIs(k,{"fov","widescreen"})?"View":"Video"};
    if(settingIs(k,{"demons_immersion","cacodemon_saliva","cacodemon_attack_vapor","pain_elemental_embers"}))
        return {"Monsters","Demons Immersion"};
    if(settingIs(k,{"monster_recovery","flashlight_monster_awareness"})||!strcmp(tab,"Monster AI"))return {"Monsters","AI"};
    if(settingIs(k,{"monster_feeding","headshot_frenzy","organic_decoration_feeding"}))return {"Monsters","Survival"};
    if(!strcmp(k,"glowing_eyes"))return {"Monsters","Appearance"};
    if(!strcmp(tab,"Gameplay"))return {"Gameplay",!strcmp(section,"Balance")?"Balance":settingIs(k,{"key_arena","arena_radius"})?"Arenas":"Weapons"};
    if(!strcmp(tab,"ENCOUNTER DIRECTOR"))return {"ENCOUNTER DIRECTOR","Overview"};
    if(!strncmp(tab,"ED ",3))return {"ENCOUNTER DIRECTOR",tab+3};
    if(settingIs(k,{"outdoor_wind","outdoor_wind_density"}))return {"Atmosphere","Air & particles"};
    if(!strcmp(tab,"Environment"))return {"Destruction",!strcmp(section,"Blasts and rubble")?"Debris":"Effects"};
    if(!strcmp(tab,"Effects")||!strcmp(tab,"Destruction")||!strcmp(tab,"Combat")) {
        if(!strcmp(section,"Destruction and doors"))return {"Destruction",settingIs(k,{"door_blowout","key_door_shield","switch_door_shield","breach_doors","door_sparks"})?"Doors":"Surfaces"};
        if(!strcmp(section,"Collapse gameplay"))return {"Destruction","Collapses"};
        if(!strcmp(k,"material_rubble"))return {"Destruction","Debris"};
        if(settingIs(k,{"corrosive_barrels","acid_splatters","acid_monster_coating","acid_corpse_dissolution","incendiary_barrels"}))return {"Combat","Barrels"};
        if(settingIs(k,{"critical_parts","enhanced_weak_points","monster_weapon_vulnerabilities","kill_shots_carry"}))return {"Combat","Hits"};
        if(settingIs(k,{"localized_injury_effects","elemental_damage_over_time","advanced_monster_reactions","eye_injuries","visible_eye_injuries","monster_bleeding","hit_flinch"}))return {"Combat","Injuries"};
        if(settingIs(k,{"gore_level","gore_heads","gore_fragments","gore_wall_blood","gore_body_damage",
                       "gore_kinetic_impact","gore_sticky_fragments","gore_soft_deformation","gore_wet_deposits",
                       "gore_impact_audio","gore_impact_strength","gore_recognizable_gibs","gore_fatal_appearance"}))return {"Combat","Gore"};
        if(settingIs(k,{"blood","blood_spray","blood_shine","severe_critical_bloodspill","monster_skin_damage","wounds"}))return {"Combat","Blood"};
        if(settingIs(k,{"varied_deaths","death_falls","ragdoll_deaths","fatal_headshot_effects","ragdoll_flying","physical_bodies","physical_body_contacts","physical_body_stable_cards","death_face_viewer","death_motion","body_motion_strength","soft_effects"}))return {"Combat","Deaths"};
        if(!strcmp(k,"shootable_lights"))return {"Destruction","Lights"};
        return {"Combat","Feedback"};
    }
    if(!strcmp(tab,"Bundled mods"))return {"Mods",settingIs(k,{"voxel_models","voxel_eyes"})?"Voxels":"Enable"};
    if(!strcmp(tab,"Fluid Weapons")) {
        if(settingIs(k,{"fluid_bare_hands","fluid_fast_pistol"})||
           settingIs(section,{"Fluid Ammunition","Fluid Plasma","Rocket launcher"}))
            return {"Mods","Weapons"};
        return {"Mods",!strcmp(section,"Gloves")?"Gloves":"Smoke"};
    }
    if(!strcmp(k,"weapon_lighting"))return {"Lighting","Flashlight"};
    if(settingIs(k,{"reactive_decorations","destructible_organic_decorations","destructible_light_fixtures","organic_impact_motion","organic_impact_blood","organic_impact_sounds","organic_destruction_intensity"}))
        return {"World detail","Decorations"};
    if(!strncmp(k,"dystopian_",10))return {"Atmosphere","Dystopian Ambient"};
    if(settingIs(k,{"atmospheric_clock","atmospheric_cycle_minutes","doom2_sky_variant","moonlight",
                    "mars_sky","sun_disc","immersive_sky","doom2_deep_sky","hell_blood_eclipse","sky_fire_smoke","celestial_glare","solar_dazzle_intensity","solar_reflected_glare","solar_reflection_intensity"}))return {"Atmosphere","Day & night / sky"};
    if(settingIs(k,{"sun_shafts","sun_scatter","solar_shaft_density","sky_light","sun_shadows","sun_cloud_shadows"}))return {"Lighting","Natural light"};
    if(settingIs(k,{"item_shadows","item_shadow_strength"}))return {"Lighting","Global illumination"};
    if(settingIs(k,{"optical_bloom","optical_bloom_intensity","optical_glow","optical_glow_intensity","eye_adaptation","lens_flare","solar_lens_flare","solar_lens_intensity","emissive_lens_flare","emissive_lens_intensity","lens_architecture","lens_architecture_intensity","lens_decoration","lens_decoration_intensity","lens_items","lens_item_intensity","lens_fire","lens_flare_style","lens_flare_streak","lens_flare_ghost","lens_flare_sources"}))return {"Lighting","Optical effects"};
    if(settingIs(k,{"adaptive_emissive","lighting_model","baked_lights","bounce_light","bounce_tint","solar_bounce_intensity","baked_occlusion","decoration_shadows","texel_lighting","dim_lit_rooms","unlit_darkening"}))return {"Lighting","Global illumination"};
    if(!strcmp(k,"emissive"))return {"Lighting","Live"};
    if(!strcmp(tab,"Textures"))return {"World detail",!strcmp(section,"Filtering")?"Filtering":!strcmp(section,"Selected Texture Immersion")?"Living":!strcmp(section,"Glow")?"Screens":settingIs(k,{"window_glass","progressive_glass","glass_reflections","glass_quality","glass_thermal","glass_persistence","glass_acoustics"})?"Glass":"Surfaces"};
    if(!strcmp(tab,"Lighting")) {
        if(settingIs(k,{"window_light","window_strength"}))return {"Lighting","Natural light"};
        return {"Lighting",!strcmp(section,"Flashlight and shadows")?"Flashlight":!strcmp(section,"Live light")?"Live":"Global illumination"};
    }
    if(settingIs(k,{"environmental_footprints","footprint_water","footprint_blood",
                    "footprint_mud","footprint_persistence"}))return {"Atmosphere","Footprints"};
    if(settingIs(k,{"rain_detail","rain_puddles","rain_runoff","rain_dripping","weather_penetration"}))return {"Atmosphere","Weather"};
    if(!strcmp(tab,"Atmosphere")) {
        if(!strcmp(section,"Liquids"))return {"World detail",!strncmp(k,"caustics_",9)||!strcmp(k,"ceiling_caustics")?"Caustics":"Liquids"};
        if(settingIs(k,{"authored_episodes","episode_atmosphere","episode_particles","deimos_fog",
                       "fog","dust_motes","embers","heat_haze"}))return {"Atmosphere","Air & particles"};
        if(settingIs(k,{"episode_lightning","inferno_tree_strikes","storm_pixel_fire","storm_mode",
                       "storm_strong_flashes","storm_bolts","storm_layered_lightning",
                       "storm_environmental_light","storm_volume"}))return {"Atmosphere","Thunder & Lightning"};
        if(!strcmp(section,"Decoration Immersion"))return {"Atmosphere","Decorations"};
        if(settingIs(k,{"worn_plates","window_streaks"}))return {"World detail","Surfaces"};
        return {"Atmosphere",!strcmp(section,"Air")?"Air & particles":"Weather"};
    }
    if(settingIs(k,{"ambience","ambience_amount","dynamic_wind_ambience","living_acoustics","living_acoustics_volume","living_cavern","living_organic","living_infernal","living_radioactive","living_electrical","hidden_machinery","alternative_computer_sounds"}))return {"Audio","Ambience"};
    if(!strcmp(tab,"Sound"))return {"Audio",!strcmp(section,"Music")||!strcmp(section,"Effects")?"Output":!strcmp(section,"Made-up sounds")?"World":!strcmp(k,"near_miss_sounds")?"Weapons":"Rooms"};
    return {tab,section}; // Future options remain reachable without a key whitelist.
}
inline std::vector<OptionTab> settingsLayout(std::vector<OptionTab> source) {
    std::vector<OptionTab> result={
        {"Game",{},{{"Maps",{}},{"Saving",{}}}},
        {"Multiplayer",{},{{"LAN",{}}}},
        {"Display",{},{{"Video",{}},{"View",{}},{"Filters",{}}}},
        {"Controls",{},{{"Aiming",{}},{"Peeking",{}}}},
        {"HUD",{},{{"Layout",{}},{"Portrait",{}},{"Feedback",{}},{"Immersive Visor",{}},{"Speedrun",{}},{"Run stats",{}}}},
        {"Gameplay",{},{{"Weapons",{}},{"Balance",{}},{"Arenas",{}}}},
        {"Combat",{},{{"Hits",{}},{"Injuries",{}},{"Blood",{}},{"Gore",{}},{"Deaths",{}},{"Feedback",{}},{"Barrels",{}}}},
        {"Monsters",{},{{"Appearance",{}},{"Demons Immersion",{}},{"AI",{}},{"Survival",{}},{"Abyssal Creatures",{}}}},
        {"ENCOUNTER DIRECTOR",{},{{"Overview",{}},{"Monsters",{}},{"Reinforcements",{}},{"Items",{}},{"Population",{}},{"Advanced",{}}}},
        {"Destruction",{},{{"Surfaces",{}},{"Doors",{}},{"Collapses",{}},{"Debris",{}},{"Lights",{}},{"Effects",{}}}},
        {"World detail",{},{{"Filtering",{}},{"Surfaces",{}},{"Glass",{}},{"Living",{}},{"Screens",{}},{"Liquids",{}},{"Caustics",{}},{"Decorations",{}}}},
        {"Lighting",{},{{"Global illumination",{}},{"Natural light",{}},{"Live",{}},{"Flashlight",{}},{"Optical effects",{}}}},
        {"Atmosphere",{},{{"Day & night / sky",{}},{"Dystopian Ambient",{}},{"Weather",{}},{"Air & particles",{}},{"Thunder & Lightning",{}},{"Decorations",{}},{"Footprints",{}}}},
        {"Audio",{},{{"Output",{}},{"Ambience",{}},{"Weapons",{}},{"World",{}},{"Rooms",{}}}},
        {"Mods",{},{{"Enable",{}},{"Voxels",{}},{"Smoke",{}},{"Weapons",{}},{"Gloves",{}},{"Equipment",{}}}},
        {"Performance",{},{{"Lights",{}},{"Monsters",{}},{"Visibility",{}},{"Diagnostics",{}}}}
    };
    for(auto &tab:source)for(auto &section:tab.sections)for(auto &option:section.options) {
        const char *key=option.key?option.key:"";
        auto location=settingLocation(option,tab.title,section.title);
        auto category=std::find_if(result.begin(),result.end(),[&](const OptionTab &t){return !strcmp(t.title,location.first);});
        if(category==result.end()){result.push_back({location.first,{},{}});category=result.end()-1;}
        auto &pages=category->pages;
        auto page=std::find_if(pages.begin(),pages.end(),[&](const OptionTab &t){return !strcmp(t.title,location.second);});
        if(page==pages.end()){pages.push_back({location.second,{}});page=pages.end()-1;}
        if(!strcmp(category->title,"Atmosphere")&&!strcmp(page->title,"Thunder & Lightning")) {
            const char *heading=thunderSection(key);
            auto group=std::find_if(page->sections.begin(),page->sections.end(),
                [&](const OptionSection &candidate){return !strcmp(candidate.title,heading);});
            if(group==page->sections.end()){page->sections.push_back({heading,{}});group=page->sections.end()-1;}
            group->options.push_back(std::move(option));
            continue;
        }
        const bool consolidated=settingIs(category->title,{"Lighting","Atmosphere"})||
            (!strcmp(category->title,"Audio")&&!strcmp(page->title,"Ambience"));
        const char *heading=consolidated||!strcmp(section.title,"Combat")?page->title:section.title;
        if(page->sections.empty()||strcmp(page->sections.back().title,heading))page->sections.push_back({heading,{}});
        page->sections.back().options.push_back(std::move(option));
    }
    for(auto &tab:result)if(!strcmp(tab.title,"Atmosphere"))for(auto &page:tab.pages)
        if(!strcmp(page.title,"Thunder & Lightning")) {
            std::stable_sort(page.sections.begin(),page.sections.end(),[](const OptionSection &a,const OptionSection &b){
                return thunderSectionOrder(a.title)<thunderSectionOrder(b.title);
            });
            for(auto &section:page.sections)
                std::stable_sort(section.options.begin(),section.options.end(),[](const Option &a,const Option &b){
                    return thunderOptionOrder(a.key?a.key:"")<thunderOptionOrder(b.key?b.key:"");
                });
        }
    for(auto &tab:result)if(!strcmp(tab.title,"Atmosphere"))for(auto &page:tab.pages)
        if(!strcmp(page.title,"Day & night / sky"))for(auto &section:page.sections) {
            auto rank=[](const Option &o) {
                const char *k=o.key?o.key:"";
                const char *order[]={"atmospheric_clock","atmospheric_cycle_minutes","moonlight","doom2_sky_variant",
                    "immersive_sky","doom2_deep_sky","sun_disc","mars_sky","hell_blood_eclipse","celestial_glare","solar_dazzle_intensity","solar_reflected_glare","solar_reflection_intensity","sky_fire_smoke"};
                for(int i=0;i<int(sizeof(order)/sizeof(order[0]));++i)if(!strcmp(k,order[i]))return i;
                return 100;
            };
            std::stable_sort(section.options.begin(),section.options.end(),[&](const Option &a,const Option &b){return rank(a)<rank(b);});
        }
    for(auto &tab:result)tab.pages.erase(std::remove_if(tab.pages.begin(),tab.pages.end(),[](const OptionTab &p){return p.sections.empty();}),tab.pages.end());
    result.erase(std::remove_if(result.begin(),result.end(),[](const OptionTab &t){return t.pages.empty();}),result.end());
    return result;
}
}
#endif
