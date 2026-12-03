#include "internal.h"
#include "../decoration_ambience_rules.h"
#include "../reactive_decoration_rules.h"
#include "../wad_probe.h"
#include <iterator>

extern "C" {
#include "../../linuxdoom-1.10/p_local.h"
#include "../../linuxdoom-1.10/s_sound.h"
#include "../../linuxdoom-1.10/sounds.h"
}

namespace doom3d {
namespace {

using namespace doom_reactive_decor;
constexpr size_t maxStates=512, maxHits=8, maxVariants=128;
constexpr int maxDestructionEffects=8;

struct State {
    Family family;
    Stage stage=Stage::Damaged;
    int integrity, lastImpactTic=0;
    uint64_t identity;
    float impulse=0;
    int lastSoundTic=-TICRATE, lastDripTic=-TICRATE;
};
std::unordered_map<const mobj_t *,State> statesByActor;
uint64_t nextIdentity=0;
int destructionTic=-1, destructionEffects=0, impactTic=-1, impactEffects=0;
unsigned activeRemains=0;
unsigned remainsLevel=~0u;

struct FamilyArt {
    int frames;
    int width,height,left,top;
    std::array<uint32_t,4> fingerprints;
};

// Read from the original Doom II IWAD. Organic fingerprints are owned by
// validatedDecorationArt(); sizes can vary between organic frames.
constexpr FamilyArt familyArt[]={
    {},
    {3,0,0,0,0,{}},
    {1,0,0,0,0,{}},
    {1,0,0,0,0,{}},
    {1,23,48,9,43,{0x3926b4b6}},
    {4,23,80,11,77,{0x9645015d,0xa41e6c85,0x9edd89b5,0xe5e2d64c}},
    {4,21,60,10,57,{0xe024b115,0xc118fee2,0xe628e9c1,0xc279ae19}},
    {1,0,0,0,0,{}}, {1,0,0,0,0,{}}, {1,0,0,0,0,{}},
    {1,0,0,0,0,{}}, {1,0,0,0,0,{}}, {1,0,0,0,0,{}},
    {1,0,0,0,0,{}}, {1,0,0,0,0,{}}, {1,0,0,0,0,{}},
    {2,0,0,0,0,{}}, {1,0,0,0,0,{}}, {1,0,0,0,0,{}}
};

struct Artwork {
    int lump=-1;
    bool valid=false;
    // CPU-only fallback for a native frame that the renderer has yet to use.
    Image decoded{};
};
Artwork checkedArt[std::size(familyArt)][4];
std::map<int,Artwork> groundArt; // At most the explicitly admitted terminal floor patches.
std::map<std::array<int,3>,int> variants;

std::unordered_map<const mobj_t *,size_t> lampBindings;
std::set<size_t> pendingLampRemovals;
bool lampBakeModified=false;

Family reactiveFamily(const mobj_t &thing)
{
    switch(thing.type) {
    case MT_MISC51: case MT_MISC60:
        return thing.sprite==SPR_GOR1?Family::HangingTwitch:Family::None;
    case MT_MISC54: case MT_MISC57:
        return thing.sprite==SPR_GOR4?Family::HangingRemains:Family::None;
    case MT_MISC52: case MT_MISC56:
        return thing.sprite==SPR_GOR2?Family::HangingGOR2:Family::None;
    case MT_MISC53: case MT_MISC58:
        return thing.sprite==SPR_GOR3?Family::HangingGOR3:Family::None;
    case MT_MISC55: case MT_MISC59:
        return thing.sprite==SPR_GOR5?Family::HangingGOR5:Family::None;
    case MT_MISC78: return thing.sprite==SPR_HDB1?Family::HangingHDB1:Family::None;
    case MT_MISC79: return thing.sprite==SPR_HDB2?Family::HangingHDB2:Family::None;
    case MT_MISC80: return thing.sprite==SPR_HDB3?Family::HangingHDB3:Family::None;
    case MT_MISC81: return thing.sprite==SPR_HDB4?Family::HangingHDB4:Family::None;
    case MT_MISC82: return thing.sprite==SPR_HDB5?Family::HangingHDB5:Family::None;
    case MT_MISC83: return thing.sprite==SPR_HDB6?Family::HangingHDB6:Family::None;
    case MT_MISC75: return thing.sprite==SPR_POL6?Family::LivingImpaled:Family::None;
    case MT_MISC61: return thing.sprite==SPR_HEAD?Family::GroundBody:Family::None;
    case MT_MISC62: case MT_MISC68: case MT_MISC69:
        return thing.sprite==SPR_PLAY?Family::GroundBody:Family::None;
    case MT_MISC63: return thing.sprite==SPR_POSS?Family::GroundBody:Family::None;
    case MT_MISC64: return thing.sprite==SPR_SARG?Family::GroundBody:Family::None;
    case MT_MISC66: return thing.sprite==SPR_TROO?Family::GroundBody:Family::None;
    case MT_MISC67: return thing.sprite==SPR_SPOS?Family::GroundBody:Family::None;
    case MT_MISC71: return thing.sprite==SPR_POL5?Family::GroundFlesh:Family::None;
    case MT_MISC74:
        return thing.sprite==SPR_POL1?Family::ImpaledBody:Family::None;
    case MT_MISC31:
        return thing.sprite==SPR_COLU?Family::FloorLamp:Family::None;
    case MT_MISC29:
        return thing.sprite==SPR_TLMP?Family::TallTechLamp:Family::None;
    case MT_MISC30:
        return thing.sprite==SPR_TLP2?Family::ShortTechLamp:Family::None;
    default:
        return Family::None;
    }
}

bool sessionAllowed()
{
    return gamestate==GS_LEVEL&&!netgame&&!demoplayback&&!demorecording&&Game_WadKind()==DOOM_WAD_DOOM;
}

bool organicNative(const mobj_t &thing)
{
    return thing.info&&thing.info->spawnhealth==stockHealth&&!thing.player&&
        !(thing.flags&(MF_SHOOTABLE|MF_COUNTKILL|MF_CORPSE|MF_NOBLOOD));
}

int artFrame(const mobj_t &thing,Family family,bool destroyed)
{
    return destroyed&&!ground(family)?0:thing.frame&FF_FRAMEMASK;
}

bool validFrame(const mobj_t &thing,Family family,int frame)
{
    if(family==Family::None||frame<0)return false;
    if(ground(family)) {
        const auto spawn=thing.info?thing.info->spawnstate:S_NULL;
        return spawn!=S_NULL&&thing.state==&::states[spawn]&&
            ::states[spawn].sprite==thing.sprite&&frame==(::states[spawn].frame&FF_FRAMEMASK);
    }
    return frame<familyArt[static_cast<size_t>(family)].frames;
}

bool categoryEnabled(Material material)
{
    switch(material) {
    case Material::Organic: return settings.destructibleOrganicDecorations!=0;
    case Material::Electrical: return settings.destructibleLightFixtures&&settings.shootableLights;
    default: return false;
    }
}

int frameLump(const mobj_t &thing,int frame)
{
    if(thing.sprite<0||thing.sprite>=numsprites)return -1;
    const auto &sprite=sprites[thing.sprite];
    if(frame<0||frame>=sprite.numframes)return -1;
    const auto &sf=sprite.spriteframes[frame];
    if(sf.rotate||sf.lump[0]<0)return -1;
    const int lump=firstspritelump+sf.lump[0];
    return lump>=0&&lump<numlumps?lump:-1;
}

Artwork *stockFrame(const mobj_t &thing,Family family,int frame)
{
    const int lump=frameLump(thing,frame);
    if(lump<0||!validFrame(thing,family,frame))return nullptr;
    const auto index=static_cast<size_t>(family);
    const FamilyArt &art=familyArt[index];
    auto &check=ground(family)?groundArt[lump]:checkedArt[index][frame];
    if(check.lump!=lump) {
        check={};
        check.lump=lump;
        if(doom_reactive_decor::profile(family).material==Material::Organic) {
            if(ground(family)) {
                // Exact native terminal state + base IWAD origin. No arbitrary
                // PWAD art and no guessed pixel masks for placed floor corpses.
                const int size=W_LumpLength(lump);
                if(size>=8&&size<=32768&&numlumps>0&&lumpinfo[0].handle>=0&&
                   lumpinfo[lump].handle==lumpinfo[0].handle&&W_CheckNumForName((char*)"FREEDOOM")<0) {
                    const auto *patch=static_cast<const patch_t *>(W_CacheLumpNum(lump,PU_CACHE));
                    const int width=SHORT(patch->width),height=SHORT(patch->height);
                    check.valid=width>0&&width<=128&&height>0&&height<=128&&size>=8+4*width;
                }
            } else check.valid=validatedDecorationArt(thing,lump,frame)!=nullptr;
        } else {
            const int size=W_LumpLength(lump);
            if(size<8+4*art.width||size>8192)return nullptr;
            const auto *data=static_cast<const byte *>(W_CacheLumpNum(lump,PU_CACHE));
            uint32_t hash=2166136261u;
            for(int i=0;i<size;++i)hash=(hash^data[i])*16777619u;
            const auto *patch=reinterpret_cast<const patch_t *>(data);
            check.valid=hash==art.fingerprints[frame]&&SHORT(patch->width)==art.width&&
                SHORT(patch->height)==art.height&&SHORT(patch->leftoffset)==art.left&&SHORT(patch->topoffset)==art.top;
        }
    }
    return check.valid?&check:nullptr;
}

bool otherStockFrames(const mobj_t &thing,Family family,int current=-1)
{
    if(ground(family)) {
        const int frame=thing.frame&FF_FRAMEMASK;
        return stockFrame(thing,family,frame)&&!voxelSpriteAvailable(thing.sprite,frame);
    }
    const int frames=familyArt[static_cast<size_t>(family)].frames;
    for(int frame=0;frame<frames;++frame) {
        if(frame!=current&&(!stockFrame(thing,family,frame)||voxelSpriteAvailable(thing.sprite,frame)))
            return false;
    }
    return frames>0;
}

State *stateFor(const mobj_t *thing)
{
    if(!thing||!sessionAllowed())return nullptr;
    const auto found=statesByActor.find(thing);
    if(found!=statesByActor.end())return &found->second;
    // Native saves preserve the positive organic health encoding. Rehydrate
    // only verified stock actors; transient motion/audio never replay on load.
    if(thing->health>=stockHealth||thing->health<=0||!organicNative(*thing))return nullptr;
    const Family family=reactiveFamily(*thing);
    const auto spec=doom_reactive_decor::profile(family);
    if(spec.material!=Material::Organic||!encoded(thing->health,spec.integrity)||
       statesByActor.size()>=maxStates||!otherStockFrames(*thing,family))return nullptr;
    const int integrity=remaining(thing->health,spec.integrity);
    return &statesByActor.emplace(thing,State{family,stage(integrity,spec.integrity),
        integrity,leveltime-10*TICRATE,++nextIdentity}).first->second;
}

const Image &cpuArtwork(Artwork &art)
{
    const auto found=images.find(-1-art.lump);
    if(found!=images.end())return found->second;
    Image &image=art.decoded;
    if(image.pixels.empty()) {
        const int size=W_LumpLength(art.lump);
        const auto *data=static_cast<const byte *>(W_CacheLumpNum(art.lump,PU_CACHE));
        const auto *patch=reinterpret_cast<const patch_t *>(data);
        image.width=SHORT(patch->width);
        image.height=SHORT(patch->height);
        image.left=SHORT(patch->leftoffset);
        image.top=SHORT(patch->topoffset);
        image.pixels=indexedPatchPixels(data,size,image.width,image.height);
        const auto *palette=static_cast<const byte *>(W_CacheLumpName((char*)"PLAYPAL",PU_CACHE));
        image.glowWeight=doom_sprite_glow(image.pixels.data(),size_t(image.width)*image.height,palette,image.glow.data());
        image.glowHeight=doom_sprite_glow_height(image.pixels.data(),image.width,image.height,palette,image.glow.data());
    }
    return image;
}

// Authored on the verified opaque art. Exclude GOR suspension links and
// the exposed POL1 stake. For lamps the lens cutouts follow the lamp heads.
bool impactRegion(Family family,int x,int y,int height)
{
    switch(family) {
    case Family::HangingTwitch: return y>=14;
    case Family::HangingRemains: return y>=18;
    case Family::ImpaledBody: return y>=11&&y<54;
    case Family::LivingImpaled: return y>=8&&y<height-12;
    case Family::HangingGOR2: case Family::HangingGOR3: case Family::HangingGOR5:
        return y>=12;
    case Family::HangingHDB1: case Family::HangingHDB2: case Family::HangingHDB3:
    case Family::HangingHDB4: case Family::HangingHDB5: case Family::HangingHDB6:
        return y>=8;
    case Family::GroundBody: case Family::GroundFlesh: return true;
    case Family::FloorLamp: return x>=6&&x<=16&&y>=3&&y<=6;
    case Family::TallTechLamp:
        if(y==5)return x>=6&&x<=16;
        return y>=6&&y<=16&&((x>=1&&x<=2)||(x>=5&&x<=17)||(x>=20&&x<=21));
    case Family::ShortTechLamp:
        // Include the housing between the two emitters and just below them.
        return y>=0&&y<=18;
    default: return false;
    }
}

bool retainedHangingPixel(Family family,int x,int y,float anchor)
{
    // Frame A. Source coverage still decides the exact contour.
    if(family==Family::HangingTwitch)
        return (x>=9&&x<=11&&y<=15)||(y>=14&&y<=23&&x>=9+(y>=22)&&x<=17-(y>=19?2:0));
    if(family==Family::HangingRemains)
        return (x>=6&&x<=8&&y<=19)||(y>=18&&y<=26&&x>=5&&x<=10+(y<21));
    return std::abs(x+.5f-anchor)<=2.f&&y<12;
}

struct Hit {
    const mobj_t *thing=nullptr;
    Family family=Family::None;
    float fraction=0,x=0,y=0,z=0;
};

struct Shot {
    double x,y,z,dx,dy,dz;
    float nx,ny,rx,ry;
    double end;
};

Hit spriteHit(const mobj_t &thing,const Shot &shot,bool organicOnly)
{
    if((thing.flags&MF_SHOOTABLE)||!thing.subsector||!thing.subsector->sector)return {};
    const Family family=reactiveFamily(thing);
    const auto spec=doom_reactive_decor::profile(family);
    if(!categoryEnabled(spec.material)||(organicOnly&&spec.material!=Material::Organic)||
       (spec.material==Material::Organic&&(!organicNative(thing)||thing.health<=0))||
       reactiveDecorationDestroyed(&thing))return {};

    // The same camera-facing plane as geometry.cpp, using the shooter's
    // simulation yaw so pellet spread does not rotate the target artwork.
    const double ox=units(thing.x)-shot.x, oy=units(thing.y)-shot.y;
    const double facing=shot.dx*shot.nx+shot.dy*shot.ny;
    if(facing<=0)return {};
    const double frac=(ox*shot.nx+oy*shot.ny)/facing;
    if(frac<0||frac>=shot.end)return {};
    float across=float((shot.dx*frac-ox)*shot.rx+(shot.dy*frac-oy)*shot.ry);
    if(std::abs(across)>96)return {}; // Bound expanded artwork and impact roll.
    const int frame=thing.frame&FF_FRAMEMASK;
    if(!validFrame(thing,family,frame))return {};
    auto *current=stockFrame(thing,family,frame);
    // Exclude families supplied by the active voxel pack so a later F4
    // toggle never replaces a destroyed sprite with an intact model.
    if(!current||voxelSpriteAvailable(thing.sprite,frame))return {};
    const Image &image=cpuArtwork(*current);
    const auto &sf=sprites[thing.sprite].spriteframes[frame];
    const bool flip=sf.flip[0]!=0;
    const float top=decorationSpriteTop(thing,image);
    const float z=float(shot.z+shot.dz*frac);
    float down=top-z;
    const float reaction=reactiveDecorationRoll(thing,0);
    const auto *ambient=decorationArt(thing,current->lump);
    const auto *art=ambient?ambient:(reaction!=0?validatedDecorationArt(thing,current->lump,frame):nullptr);
    if(art) {
        const float ceiling=units(thing.subsector->sector->ceilingheight);
        float pivotDown=std::max(0.f,top-ceiling);
        const float sway=ambient?decorationRoll(thing,*ambient,0,shot.rx,shot.ry,top,ceiling,pivotDown):0.f;
        const float maxRoll=stateFor(&thing)?rollLimit:.05236f;
        const float roll=std::clamp(sway+reaction,-maxRoll,maxRoll);
        const float pivot=decorationPivot(*art,image,flip);
        doom_decor::SpriteRoll{pivot,pivotDown,-std::sin(roll),std::cos(roll)}.apply(across,down);
    }
    across+=image.left;
    int x=int(std::floor(across)),y=int(std::floor(down));
    if(flip)x=image.width-1-x;
    if(x<0||x>=image.width||y<0||y>=image.height||
       !image.pixels[2*(size_t(y)*image.width+x)+1]||!impactRegion(family,x,y,image.height))return {};
    if(!otherStockFrames(thing,family,frame))return {};
    return {&thing,family,float(frac),float(shot.x+shot.dx*frac),float(shot.y+shot.dy*frac),z};
}

void damageDecoration(const Hit &hit,int damage,const Shot &shot)
{
    const auto spec=doom_reactive_decor::profile(hit.family);
    const bool organic=spec.material==Material::Organic;
    if(damage<=0||spec.material==Material::None)return;
    if(organic&&(!organicNative(*hit.thing)||hit.thing->health<=0||
       (hit.thing->health!=stockHealth&&!encoded(hit.thing->health,spec.integrity))))return;
    State *cached=stateFor(hit.thing);
    if(!cached) {
        if(statesByActor.size()>=maxStates)return;
        cached=&statesByActor.emplace(hit.thing,State{hit.family,Stage::Damaged,
            spec.integrity,leveltime,++nextIdentity}).first->second;
    }
    State &state=*cached;
    if(state.family!=hit.family||state.stage==Stage::Destroyed)return;
    const double length=std::hypot(shot.dx,shot.dy);
    const float dx=length>0?float(shot.dx/length):1.f,dy=length>0?float(shot.dy/length):0.f;
    const float oldRoll=reactiveDecorationRoll(*hit.thing,0);
    state.integrity=damageIntegrity(state.integrity,damage);
    state.stage=organic?stage(state.integrity,spec.integrity):
        (state.integrity>0?Stage::Damaged:Stage::Destroyed);
    state.lastImpactTic=leveltime;
    const uint32_t seed=hash32(uint32_t(state.identity)^hash32(r_levelserial)^uint32_t(leveltime));
    if(organic) {
        // Native actors are mutable on the simulation thread. Store integrity
        // without marking the prop shootable, dead, or a counted monster.
        const_cast<mobj_t *>(hit.thing)->health=encodedHealth(state.integrity,spec.integrity);
        const float facing=dx*shot.rx+dy*shot.ry;
        const float sign=std::abs(facing)>.05f?(facing<0?-1.f:1.f):((seed&1)?1.f:-1.f);
        state.impulse=std::clamp(oldRoll+sign*(.035f+.004f*std::min(damage,40)),-rollLimit,rollLimit);
        if(impactTic!=leveltime){impactTic=leveltime;impactEffects=0;}
        if(impactEffects<maxImpactEffects) {
            ++impactEffects;
            if(settings.organicImpactBlood)
                emitReactiveDecorationBlood(hit.x,hit.y,hit.z,dx,dy,damage,seed);
            if(settings.organicImpactSounds&&leveltime-state.lastSoundTic>=TICRATE/2) {
                const bool pain=vocal(hit.family)&&seed%4==0&&state.stage!=Stage::Destroyed;
                S_StartSound(const_cast<mobj_t *>(hit.thing),pain?sfx_plpain:sfx_slop);
                state.lastSoundTic=leveltime;
            }
        }
    }
    if(state.stage!=Stage::Destroyed)return;
    if(!organic)queueReactiveLampRemoval(hit.thing);
    if(destructionTic!=leveltime){destructionTic=leveltime;destructionEffects=0;}
    if(destructionEffects>=maxDestructionEffects)return;
    ++destructionEffects;
    if(!organic) {
        const float normal[3]={-dx,-dy,0};
        const int frame=hit.thing->frame&FF_FRAMEMASK;
        if(auto *art=stockFrame(*hit.thing,hit.family,frame))
            reactiveLampFailure(decorationSource(*hit.thing,&cpuArtwork(*art)),normal,spec.sparks);
    } else if(settings.organicImpactBlood) {
        const int intensity=std::clamp(settings.organicDestructionIntensity,50,150);
        const int pieces=std::max(1,(spec.fragments+(damage>=spec.integrity?2:0))*intensity/100);
        emitReactiveDecorationFragments(hit.x,hit.y,hit.z,dx,dy,pieces,seed);
    }
}

} // namespace

void reactiveDecorationShot(const mobj_t *shooter,fixed_t x,fixed_t y,fixed_t z,
    fixed_t dx,fixed_t dy,fixed_t dz,fixed_t endfrac,int damage,int organicOnly)
{
    if(!shooter||!settings.accelerated||!settings.reactiveDecorations||(organicOnly&&!settings.destructibleOrganicDecorations)||gamestate!=GS_LEVEL||
       netgame||demoplayback||demorecording||Game_WadKind()!=DOOM_WAD_DOOM||
       (!categoryEnabled(Material::Organic)&&!categoryEnabled(Material::Electrical))||
       !blocklinks||endfrac<=0||(!dx&&!dy))return;
    const double yaw=shooter->angle*(2.0*doomPi/4294967296.0);
    const float nx=float(std::cos(yaw)),ny=float(std::sin(yaw));
    const Shot shot={units(x),units(y),units(z),units(dx),units(dy),units(dz),nx,ny,ny,-nx,
        std::min(1.0,double(endfrac)/FRACUNIT)};
    std::array<Hit,maxHits> hits{};
    size_t count=0;

    // Sample at half-block intervals and visit the eight neighboring cells.
    // An opaque pixel may extend across a block boundary from its actor.
    // The centers move monotonically, so only the prior window can overlap.
    constexpr int maxSteps=64;
    const int steps=std::max(1,int(std::ceil(std::max(std::abs(shot.dx),std::abs(shot.dy))*
        shot.end/(MAPBLOCKUNITS/2))));
    const int through=std::min(steps,maxSteps);
    const double bx=units(bmaporgx),by=units(bmaporgy);
    int prevX=INT_MIN,prevY=INT_MIN;
    for(int step=0;step<=through;++step) {
        const double t=shot.end*step/steps;
        const int cx=int(std::floor((shot.x+shot.dx*t-bx)/MAPBLOCKUNITS));
        const int cy=int(std::floor((shot.y+shot.dy*t-by)/MAPBLOCKUNITS));
        if(cx==prevX&&cy==prevY)continue;
        for(int iy=std::max(0,cy-1);iy<=std::min(bmapheight-1,cy+1);++iy)
            for(int ix=std::max(0,cx-1);ix<=std::min(bmapwidth-1,cx+1);++ix) {
                if(prevX!=INT_MIN&&std::abs(ix-prevX)<=1&&std::abs(iy-prevY)<=1)continue;
                for(const mobj_t *thing=blocklinks[size_t(iy)*bmapwidth+ix];thing;thing=thing->bnext) {
                    const Hit hit=spriteHit(*thing,shot,organicOnly!=0);
                    if(!hit.thing)continue;
                    size_t pos=0;
                    while(pos<count&&hits[pos].fraction<=hit.fraction)++pos;
                    if(pos==hits.size())continue;
                    if(count<hits.size())++count;
                    for(size_t n=count-1;n>pos;--n)hits[n]=hits[n-1];
                    hits[pos]=hit;
                }
            }
        prevX=cx;
        prevY=cy;
    }
    // Blockmap lookup and admission are synchronous on the simulation thread.
    for(size_t i=0;i<count;++i)damageDecoration(hits[i],damage,shot);
}

void reactiveDecorationBlast(const mobj_t *thing,const mobj_t *spot,int damage)
{
    if(!thing||!spot||damage<=0||!settings.accelerated||!settings.reactiveDecorations||
       !sessionAllowed()||(thing->flags&MF_SHOOTABLE)||!thing->subsector||
       !thing->subsector->sector||reactiveDecorationDestroyed(thing))return;
    const Family family=reactiveFamily(*thing);
    const auto spec=doom_reactive_decor::profile(family);
    if(!categoryEnabled(spec.material)||(spec.material==Material::Organic&&
       (!organicNative(*thing)||thing->health<=0)))return;
    const int frame=thing->frame&FF_FRAMEMASK;
    auto *art=stockFrame(*thing,family,frame);
    if(!art||voxelSpriteAvailable(thing->sprite,frame)||!otherStockFrames(*thing,family,frame))return;
    double dx=units(thing->x)-units(spot->x),dy=units(thing->y)-units(spot->y);
    if(dx==0&&dy==0)dx=1;
    const Shot shot={units(spot->x),units(spot->y),units(spot->z),dx,dy,0,0,0,0,0,1};
    float z=units(thing->z);
    if(spec.material==Material::Organic) {
        const auto &image=cpuArtwork(*art);
        const float top=decorationSpriteTop(*thing,image);
        const float bottom=std::max(units(thing->floorz),top-image.height);
        z=std::clamp(top-image.height*.5f,bottom,std::max(bottom,units(thing->ceilingz)));
        // Radius callback uses native XY reach/sight. Don't affect hanging
        // flesh several floors above a blast just because XY happens to match.
        const float vertical=std::abs(z-units(spot->z));
        if(vertical>=damage+16)return;
        damage=std::max(1,damage-int(std::max(0.f,vertical-16.f)));
    }
    damageDecoration({thing,family,0,units(thing->x),units(thing->y),z},damage,shot);
}

void reactiveDecorationProjectile(const mobj_t *thing,const mobj_t *missile,int damage)
{
    if(!thing||!missile||!settings.accelerated||!settings.reactiveDecorations||
       !sessionAllowed()||missile->type==MT_ROCKET||damage<=0||
       !organicNative(*thing)||thing->health<=0||reactiveDecorationDestroyed(thing))return;
    const Family family=reactiveFamily(*thing);
    if(doom_reactive_decor::profile(family).material!=Material::Organic||!categoryEnabled(Material::Organic)||
       !otherStockFrames(*thing,family)||!thing->subsector)return;
    const int frame=thing->frame&FF_FRAMEMASK;
    auto *art=stockFrame(*thing,family,frame);
    if(!art)return;
    const auto &image=cpuArtwork(*art);
    const float top=decorationSpriteTop(*thing,image);
    const float z=units(missile->z)+units(missile->height)*.5f;
    if(z<top-image.height||z>top)return;
    const Shot shot={units(missile->x),units(missile->y),z,units(missile->momx),
        units(missile->momy),0,0,0,0,0,1};
    damageDecoration({thing,family,0,units(thing->x),units(thing->y),z},damage,shot);
}


bool reactiveDecorationDestroyed(const mobj_t *thing)
{
    const auto *state=stateFor(thing);
    return state&&state->stage==Stage::Destroyed;
}

bool reactiveLampDestroyed(const mobj_t &thing)
{
    const auto *state=stateFor(&thing);
    return state&&state->stage==Stage::Destroyed&&
        reactiveFamily(thing)==state->family&&doom_reactive_decor::profile(state->family).material==Material::Electrical;
}

float reactiveDecorationRoll(const mobj_t &thing,float fraction)
{
    const auto *state=stateFor(&thing);
    if(!state||state->stage==Stage::Destroyed||!settings.organicImpactMotion||!doom_reactive_decor::profile(state->family).hanging)return 0;
    const float age=std::max(0.f,(leveltime-state->lastImpactTic+fraction)/TICRATE);
    return state->impulse*std::sin(age*8.f)*std::exp(-age*2.8f);
}

Image *reactiveDecorationImage(const mobj_t &thing,int lump,int &key)
{
    const auto *state=stateFor(&thing);
    if(!state||reactiveFamily(thing)!=state->family)return nullptr;
    const bool destroyed=state->stage==Stage::Destroyed;
    const int frame=artFrame(thing,state->family,destroyed);
    if(!validFrame(thing,state->family,frame)||
        frameLump(thing,frame)!=lump||!stockFrame(thing,state->family,frame))return nullptr;
    const bool electrical=doom_reactive_decor::profile(state->family).material==Material::Electrical;
    const bool removeCoverage=destroyed&&!electrical&&doom_reactive_decor::profile(state->family).hanging&&!(thing.flags&MF_SOLID);
    const std::array<int,3> id={lump,int(state->stage),int(removeCoverage)};
    const auto found=variants.find(id);
    if(found!=variants.end()) {key=found->second;return &images.at(key);}
    if(variants.size()>=maxVariants)return nullptr;
    const Image &source=lumpImage(lump,false);
    auto pixels=source.pixels;
    const auto *art=removeCoverage?validatedDecorationArt(thing,lump,frame):nullptr;
    const float anchor=art?decorationPivot(*art,source,false)+source.left:source.width*.5f;
    const auto *palette=static_cast<const byte *>(W_CacheLumpName((char*)"PLAYPAL",PU_CACHE));
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x) {
        const size_t at=2*(size_t(y)*source.width+x);
        if(!pixels[at+1])continue;
        if(removeCoverage&&!retainedHangingPixel(state->family,x,y,anchor)) {
            pixels[at+1]=0;
            continue;
        }
        if(!impactRegion(state->family,x,y,source.height))continue;
        const auto *rgb=palette+3*pixels[at];
        const float mark=hash32(unsigned(x+y*source.width))%11<3?.74f:1.f;
        if(electrical) {
            const float value=(.299f*rgb[0]+.587f*rgb[1]+.114f*rgb[2])*mark/255.f;
            const float scale=destroyed?1.f:2.f;
            pixels[at]=paletteIndex({value*.26f*scale,value*.28f*scale,value*.29f*scale},palette);
        } else {
            const float scale=(destroyed?.50f:state->stage==Stage::Critical?.64f:.88f)*mark/255.f;
            pixels[at]=paletteIndex({rgb[0]*scale,rgb[1]*scale*.80f,rgb[2]*scale*.78f},palette);
        }
    }
    auto normals=spriteNormals(source.width,source.height,pixels.data());
    key=allocateGeneratedImageKey();
    auto &image=images.emplace(key,upload(source.width,source.height,pixels.data(),
        source.left,source.top,nullptr,normals.data())).first->second;
    variants.emplace(id,key);
    return &image;
}

