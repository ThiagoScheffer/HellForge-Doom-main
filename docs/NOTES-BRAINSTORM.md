https://github.com/ThiagoScheffer/HellForge-Doom-main
Brainstorm ideas and fixes, implementations
first READ the readme to understand the project.
Only the GIT main README.md is valid, ignore from other sources when checking files.

when source code is uploaded only used it:
Inspect their complete relevant implementations and dependencies.
Develop changes against the actual HELLFORGE source.
For each idea, 
also distinguish between what is documented, what we can verify from source code, and what remains a technical hypothesis.

if user ask for Codex prompt: 
it must be for vscode local source,explicitly instructs Codex to use your local committed, not the git, detailed,including all codes and files path needed for the idea,fix or implementation, followed by correct files paths and optimized relevant codes,tests only when needed and focuse on the new codes, if unstable or affecting other functions., also as a tile and a git comming short msg.



Utilize New zealand Auckland timestamp for files that will be modified.

when all plan is ready and is approved and user ask to implement the code create the full implementation direct on the working source code uploaded, after all completed and stable.add a document PRD so we can trace what has changed and how it should work,tests files, zip it to be copiled on vscode local src. 
Only the modified and newly created files, preserving their directory structure.

We don't need to produce Codex prompts immediately. We will explore ideas, challenge assumptions, compare alternatives, and refine the design before committing to an implementation.

Wait for user input



--------------------------------------------------------




## **Project hierarchy and source authority**

We'll follow this order:

PRIMARY — source of truth

**DOOM: HELLFORGE**

Your independently modified project. All implementation decisions, compatibility requirements and existing behavior must be evaluated against this codebase.