int reactiveDecorationRenderFrame(const mobj_t &thing)
{
    return artFrame(thing,reactiveFamily(thing),reactiveDecorationDestroyed(&thing));
}

bool reactiveDecorationFood(const mobj_t &thing)
{
    if(!settings.accelerated||!settings.reactiveDecorations||!settings.destructibleOrganicDecorations||
       !settings.organicDecorationFeeding||!settings.monsterFeeding||!sessionAllowed()||
       !organicNative(thing)||!thing.subsector||!thing.subsector->sector||
       (thing.flags&(MF_SOLID|MF_NOBLOCKMAP|MF_SPAWNCEILING|MF_NOGRAVITY))||
       thing.tics!=-1||std::abs(int64_t(thing.z)-thing.floorz)>8LL*FRACUNIT||
       std::abs(int64_t(thing.momx))+std::abs(int64_t(thing.momy))+std::abs(int64_t(thing.momz))>FRACUNIT||
       P_HazardSectorInfo(thing.subsector->sector).kind!=HAZARD_NONE)return false;
    const Family family=reactiveFamily(thing);
    return ground(family)&&!reactiveDecorationDestroyed(&thing)&&
        (thing.health>0||(family==Family::GroundFlesh&&thing.health==0))&&
        otherStockFrames(thing,family);
}

// Called once in the existing simulation-side sector iteration, before
// presentation snapshots. Never spawn/remove an actor inside a trace iterator.
bool tickReactiveDecoration(mobj_t &thing,float rx,float ry,unsigned &dripBudget)
{
    if(!settings.accelerated||!P_ReactiveOrganicCandidate(thing.type)||!sessionAllowed()||
       !thing.subsector||!thing.subsector->sector)return false;
    // Generated floor flesh has health zero but never MF_CORPSE or COUNTKILL.
    if(thing.type==MT_MISC71&&thing.sprite==SPR_POL5&&thing.health==0&&organicNative(thing)) {
        if(thing.z<=thing.floorz+FRACUNIT&&P_HazardDissolutionEnabled()&&
           P_HazardSectorInfo(thing.subsector->sector).kind!=HAZARD_NONE) {
            P_RemoveMobj(&thing);
            return true;
        }
        return false;
    }
    if(thing.health>=stockHealth||thing.health<=0)return false;
    State *state=stateFor(&thing);
    if(!state||doom_reactive_decor::profile(state->family).material!=Material::Organic)return false;
    const auto spec=doom_reactive_decor::profile(state->family);
    if(state->stage==Stage::Destroyed) {
        if(emitted(thing.health,spec.integrity))return false;
        // Terminal placed flesh is finite. Destroying it never creates food.
        const bool soft=state->family==Family::GroundFlesh;
        const bool floorBody=ground(state->family);
        // Set completion before any native actor allocation, so the save record
        // cannot duplicate the meal on a later load.
        thing.health=encodedHealth(0,spec.integrity,true);
        const auto &gib=mobjinfo[MT_MISC71];
        const bool stockGib=gib.spawnstate==S_GIBS&&gib.spawnhealth==stockHealth&&gib.flags==0&&
            ::states[S_GIBS].sprite==SPR_POL5&&::states[S_GIBS].frame==0&&::states[S_GIBS].tics==-1&&
            ::states[S_GIBS].nextstate==S_NULL&&::states[S_GIBS].action.acp1==nullptr;
        mobj_t preview{};
        preview.type=MT_MISC71;preview.info=&mobjinfo[MT_MISC71];
        preview.state=&::states[S_GIBS];preview.sprite=SPR_POL5;preview.frame=0;
        if(!soft&&stockGib&&activeRemains<maxActiveRemains&&otherStockFrames(preview,Family::GroundFlesh)) {
            const float z=std::clamp(units(thing.z)+units(thing.height)*.5f,
                units(thing.floorz),std::max(units(thing.floorz),units(thing.ceilingz)-units(gib.height)));
            mobj_t *pile=P_SpawnMobj(thing.x,thing.y,fixed_t(z*FRACUNIT),MT_MISC71);
            pile->health=0;
            ++activeRemains;
        }
        if(floorBody) {
            P_RemoveMobj(&thing);
            return true;
        }
        return false;
    }
    if(!settings.reactiveDecorations||!settings.destructibleOrganicDecorations||!settings.organicImpactBlood||
       !settings.bloodSpray||!bloodOn()||!dripBudget||leveltime-state->lastImpactTic>3*TICRATE||
       leveltime-state->lastDripTic<TICRATE/4)return false;
    const int frame=thing.frame&FF_FRAMEMASK;
    auto *checked=stockFrame(thing,state->family,frame);
    if(!checked)return false;
    const auto &image=cpuArtwork(*checked);
    const auto *art=validatedDecorationArt(thing,checked->lump,frame);
    float across=0,down=image.height*.75f;
    if(art) {
        const float top=decorationSpriteTop(thing,image);
        float pivotDown=std::max(0.f,top-units(thing.ceilingz));
        const bool flip=sprites[thing.sprite].spriteframes[frame].flip[0]!=0;
        const float pivot=decorationPivot(*art,image,flip);
        across=pivot;
        const float ambient=horrorDecorEnabled()?decorationRoll(thing,*art,0,rx,ry,top,units(thing.ceilingz),pivotDown):0;
        const float roll=std::clamp(ambient+reactiveDecorationRoll(thing,0),-rollLimit,rollLimit);
        doom_decor::SpriteRoll{pivot,pivotDown,std::sin(roll),std::cos(roll)}.apply(across,down);
    }
    state->lastDripTic=leveltime;
    --dripBudget;
    decorationBloodDrop(thing,units(thing.x)+rx*across,units(thing.y)+ry*across,
        decorationSpriteTop(thing,image)-down,hash32(uint32_t(state->identity)^uint32_t(leveltime)),true);
    return false;
}