[HELLFORGE GitHub repository](https://github.com/ThiagoScheffer/HellForge-Doom-main?utm_source=chatgpt.com)

UPSTREAM REFERENCE

**Tuin-Doom-Enhanced**

Reference for inherited engine behavior, original implementations, rendering architecture and historical modifications.

[Tuin-Doom-Enhanced repository](https://github.com/tuin-boop/Tuin-Doom-Enhanced?utm_source=chatgpt.com)

SECONDARY REFERENCE

**DERP**

Reference for more modern renderer implementations, architectural improvements, optimizations and alternative technical approaches.

[DERP repository](https://github.com/robongrui/derp?utm_source=chatgpt.com)

**Important:** HELLFORGE is always authoritative. An upstream implementation is not evidence that the same implementation exists in your fork.

## **How we'll evaluate each idea**

I'll use the following engineering approach:

| Stage                      | Objective                                                                           |
| -------------------------- | ----------------------------------------------------------------------------------- |
| 1. Brainstorm              | Explore possibilities, benefits, limitations and alternatives.                      |
| 2. Technical investigation | Identify actual source files, functions, dependencies and existing behavior.        |
| 3. Architecture            | Design the implementation and account for compatibility, performance and lifecycle. |
| 4. Risk assessment         | Identify regressions, edge cases, save/load implications and rendering conflicts.   |
| 5. Codex prompt            | Produce a precise implementation task with guardrails and acceptance criteria.      |

## **Engineering principles**

These will be our standing priorities:

1. **Preserve classic DOOM/Boom compatibility.** Avoid breaking existing WADs and established game mechanics.
2. **Protect existing HELLFORGE features.** New functionality must coexist with destruction, lightning, sprite combat, survival AI, weapons and HUD systems.
3. **Performance matters.** Avoid unnecessary allocations, repeated expensive calculations, unbounded caches and excessive per-tick processing.
4. **Save/load integrity.** New persistent gameplay state must have a deliberate serialization strategy.
5. **Rendering correctness.** Respect SDL3/Vulkan architecture, resource lifetimes, cache invalidation and shader dependencies.
6. **Minimal invasive modifications.** Prefer targeted changes over unnecessarily rewriting established engine systems.
7. **Verify the actual source.** Never assume that an upstream function, structure or subsystem is identical in HELLFORGE.

I'll also distinguish three evidence levels throughout our discussions:

- **Verified:** Confirmed directly in the HELLFORGE source.
- **Documented:** Described in project documentation but not yet independently verified in source.
- **Hypothesis:** A proposed technical explanation or implementation that still needs investigation.

**We're ready.**

We can explore ambitious engine changes, rendering improvements, monster behavior, AI, physics, environmental effects, optimization, gameplay systems or entirely new mechanics.

No need to rush into implementation. We'll challenge ideas, examine alternatives and refine the technical design before writing a Codex prompt.

**HELLFORGE is the project. The upstream repositories are references, not restrictions.**





w98_1  to  w101_2 + w103_1  w103_2 -- a skin leather wall with a moldure of iron - we can create a breathing effect on this one, to make the skins feels it is alive - same effect of a bed sheet with handes pressing it creating a depth and fear of inside alive.

w102_1 and w102_2 - these same skin leather walls but have some skin rupture and blood going out from it on the red parts of it.
 
 
 
wall25_1 - wall with many melted faces and torture souls morph effect and faces eyes moving and mouth open and closing.
 
 
 
 mwall4_1 mwall4_2 mwall5_1 - marble rock walls with demons simbols and engraved faces - we can give a soft moving effect on it, to make like it is looking at the player.
 
 
 hell5_1 hell5_2 - wall of alive flesh with skins and bone skelletons like, give  similiar spinewall effect to make it feels its moving and alive.
 
 bodies - many skulls glued together we can add a bleeding effect like its alive and driping blood from the red skulls.
 
 
 
 nex:
 body_1  body_2 - wall with a dead body half smashed, only upper part torax,arms and head are nailed to the wall 
 give a immersion effect as it still alived an with torax moving, and wall blood part still bleeding.

wall50_1 wall50_2 wall51_2 wall51_3 - wall marble with a bodies hanged or chained on it - give immersion as the bodies are convulsing and half alive moving trying to scape.



teleports - from gate1 to  gate4 textures - give a moving and pulsating effect as a energy and evil place  to improve the teleports immersion.


 from rp2_1 to  rp2_4 - wall textures looks like pipes flowing blood down, give its blood textures (the red parts) a realism immersion as it is bleeding and flowing down.
 
 wall58_1 wall58_2 wall58_3 - marble wall with a bleeding like monster face and its mouth flowing blood similar to the pile walls effect of blood.
 
 Skies rework: improve immersion and depth of the skies
 
 rsky1 - dark brown dawn sky - make the sky feeliz alive with moving clouds,windy effect and depth like a long and far horizon.
 
 rsky2 - burning city sky - give death to the layers as a real city background burning on fire, fire and smoke to give a detph and immersion of caos.
 
 rsky3 - montains ice cold and a red sky with fire and blood faces skelletons  similiar to the hell5_1 textures.
 give depth to the montains and the red sky to make it looks like parallax distant and alive.
 
 
 sw2_5 sw2_6 - Eye switch: make it looks alive and blinking and looking around the eye to creppy immersion
 
 
 
 w65b_1 w65b_2 - a fire and blue like plasma - create depth and immersion as it the wall is pulsing and hot the blue plasma is melting.
 
 from (w73a_1 to w74b_1 + also this  from wall22_1 to wall23_2) textures of a fire like wall - create a indepth feeling of a wall that is alive and burning, as a dense fire is consuming it infite fire effect.
 ---------------------------------------------------
 
 
 
 
 
 next improvements:
 Barrels - we had implemented the acid barrels new fx and damage
 now need to check how to improve and make the other type of barrels on fire - to be also explode and spread oil and fire around it.
 
 
 need fix : arch vile when bleeding or severe damaged it will run away or hunt to steal life from other monster - bug is the moviment direction is wrong - sometimes its even walking backwards. fix moviment direction to match where it want to go. check cacodemon also for direction bug.
 
 
 new options for balance game: avoid monster with common weapons to drop tis weapon, but make it drop ammo when it dies. idea is to make the level weapons worth discovery.
 
 
 full rework on Menu F4 - to better organize and recreate correct new function inside Tabs and well organized - idea to make easy to player find and change settings,similar to Encounter director we have sub tabs well organized categories.
 


need to fix the critical blood FX - still looks horrible like a blood jet. it should be some detail that make it easy to see its critical but not looks like a 3 jet spread.


tree on fire from Inferno: use the same fire effect but bigger as the falling fireball temporary ground fires - repalce current sprit look bad one with the ground fires  effect which is good to use.

well kill a revenants - a ghou soul effect like will leave the body


better Hud: improve the speedrun to allow add secrets,itens, health,armor,ammo - to allow a simple customized hud and clean screen.
user can create 2 dif columms that can be separated on screen sides.
so map related info can be adjusted on left side and player info can be on right, or use the already one row mode with player can add what he want to be showed.
option to disable all other huds, and use only new Speedrun hud. so it save memory and keep it clean.



----------
new reoworked Launcher 
now with a separated Tab for the Add-on loadout and Maps wads, so user can easy add its only addons, but can easily change differents maps.

Add a new compatible monster on the same place of archvile for normal Doom.wad add a Baron of hell. so its archville when the wad is doom2.wad and baron of hell when its original dooms wads. like doom or final doom.

----------



fix: Sever critical - should be only displayed when player hit - not by in monster fighting


improve map: refine details and give doors key colors lines so player can see where the doors is, add secrete sectors dif color. when found.
if user gets a Fullautomap - key icon locations shows on the maps ,as square color match keys so player can see where the keys are easly.



Inferno,Hell sky moon - change the sun on Hell skies maps like environment to a Huge Ecplise moon red - similiar to Berserker Bloodmoon - check reference for the correct idea to give  dark immersion on hell enviroment


Check if Foggy deimous like atmosphere can also hide the decorations to affect and make it more immersion - need img ref-


Improved Chainsaw : 
part of our - monster_weapon_vulnerabilities - add High damage on Pinkdemons and spectre
Very bloody improvement when it used on Pinkdemons and spectre - it will create a deep and bloody cut on middle to visual improve immersion of a serrating weapon on the monster.
for small monster : zombieman,shotgunguy,heavy duke - it will be only much more blood splash and spread around.


for BFG FX explosions final effect around any lights on the room.
anvil crawler (also called spider lightning  
only for maps with less 200 monsters
after it explode the bgf9000 will have  final effect on anvil crawler (also called spider lightning   style on all lights acrros the room giving a intense immersion and power full depth


Blood pool steps.
after a monster die - if player step on its blood pool, and walk away it will spread the blood on the ground for 2 seconds, like blood trails steps





hanging corpses decorations - create bloody,bleeding and moviments alive like to immersion horror on the decorations.
animated corpses:
idea brainstorming : Create more horror alive experience for Decorations on doom.

Example:

{SPR_GOR1,0,10,{NULL},S_BLOODYTWITCH2,0,0},	// S_BLOODYTWITCH
    {SPR_GOR1,1,15,{NULL},S_BLOODYTWITCH3,0,0},	// S_BLOODYTWITCH2
    {SPR_GOR1,2,8,{NULL},S_BLOODYTWITCH4,0,0},	// S_BLOODYTWITCH3
    {SPR_GOR1,1,6,{NULL},S_BLOODYTWITCH,0,0},	// S_BLOODYTWITCH4

current animated Hanging victim, twitching decoration - it makes the game feels it still alive.

most of other decorations are not animated or have blood effects.

main file info.c contains all the refecences sprites


pieces that should be balancing/moving around while hanging siliar to horror movies.
also add dripping bloody

//dry bodies and legs add flies and some larva drooping from it.
{SPR_GOR2,0,-1,{NULL},S_NULL,0,0},	// S_MEAT2
{SPR_GOR3,0,-1,{NULL},S_NULL,0,0},	// S_MEAT3
{SPR_GOR4,0,-1,{NULL},S_NULL,0,0},	// S_MEAT4
{SPR_GOR5,0,-1,{NULL},S_NULL,0,0},	// S_MEAT5

//pieces of body chainned by the arms that are hanging - should be bleeding and similar to moster hits, blood on the sprite textures to give immersion.
{SPR_HDB1,0,-1,{NULL},S_NULL,0,0},	// S_HANGNOGUTS
{SPR_HDB2,0,-1,{NULL},S_NULL,0,0},	// S_HANGBNOBRAIN
{SPR_HDB3,0,-1,{NULL},S_NULL,0,0},	// S_HANGTLOOKDN
{SPR_HDB4,0,-1,{NULL},S_NULL,0,0},	// S_HANGTSKULL
{SPR_HDB5,0,-1,{NULL},S_NULL,0,0},	// S_HANGTLOOKUP
{SPR_HDB6,0,-1,{NULL},S_NULL,0,0},	// S_HANGTNOBRAIN

//many cranes on a stick empaled - add smell spiders like sometimes dropping from it.
{SPR_POL2,0,-1,{NULL},S_NULL,0,0},	// S_HEADSONSTICK
//{SPR_POL4,0,-1,{NULL},S_NULL,0,0},	// S_HEADONASTICK

//body empaled - can add blood dropping to match the image immersion
{SPR_POL1,0,-1,{NULL},S_NULL,0,0},	// S_DEADSTICK
{SPR_POL6,0,6,{NULL},S_LIVESTICK2,0,0},	// S_LIVESTICK
{SPR_POL6,1,8,{NULL},S_LIVESTICK,0,0},	// S_LIVESTICK2

// a small marble statue pillar with a bleeding heart on top, make it bleeding more realistic.
{SPR_COL5,0,14,{NULL},S_HEARTCOL2,0,0},	// S_HEARTCOL
{SPR_COL5,1,14,{NULL},S_HEARTCOL,0,0},	// S_HEARTCOL2
	
		
//later rework living_surfaces: 
 mwall4_1 mwall4_2 mwall5_1 - marble rock walls with demons simbols and engraved faces -  make like it is looking at the player.
 improve the Eyes to be more realistic immersion, similar to the improved sw2_6 Eye effect, but matches with the demon marble wall.		
sw2_7 sw2_8	 sw2_1 sw2_2 sw2_4 - create realistc horror Eyes blinking to these demon skulls like switches.
snak7_1	 and snak8_1 - textures that lookis like a living intestine bows or tentacles - give some horror moving like it is alive, intestine bows.


sw2_7 sw2_1 -> need to improve the Eye follow player - too weak
	

fix foggy deimos decorations not immerse into the Foggy



Death GraveSystem memo - A new option for gamexx -> User can enable option to keep spot and map - small memory file that create a player corpse or a graveyard (it can be selectible) with player name in the position  where the player died, so player can see where he failed last time or up to where he died many times when playing that map or wad. it can be cleaned if player want to erase it.


Monsters can suffer from Acid and Lava places as the player - so they try to avoid sometimes if they are already hurt. if monster die from Acid, it will melt suing the deco POL5 with green color effect to match ACID.


--------------------------
//rework Texture Immersion and emissive texture

We had applied  Texture Immersion for these texture file before:
body_1  body_2 - wall with a dead body half smashed, only upper part torax,arms and head are nailed to the wall 
wall50_1 wall50_2 wall51_2 wall51_3 - wall marble with a bodies hanged or chained on it
 
first remove all morph or moving effect of it to fix. - make it like original default shaders.


new updated idea: 
body_1  body_2 = give a immersion effect as wall blood part still slowly bleeding - we can use same blood fx as monster if it can be optmized for it, so if player is near the wall it will trigger the bleeding like matching the red texture of the image.

wall50_1 wall50_2 wall51_2 wall51_3 - immersion  add some flies near the wall, spiders and some maggots on it - similiar to the GOR5 leg.

Texture immersion:
 w108_2 w108_3 w108_4 = 3 small skulls textures - add small dots same as monster eyes dots emissive to it.


wall42_1 wall42_6 wall42_5 wall30_2 wall30_3 wall30_4 - small demon like faces on the wall - add same eyes technic as texture: sw2_4, change only that for these textures only when the player get near it will open the eyes, far it remain off.

emissive texture rework:

sample door2_4 - this door texture emissive texture - highlights the red leds like parts
all other doors textures must have same emissive effect to increate immersion.
doors to fix: (door9_2 door15_1 door15_2 = can use same idea from door2_4)
(this door has 3 green dots to act as leds door15_3)

These walls textures are like soft fluorescent light yellow effect emissive - missing
rw38_1 rw38_2 rw38_3 rw38_4 rw39_1








-----------------------------

Cacodemon and painelemental - eye injuries system - if hit eye and get blinded - improve it by making the eye part closed or like a woundblood so player can visually see that the monster Eye is hurt - if it recovery health and can see again, remove the hurt effect on the eye.



Immersion improvements:

outside places with rain:
dead bodies with blood will be washed away, so blood will spread larger and small blood will clean faster.

barrels with acid when exploding near walls, will also drip and spill on walls and monsters - same as the blood effect.

flashlight can trigger monster attention - so if monster are idle and a flashlight is on them, they will initiate attack on player.

imp and mancubus fireball - can create a melt super hot effect on walls, similar to termite melting it.

critical bleeding - will trigger a bleeding like ruptered vein

optmization and AI:
imps will not trigger attacking anymore if there are other imps in from of them, this should save process usage and also increase immersion on combat - so if many imps are trying to attack the player with fireball but other imps are in front of sign aligment with player, they will not waste time on shooting it.

bigmedkits: will break out into small ones of player health is full after it got it and still have some value left: example: player is 90 of life, pass and get a bigmedikt health go 100 and the medkit still have health points on it, it will drop a smallpack of left health, or a small pack of the ingame small medkit on ground, so player can use it later.

texture immersion: = need review
on acid and lava textures grounds, create options to show small bubles forming and poping up - to increase immerison when player lookt at it.

Bloodpool on dead body -after a body is static and start the blood pool, if its near stairs or pits,create the same blood effect as when a monster get shoot near walls, so the blood will drip down, from the textures, this is to create a more realist approach to blood pools on ground, so it simulate like the blood is liquid and is flowing down pits or stairs, and not look likea flat static like. 
for performance keep blood pool low than 50, if map has less then 300 monster




Hud speedrun improvements:
add options to add colored infos,like Health,Armor,Keys - to improve UX for user to see it, not all text in white.



 

Approved: write a precise and detailed with codes guides codex prompt - keep token saving, no need testing, as all will be manually tested later, to preserve tokens.
focus on implementation and correct guided details here so vscode codex will write it.





adjust acid and lava bubbles size much bigger - current cannot be seem - too small



sames as commit 9083cb569c926dc271cca3f7fd7d250f6e05c970: Deimos fog now covers outdoor decorations and monsters at the same depth as the surrounding walls.
what need to fix: Other foggy atmosphere like Burning city or Hell - need same fix, so any foggy ambient can make immersive monster and items.



small fix needed: 
sw2_2: for this texture only make the red eyes emmisive, so it can be seem on dark, so player can see horror.
sw2_7: this only need to add the same eyes follow player as sw2_8



need fix:
body rotten not working correctly when Ragdoll deaths
bloodpool after monster die should only appears after Ragdoll finish to correctly display the blood overt the body position

increate light bolts to improve visuals on rain atmosphere



Bodies when drop or die on Acid or lava, should dissolve,no blood or burn if lava.


some of the current gibs assets all dark no light, quick check and fix: some of the current gibs assets all dark no light when they spread on ground.
example: a imp got headshot and some pieces falls, or a pinky demon. some guts


when player dies, a bloody melt effect appears on screen


immersion - when player steps on water,blood,mud pools textures - similar to blood effect can be used, to display a short footsteps effect on ground.


performance problem: need check: when player go on top of the acid texture  and look direct at it with camera only focused to the acid pool, fps drop from 60 to 40 - only specific spot: a savegame named: lowfps with the correct position added for checking.



update near-miss bullet sounds and other fx

notes to ideas:


check if how and if possible to add every light source to casts light.
so textures of lights become real light sources, if no light them no render waste, and room will be dark.
skies are source of light also, but will cast only when player is near a openspace or it have a celing window.

can we add items a small grounded shadow so it make it fit naturally to the enviroment light? avoiding it shadow to look weird orfloating?


Worms need a lightning fit - current even on dark place they look lit.

Logical lights only?


visual immersion

one headshot kill - monster will drop  falls, blood gushing out from the head, can stick to ceiling or walls if near.


acid bubbles and lava bubbles not visually working - cannot be visible enought to improve immersion
bubbles from this optin are much better visually
check("splashes","Splashes",&s.splashes,"Ripple rings where things land, wade or are shot in liquids, and spouts where shots and projectiles hit them. "
"Things standing in liquids sink in; nukage, slime, blood and lava splash thick and bubble.")}}}},
					
we could link it to create a nice bubble out and a better ripples effect that matches it, also move options
like bubble acid and lava to the correct liquid settings, since it affect liquids.
					
quick just: make the pupils of this texture sw2_7 to follow the player like the sw2_8, do not change texture or shape, only increase the effect immersion of the eyes following the player.

Liquid footsteps not working: fwater1 watter pools,blood1 pools,slime01 slime pools same as mud - these textures pools after player waking on it, should make the footstepswork after walking out.

emissive text improvement:
rw33_2 - eletric walltexture: add a emissive red soft blinking effect to the red dot like a signal.

optimization:
whem monster respawn or ressurect - clean blood to free memory

texture lightning emissive:
No testing,build or wasting tokens - direct work on applying the task.

add small light emmisive on these textures:
STEP04 - a small stairstep with a soft lightning spot
RW32_3 - small old computer console: yellow small dot lights,green led and 2 red led blinking.
RW28_2,RW43_4 - add emissive green led to the 4 green pixel squares.
DOOR3_4, DOOR3_5 - end door: add emissive strong red led on red pixels.
RW21_5 - bookshelve with a soft lightstop on top near the books, add soft emissive light
RW39_2 - security wall - add led emissive light to the yellow light pixels.
RW37_3 - between both blue triangles there is small light spot yellow - add light emissive
STEP09 - a small stairstep with a many soft lightning spot add emissive lightning
RW46_3 - old computer screen need addd green text emmisive led lightning


immerison liquid:

we alread have effect as shooting the liquid reaction splashes - now we can add options to splash on shooting - so it can spread on wall or over monsters. if acid or lava it will burn as we alread have the effect implemented.



fluidplasma problems:
COLORED HUD AMMO/type DISPLAY: should be same way as shotgun buckshot/slug place on hud. current wrong at midle screen.
charging effect at end of plasmagun should use same fire effects as rocket Soft Glow
Ion Discharge: should Interrupts eligible walking monsters 120 ticks - and it can spread across closest nearby monster that are touching eachother - Effect should use similar to the BGF9000 lightning bolt on lights that spread, monster with the ion discharge will have a shock eletric effect.
Thermal Overcharge: Will spread super hot burns on all monstes that it pass, triggering fire effect - similar fire effect as the burning treee on Inferno - platform/pixel_surface_fx.h	fireVisual(), burningWoodTexel() - that will boil the monsters alive. 12 damage every 35 tics for up to 175 tics.


improve invisiblity powerup to make player much more invisble to monsters - monster that are idle will be blind to player, monster that already saw will keep normal trying to attack and miss behaviour


Demons adjusts:
lostsoul should not drop blood when being hit - its made of bones and fire.
spectro: no need for gibs or gore and blood - its invisible - no wasting resource on it.


current wounds affect all monster body parts.
1: check if is possible to wounds avoid fx to monsters face and head - since it affect visually but not really on monsters actions.
2: a monster after is dead we can clean from memory the wounds, it is not needed and it is affecting the corpse_decomposition effect.


for monster decays corpseDecomposition: after a time a body becomes coreless and rotten -  later on it can turn into 2 types of decomposed flesh - with brownish and greenish pixel like putrid  reusing these sprites (POL5A0 for small imps and pinky demons)    ( BRS1A0 for zombieman, shotgunguy human types that support decomposition (fallback use - POL5A0 ))



can we remove infinte tall code from doom? so we can pass over monsters ?

can we fix outside sky hight? on some open space if player shoots to sky it hit the celing 
Sky projectile visual simulation	Safe, efficient and compatible	Requires renderer integration


Can we adapt custom level - lights textures to auto emissive lightning? based on the texture? example: a custom wad have a light on a window that game dont know, but it recognize it by name or some stable way so it can lit on and light the ambient.



performance improvements:
slime pool: should not emmit caustic reflections on walls - Because mud is completely opaque and packed with dirt, silt, and clay, light cannot pass through it to bend and create caustic patterns underneath.
blood pool: should not emmit caustic reflections on walls - Because blood is heavily pigmented and mostly opaque, very little light passes through it to form true caustics

revenants should not spread blood or bleeding, should spread dust or bones fragments - they are made of bone with a metal chest?



destructible decorations improvements:
Some lamps are current destroyable after normal shoots:
problem: but not by explosives, like rockets
COLUA0
from TLMPA0to TLMPD0
from TLP2A0 to  TLP2D0

fix: remove haze effect on:
CANDA0 and CBRAA0
blood pool and mud pool - remove Haze effect


------------------------
missing deadbodies:
idea to validate:
Destructive organic decorations -
we need to improve this:
list of organic materials

POL6B0.png
GOR1A0.png
GOR1B0.png
GOR1C0.png
GOR2A0.png
GOR3A0.png
GOR4A0.png
GOR5A0.png
HDB1A0.png
HDB2A0.png
HDB3A0.png
HDB4A0.png
HDB5A0.png
HDB6A0.png
POL1A0.png


Not all corpses are being enable to destroy
We need to also add some gore and blood to these.

Goal: improve immersion of when player hit or explode these decorations.

simple shots can make it spill blood,balance or even make monster noises, or pain scream noises.
if player hit more or more damage it can explode into pieces of meat gibs, or drop on ground like flesh melted.
demons can also eat the meat from these decorations if near them when they are injuried.
--------------------------------



Sky optimization:
Can we disable loading Sky texture and dystopian or any textures from Wads maps that do not have any open space or window?
Game still can play the Thunder storm sound effect, but do not need rain or skies - to save resource and cpu?


texture emmisive optimization: reduce emmisive 10% to 20% less light strengh on these textures if they  have it.
W64B_1 W64B_2 W65B_1 W65B_2 NUKAGE RROCK05 RROCK01 WALL64_2
SLIME pool - remove Haze effect



Monster texture immersion:
we can rework on some monster to create immersive fear and design
Archvile: VILEA1D1 - VILEC8F2 (if idle or only moving) - its a fire demon type - we can add a some fire alive texturing to its skin to make it glowing and like its morphing

pinkydemon: SARGA1 SARGB1 - when not attacking front view only: mouth and teeth has blood - we can add a driping blood effect - similiar to the Cacodemon.

lostsoul: SKULA1 - when its is idle or only moving around make it drop fire and ambers - silimiar to painelemental fire dripping - burning or molten material falling.




Implement missing: Cloud sky atmosphere: missing RSKY2 support - we cannot change new skies(Clear,Dusk,Cloudy) visual without it, add to be supported so user can change the visual sky of burning city, same as Starport .


SmartAI adicional setting:
Some maps have monster on long distances: AI sight calculation performance improvements
We can create a setoff line of sight for monster in diferent distances:
Off = game default
Short: enable monster attack only if near the player - 2 meters?
Medium: monster will attack around 10 meters?
- question is what is the distance for maps to help calculate it better.


Patrol Mechanic:
An option to allow a new interactive way of monsters, to be walking on paths on the map, so everytime
the player start the game, the monsters are not in same position, they are on guard.
Only for Zombieman,shotgunguy,heavyduke and pinkdemons.


------------------
Global illumination and Day and night conflict and confusion:
We need to reorganize the Settings panel

Global Celestial Illumination:
This should the be main control of all Stars,Planet,Sun,Moon light = outside illumination
------------------

--- This setting panel need to be removed/renamed ----
Episodes: determining what environment a map represents.

authored episodes: selecting the sky, weather, particles and environmental mood.
changes: this may not be needed anymore we check to remove it or disable.

episode atmosphere: applying themed lightning and special interactions, particles to the environment.
This should be a new function/option moved to AIR and Particles Settings, that controls this type of change particles.

---
Episodes should become Thunder/lightning:
So we can organize all Thunder Effects and lightning  bolts in here.
What should be inside Thunder/lightning:
ThunderStorms
Allow Trong lightning Flashes
Visible lightning Bolts
Layered Mountain lightning
Environmental lightning illumination
Hell tree lightning strikes : should be independent from Episode atmosphere enable
Themed episode Lightning : should be independent from Episode atmosphere enable
---

Settings that need to be clearfied
moonlight at night:
Sun/Moon in the sky:
Goal: moonlight at night - should not be the one that turn off sun and become night and moon.
moonlight at night: should only enable Moon like source at night - similiar to how Mars planet is working - to simulate a nice bright moon at night time.
Sun/Moon in the sky: This setting should be the main Global light source for skies - If turned off and the Illumination model is PhysicalEnvironment -> this means that all light from sky will be off, turning outside spaces dark.
------------------


We need to make the new Sky enviroment the master for any changes on skies for the project.
if it Off - all changes will be the Game original art and style for Sky.

----------------------------
Abyssal Creatures:
This need a new Monster system so we can add features and new ones in future.
We have  Types to allow see how this can happen or spawn.
common
rare
unique
Legendary

DROPITENS
common - can drop ammos types or Berserk pack.
rare - drop  soul sphere (supercharge).
unique - can drop soul sphere (supercharge) and invisiblity
Legendary - drop megasphere or invulnerability


To introduce a deep horror Monsters:

Common
Alternative creatures encountered relatively frequently. Minor behavioural or elemental differences.
Rare
Unusual creatures with specific spawning conditions, distinctive abilities and resistances.
Unique
Individual supernatural entities with special identities and encounter rules. Generally limited to one per eligible map.
Legendary
Exceptional, boss-like creatures with specialized behaviour and significant atmospheric presence.

effects:
ABYSSAL FIRE 3


first experiental one:

DarkLostSoul: A variant of the lost soul but its a dark purple fire visual, it spawn from dead revenants
it eats other normal Lostsouls and can put fire on contact with player or other monsters.
its a rare type, immune to explosives.




Ghoul:a monstrous humanoid or demon-like creature in folklore and fiction, commonly associated with graveyards, luring travelers, or feeding on corpses and human flesh.
Legendary type:
Can appears from dead decorations POL3A0 HDB1A0 POL1A0 POL2A0 - a darker red ABYSSAL FIRE with a dark black aura on the body as visual - using the Archvile - VILE[8] like monster, a dark pitch oil blood, when walking it leave traces of oil on ground.
Very dangerous type: can revive 3 dead monsters at same time and spawn baron of hell, a dark purple fire as TFOGA0 effect open a quick portal and spawn demons. have double archiville life.

 


BloodyLostSoul from mancubus - FATTA1 - common type - a chance to spawn after FATTA1 dies,only spawn at night, will emerge from its dead body carcass a BloodyLostSoul - like bizarre corrupted no eyes and covered with glowing dark red blood visual lostsoul like. it is faster and shoot spill corrupted blood on player that is like hot and burn.


Hellrevenants - SKELA1D1 - Legendary type - obscure - revenants like darkgray body color and envolved with a red purple smoldering fire flames.
it also cause monsters near it to get frenzy and attacking the player with angry like nightmare mode. it fire mancubus like fire projectiles in place of the rockets. have twice the life from revenants.
Only spawn at night from demonic portals that may appear after player kills all revenants from the map.



DemonMarine: Rare type : using the already existing PLAYA1 sprites - with combine with shotgunguy AI/moviments - to incorporate a new monster - its a deadly lost marine turned into a demon soldier, armed with a dangerous plasmarifle it shoots same as arachnotron plasma. its spawn at rain time, it replace one or two shotgunguy from maps



New Abyssal:
Blood Ghost Rare - can spawn from dead marines corpses on the map. 
Blot unique - dark umbral monster - it may appear only from dark places with no sunlight - it will spawn from walls BODY_1 BODY_2 W102_2 WALL50_1 WALL50_2
it will appear from the wall and going to next valid path for monsters - that it will follow normal path to attack and kill, it can boost all monsters speed double.
Carrionnette rare - can appear from dead revenants corpes as a revenge.
FleshWizard unique - a ghouls like - with a Gray glowing light on its body - only appears at night, emmerge from water places with no light. can boost monsters doubledamage up to 4 monsters at same time.
ImpTrite rare - may appear after a Imp is gibbed. toxic acid damage.
SlimeWorm - only emmerge from mud or slime pools,very agressive to any monster or player, can suck and eat dead bodies around it.



--------------------------


immersion improvement options:
Shooting weapons give a small kickback feeling on scree - goal to create a immersion feeding for weapon impact.
(for shotgun,supershotgun,rocketlauncher and bfg9000)
Hiting monsters also produces a deep tissue like effect, player can also hear the flesh impact and punch sound.


immersive HUD Visor: all options can be changed or disable
using our chromatic aberration Effect
a small Curved Visor Distortion
if a closed shotgun/supershotgun deadly shot - blood can spill on screen.
streaks on glass effect on visor if player go outside, it dry quickly inside.

item upgrade:PVISA0 night amplicator - can become a stored item that player can activated when needed
if our Hud visor is enable, and player find a PVISA0 item, it become a special item, use can bind a key to use it.
- effects: if user find it once and get one item PVISA0 = first level will create same illumination as the setting: Illumination model - Enhanced (if we are using this settings, if not we use default game effect)
if user get another one: This will be a upgrade version: it will also improve lightin: but it will also create a ultraviolet blood view effect - so player can also see blood and monsters better, also it will display next small information near the ammo counters - or on top? = Demon: health - so player can see the monsters health if lookt at it.
for this we need to create a Item system - that can be reused later for new features.



Horror immersion: on Hell/inferno enviroment Lighting bolts can strike dead monster bodies and make it revive again - similar to the Archvile reviving hability.

improve monster injuries feeding
- when eating to recovery health it can get angry, do more damage.


improve lit light effect on monster:
BOS2A1C1 and BOSSA1 - both monster have some kind of green fire on hands, make it light emissive.


Colossal Thunderstorm - Supercell Ambience


decoration immersion:
ELECA0 - this is a computer pillar - add some small eletric effect to the white cables pixel-parts


TLP2A0 - fix decoration light not breaking



lighting improvements:
Sunlight - some monster do now show any projected shadow
add soft emissive light for green nukage liquid on: BAR1A0 BEXPA0 - acidbarrel

Items shadow:
add light and sun only to listed itens:
BON1A0 - health vial blue glass - need a simple glass transparent effect to reflect light that are very closed to it,projecting a blue light glass shadow.
BPAKA0 
ROCKA0
BROKA0
MEDIA0 medkit soft emissive light on red cross pixes
BON2C0 animated soft emissive light on green led pixes
CELPA0 animated soft emissive light on yellow oragenge led pixes
CELLA0 animated soft emissive light on green led pixes

Hellfire next update:
Increase fire damage for pellets and double the range - it should kill mancubus in 2 shoots - heavy damage + fire damage = deadly

visual improve: 
Manbucus fire ball when hit walls, have a melt effect - Thermal wall impacts - we can use this to create and improve any new Infernal Particle FX 
A hellfire hit need: strong impact sense - in place of the blood wounds it will lead hot and melt effects on the body of monsters and walls, the fire - same as Thermal wall impacts.
 improve weapon Effect:
default effects:
Hellfire discharge style: Fireballs
Flame density: 40
turbulence: 45
smoke density: 20
Thermal emission: 40


Lights Rework:

TLITE6_5 - These are red pot lights - Pot lights (recessed downlights) project light downward in a cone-shaped beam determined by the bulb's beam angle, the fixture's trim depth, and ceiling heigh.
problem: current illumination is too strong and not dim, entire room is satured with red light.
improve it to be mora natural and improve immersion



--------------------
Visor design - refiniments.
main artwork should look like: [DoomVisor-DESIGNAPPROVED.webp](artwork/DoomVisor-DESIGNAPPROVED.webp)&#x20;
need fixes:
current message like: TOXIC CONTACT [modern_hud.h](duct-tape-doom-main/platform/scene3d/modern_hud.h)   letter Cut out - broken (reference image toxic)
All texts must be complete and well aligned.
texts like Severe critical etc - must be aligned center a bit below the warnins messages (TOXIC CONTACT  type) to avoid overlapping.
when using the Visor: all ingame old messages must be converted to the new text and aligned on top screen visor center. (disable old style msgs)
old msg example: "picked up a medkit"


hud keys: give a small gap between to better align it.
hud text: MK-I MK-II text is inside the bottom visor - we move it to top visor dark part texture. it will be bellow the top screen menssages

Rad suit icon: need to be more hight pixels to be better to see and must be aligned more to left part of the bottom center visor.
example: itens - space - keys

Doomface left side part: need to be aligned up a bit - its being cut ouside&#x20;
(left side hud bottom reference image - cut out head.)
the Life circle indicator, must be redone to be well detailed clear as the approved art work.
Armor text need to be a bit smaller to fit inside the hud mask


right side bottom visor:
ammo weapon
need to rework fit the appproved art work design
What need to be:

200/200 BUCKSHOT
[WEAPON ICON]
WEAPON NAME

WEAPON ICON WE CAN USE THE [weapon_wheel.h](duct-tape-doom-main/platform/scene3d/weapon_wheel.h) ICONS THAT HAVE IT
OR PRIORITY IF IT IS POSSIBLE USE THE GAME ICONS DIRECTLY COLORED AND ADAPT TO FIT THE HUD&#x20;
THIS ALSO FOR KEYS AND USEITENS - MUST BE CLEAR
ALL ELEMENTS NEED TO BE CLEAR FOR PLAYER TO READ AND SEE.
-------------------------




### Live vision and scanner

Live vision and scanner: REWORK

BUG: WHEN ENABLE - PLAYER HAD IS DARK
BUG: MK-II WHEN ENABLE no differences are applied - we need rework on it completely.
MK-II must: 
show monster life similiar to critical hit we add under the texts depending on the order of appear on screen we stack if player point at monster  while enabled mk-ii

it must make monster that are bleeding a bit more visible - similar to effect of ultraviolet light on blood.
it must make spectro monsters more visible - we can add a soft red aura effect arount it - so it can be reused on other things later.
new: backpacks have a 15% chance to find a MK-II version.
tests passed
fixes needed:
SCANNER POSITION move to: currently is at middle of screen - not good design - intrusive for player aim - we move it to bottom part  of visor - center screen a bit above visor KEYS and visor mask so it will match the visor and will be lower and aligned.

update: backpack - fully restore time always if player have the item.





PLAYER item system:
new Mechanic for game: Special items - persistent for all maps.
first: a deployable Proton Trap:
Item that will use a modifed sprite version of CELLA0 - plasmacell - Red glow led pixels visual same box only leds
this trap after drop on ground can be picked up if not used - use key - - for dropping we can use a special dropkey if we dont have for itens.
when activated on ground it will blink a dark orange emmisive led pixels.
Effect: after it is set in 6 seconds it will be armed:

Any monster that approach near it will be gibbed to death an sucked inside of It
Effect when triggered: it will arm a medium size globe shape reactive glow energy ball and some rays that will be the area where it is affected
rays will stick on monster while it it become stunned and being stuck inside of it.
monster dying white it is in action will spread blood all around.
it will kill and suck the monster in 6 seconds whith animation of being crushed to it.
Monsters affect by it:
lostsoul,painelemental,cacodemon,archvile.
can kill up to 4 monsters at same time.
can be found on backpacks - 15% chance
on plasmacell ammo replaced on maps - 8% chance

--- trap is working:
need a audio Effect
a much bigger volumetric lighting ball effect and plasma like rays that will capture the monsters and them suck to it
like tentacles of energy - increate range area to create a better effect.



improve cyberdemon death
when it explodes it should spread blood all around heavy and many gibs pieces of meat and bowls bones etc.


Approved list:
AK47 — Assault Rifle

UAC Sniper Rifle
Category 4 — Rifle	Reuses existing Bolt Rifle architecture	Changes ammunition to bullets
Decision: approve the assets and simplified native adaptation; review scope support before final integration.

Dual Berettas — Dual 92s
Preserve alternating left/right firing.
Use the existing shared bullet reserve.
No independent magazine inventory initially.
Reuse native weapon animation states.
Preserve the supplied reload artwork for a possible later reload system.
Decision: approve the visual concept, but resolve acquisition and magazine simplification before implementation.

HM1A2 — Flame Rifle
Decision: preserve this candidate for a bounded energy-weapon extension. Do not implement it merely as an orange cosmetic replacement.
Changes: HM1A2 — ArcWire Rifle
Ammo Cells - We recreate a new style of fire 
Uses the paired projectiles and +RIPPER flag as two superheated magnetic nodes that stretch an energy filament between them as they fly.
The Twist: Instead of basic bolts, give the paired projectiles slight inward/outward sinusoidal weave (A_Weave) so they corkscrew through hallways.Because +RIPPER hits every tic an enemy touches the projectile, widening the hitbox slightly or spawning damaging trail actors between the pair turns it into a crowd-shredding laser clothesline.
Visual/Audio fit: Re-tint or keep the flickering orange glow as superheated industrial plasma wire; reuse the 4 impact frames as sparks shearing off walls.

Stunner Rifle
changes: NullPoint Rifle :  single one charged shot energy cells charge like plasma rifle Thermal
Illumination	Violet
Single Concentrated Shot: Releasing fire launches one high-velocity, pinpoint Void lance rather than a slow energy ball.
Implosion Pull (0.5s): Uses A_RadiusThrust with a negative force (e.g., -25 to -40) to violently yank nearby enemies and projectiles inward toward the violet singularity point.
All monster killed affected will start to turn glowing and transparent and desintegrate
Damage: 150 - check ideas



examine:
textel-aligned baked lights - places on walls looks weird small block of light
parts of texture are bright other darker



fix: when user using invisiblity powerup - if user actave flashlight monster can see the player.



improve: Proton Trap - expand range to catches more, add sound fx

improve2: Proton Trap - monsters catched by the rays need to be pulled to the center of the trap with stronge force.
monster trapped by the ray also will glow as being desintegrated - similiar to NullPoint Rifle - effect.



chaingun like small kickback ,rifles like :m16 or bolt add weapon small recoil feedback to increase immersion - same as shotgun


ArcWire Rifle - improve animation and effect: first second it shoot from the weapon: the energy balls and wire effect is all together at point of the gun - concentrate all damage at close range, and it opens the wire  energy arcs when go further away
also improve monster damge effect - it will let a termite burn on skin like a fire line, also on walls.
for lower tier monsters like zombies and imps, it will gib them as it cut it through and the body effect will be like a Exothermic Reaction,  glowing burned flesh for before it becomes carbonized.

NullPoint Rifle - add emissive light effect to weapon so it will glow and illuminate surroundings, specially at night.
add weapon idle soundlopp PlasmaIdleLoop


Ak47 - single press shooting 2 projects - make 1 per shot press.





(future)Patrol Mechanic improvements: when monster on patrol if it hear a nearby shoot or monster dying it will go investigate




Immersion Moving Sun:
First option: Dynamic Stellar Sky
We have a day night system - now we need to better connect it to sky moviment
So sun will move across sky to increate immersion

Second: Only move Sun position when player change Map - so it gives a impression that current position map is changing the world around.

Add Shooting stars at night - can happen 2-4 random times.



updated src base to work one.
next improvements and changes:
make dual beretta full-auto like pistol.
M16 - new wad uploaded - first check if we can just replace the art animation from current m16 with this new one on the wad.
if not possible - than we replace the old m16 with this new one.
Need to add implement the new Shotgun SRSG to the shotguns slots so we will have 3 shotguns option.

rewriting our own weapon wheel


ArcWire Rifle - new feature improvement and optimization:
Cacodemons,Painelemental - if map contains lava or acid - if the monster is flying over it - if monster is hit by ArcWire rifle: monster will fallon the acid or lava  - suffering burn damage as it cannot fly, it can move, but cannot fly up.


Monsters that dye burned by anyfire type : will not trigger decomposition,worms flies etc


add soft glow/emissive light to teleports  GATE1 GATE2 GATE3 GATE4


add a new pointer debugger on diagnostics tab: when enable will display itens and textures names on top of the screen - so it make easy to debug what item or texture is that.



In game Saving: add option to auto save on new map - so if player dies on that level it will back with progress last saved correctly

HUD FIX: UNIFIED hud need to rework: if we disable the immerison Visor, and only use the Unified: the font size is bad and visually.
right side: 
apply the same info visual to Unified: same font,positions and arrangement.

VISOR update rework on death: bleeding on screen and broken visor glass - to increase immersion if player dies.

Check and update if need:
FleshWizard - need a aura glow effect emmisive - if it dont have.
Blot - strong emissie red glow eyes light 
Blood Ghost - dark red glowing aura around it.
Abaddon - emissive glow eyes and all attacks
Carrionnette - change its death: correct to when it spawns it will delete revenants body.
Azazel - red glow wings emissive light


Weapon adjustments:
Rifles,Snipers,AK47 - lower damage againt bones creatures like revenants.


Glass rework: 
create a Glass Simulation system - so we can reuse it on any glass like feature.
Great visual immerison and optmizations.

Glass features: visual ack as a glass when it is hit or shattered and hit way. 
Diffent weapons reaction: rifles will mark glass and break only after 4-5 shoots, shotgun can break it all, plasmas types will melt hot and a hole on it,explovives will destroy totally it.

better glass sounds: we will improve new sounds later .ogg to replace syntetized ones. [fracture_synth.c (line 186)](/F:/Programming/C/HellForge-Doom-main/duct-tape-doom-main/platform/audio/fracture_synth.c:186) 
new sounds should be at duct-tape-doom-main\assets\hellforgesounds - so it will be compiled and bundled with launcher.
-----------------------
Remaining implementation limitations
To complete the entire approved specification, the following work remains:
- Shared glass adapters for monitors, light fixtures, decorations and the visor.
- Small flying glass chips from individual rifle impacts.
- Connected Bolo fracture artwork.
- Heated glass edges following Hellfire impacts.
- Separate Nullpoint radial glass destruction.
- Thermal heat distortion and localized progressive weather penetration.
- Automatic OGG generation in the launcher build pipeline.


immerison Visor shattered glass on death - improve shader quality to make it looks more like a real broken glass.


Liquid System Simulation:
A new framework for liquids.
To better optmize and organize how liquids in the game works and affects we can create a oriented central simulation
Rain,pools,blood,splashes,puddles,rundown water,wet surfaces on rain walls.




dystopian immersion:
add a orange dark aura to planet mars at night.
Deimos rework: Blackhole - like Eclipsemoon but with a Blackhole strong visual
strong deep space and isolation
Deimos is small and have few Doom bases.




Blood Ghost  - change melting dying effect to : it burn and desintegrate.


#-----
Update launcher with all settings and groups same as ingame so it will be easier for player to find and change it outside the game.
Align CLEAR CACHE button on same row of other buttons - but move it to right, also move  CLEAR ALL so both buttons stays on the right side separated from the other buttons, also add a glow red on the button border as they are dangerous buttons actions. 
Add button to open the config folder root and other to open the cache folder root
remove button coop/lan
improve BuildLabel to more update feature: Like Abyssal Monsters/ Dynamic Atmosphere / Kinetic Horror / Global Illumination


https://doom.fandom.com/wiki/Thing_types
https://www.doomwiki.org/wiki/DeHackEd#Code_pointers