void beginReactiveDecorationTic()
{
    // Rebuild count once after a level/save reset. Creation and removal maintain
    // it incrementally, independent of camera or cosmetic gore settings.
    if(!sessionAllowed()||remainsLevel==r_levelserial)return;
    remainsLevel=r_levelserial;
    activeRemains=0;
    for(int i=0;i<numsectors;++i)for(const mobj_t *thing=sectors[i].thinglist;thing;thing=thing->snext)
        if(thing->type==MT_MISC71&&thing->sprite==SPR_POL5&&thing->health==0)++activeRemains;
}

void bindReactiveLamp(const mobj_t &thing,size_t source)
{
    const Family family=reactiveFamily(thing);
    if(Game_WadKind()!=DOOM_WAD_DOOM||doom_reactive_decor::profile(family).material!=Material::Electrical||
       !otherStockFrames(thing,family))return;
    lampBindings.emplace(&thing,source);
    if(reactiveLampDestroyed(thing))pendingLampRemovals.insert(source);
}

void resetReactiveLampBindings()
{
    lampBindings.clear();
    pendingLampRemovals.clear();
    lampBakeModified=false;
}

void queueReactiveLampRemoval(const mobj_t *thing)
{
    const auto binding=lampBindings.find(thing);
    if(binding!=lampBindings.end())pendingLampRemovals.insert(binding->second);
}

bool reactiveLampRemovalPending() {return !pendingLampRemovals.empty();}
bool reactiveLampBakeModified() {return lampBakeModified;}

void applyReactiveLampRemovals(std::vector<BakeLight> &gone,std::vector<BakeLight> &kept)
{
    for(size_t index:pendingLampRemovals) {
        if(index>=bakeSources.size()||bakeSources[index].strength<=0)continue;
        BakeLight &source=bakeSources[index];
        gone.push_back(source);
        source.strength=0;
        kept.push_back(source);
        lampBakeModified=true;
    }
    pendingLampRemovals.clear();
}

void reactiveDecorationForget(const mobj_t *thing)
{
    if(thing&&remainsLevel==r_levelserial&&thing->type==MT_MISC71&&thing->sprite==SPR_POL5&&
       thing->health==0&&activeRemains>0)--activeRemains;
    statesByActor.erase(thing);
    lampBindings.erase(thing);
}

void resetReactiveDecorations()
{
    statesByActor.clear();
    variants.clear();groundArt.clear();
    for(auto &family:checkedArt)for(auto &frame:family)frame={};
    resetReactiveLampBindings();
    nextIdentity=0;
    destructionTic=-1;
    destructionEffects=0;
    impactTic=-1;impactEffects=0;activeRemains=0;remainsLevel=~0u;
}

} // namespace doom3d
