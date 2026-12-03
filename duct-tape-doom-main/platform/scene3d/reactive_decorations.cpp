#include "internal.h"
#include "../decoration_ambience_rules.h"
#include "../reactive_decoration_rules.h"
#include "../wad_probe.h"
#include <iterator>

extern "C" {
#include "../../linuxdoom-1.10/p_local.h"
}

namespace doom3d {
namespace {

using namespace doom_reactive_decor;
constexpr size_t maxStates=512, maxHits=8, maxVariants=24;
constexpr int maxDestructionEffects=8;

struct State {
    Family family;
    Stage stage=Stage::Damaged;
    int integrity, lastImpactTic=0;
    uint64_t identity;
};
std::unordered_map<const mobj_t *,State> statesByActor;
uint64_t nextIdentity=0;
int destructionTic=-1, destructionEffects=0;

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
    {4,21,60,10,57,{0xe024b115,0xc118fee2,0xe628e9c1,0xc279ae19}}
};

struct Artwork {
    int lump=-1;
    bool valid=false;
    // CPU-only fallback for a native frame that the renderer has yet to use.
    Image decoded{};
};
Artwork checkedArt[std::size(familyArt)][4];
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

const State *stateFor(const mobj_t *thing)
{
    if(statesByActor.empty())return nullptr;
    const auto found=statesByActor.find(thing);
    return found==statesByActor.end()?nullptr:&found->second;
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
    if(lump<0)return nullptr;
    const auto index=static_cast<size_t>(family);
    const FamilyArt &art=familyArt[index];
    auto &check=checkedArt[index][frame];
    if(check.lump!=lump) {
        check={};
        check.lump=lump;
        if(doom_reactive_decor::profile(family).material==Material::Organic) {
            check.valid=validatedDecorationArt(thing,lump,frame)!=nullptr;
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
    const int frames=familyArt[static_cast<size_t>(family)].frames;
    for(int frame=0;frame<frames;++frame) {
        if(frame!=current&&(!stockFrame(thing,family,frame)||voxelSpriteAvailable(thing.sprite,frame)))
            return false;
    }
    return frames>0;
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
bool impactRegion(Family family,int x,int y)
{
    switch(family) {
    case Family::HangingTwitch: return y>=14;
    case Family::HangingRemains: return y>=18;
    case Family::ImpaledBody: return y>=11&&y<54;
    case Family::FloorLamp: return x>=6&&x<=16&&y>=3&&y<=6;
    case Family::TallTechLamp:
        if(y==5)return x>=6&&x<=16;
        return y>=6&&y<=16&&((x>=1&&x<=2)||(x>=5&&x<=17)||(x>=20&&x<=21));
    case Family::ShortTechLamp:
        return y>=1&&y<=12&&((x>=4&&x<=8)||(x>=11&&x<=16));
    default: return false;
    }
}

bool retainedHangingPixel(Family family,int x,int y)
{
    // Frame A. Source coverage still decides the exact contour.
    if(family==Family::HangingTwitch)
        return (x>=9&&x<=11&&y<=15)||(y>=14&&y<=23&&x>=9+(y>=22)&&x<=17-(y>=19?2:0));
    return (x>=6&&x<=8&&y<=19)||(y>=18&&y<=26&&x>=5&&x<=10+(y<21));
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

Hit spriteHit(const mobj_t &thing,const Shot &shot)
{
    if((thing.flags&MF_SHOOTABLE)||!thing.subsector||!thing.subsector->sector)return {};
    const Family family=reactiveFamily(thing);
    if(!categoryEnabled(doom_reactive_decor::profile(family).material)||reactiveDecorationDestroyed(&thing))return {};

    // The same camera-facing plane as geometry.cpp, using the shooter's
    // simulation yaw so pellet spread does not rotate the target artwork.
    const double ox=units(thing.x)-shot.x, oy=units(thing.y)-shot.y;
    const double facing=shot.dx*shot.nx+shot.dy*shot.ny;
    if(facing<=0)return {};
    const double frac=(ox*shot.nx+oy*shot.ny)/facing;
    if(frac<0||frac>=shot.end)return {};
    float across=float((shot.dx*frac-ox)*shot.rx+(shot.dy*frac-oy)*shot.ry);
    if(std::abs(across)>32)return {}; // All approved art including roll fits.
    const int frame=thing.frame&FF_FRAMEMASK;
    const int frames=familyArt[static_cast<size_t>(family)].frames;
    if(frame>=frames)return {};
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
        const float roll=std::clamp(sway+reaction,-.05236f,.05236f);
        const float pivot=decorationPivot(*art,image,flip);
        doom_decor::SpriteRoll{pivot,pivotDown,-std::sin(roll),std::cos(roll)}.apply(across,down);
    }
    across+=image.left;
    int x=int(std::floor(across)),y=int(std::floor(down));
    if(flip)x=image.width-1-x;
    if(x<0||x>=image.width||y<0||y>=image.height||
       !image.pixels[2*(size_t(y)*image.width+x)+1]||!impactRegion(family,x,y))return {};
    if(!otherStockFrames(thing,family,frame))return {};
    return {&thing,family,float(frac),float(shot.x+shot.dx*frac),float(shot.y+shot.dy*frac),z};
}

void damageDecoration(const Hit &hit,int damage,const Shot &shot)
{
    const auto spec=doom_reactive_decor::profile(hit.family);
    if(statesByActor.size()>=maxStates&&!statesByActor.count(hit.thing))return;
    if(statesByActor.empty())statesByActor.reserve(32);
    auto [at,inserted]=statesByActor.try_emplace(hit.thing,State{hit.family,Stage::Damaged,spec.integrity,leveltime,nextIdentity+1});
    if(inserted)++nextIdentity;
    State &state=at->second;
    if(state.family!=hit.family||state.stage==Stage::Destroyed)return;
    state.integrity=std::max(0,state.integrity-damage);
    state.lastImpactTic=leveltime;
    if(state.integrity>0)return;

    state.stage=Stage::Destroyed;
    const uint32_t seed=hash32(uint32_t(state.identity)^hash32(r_levelserial));
    if(spec.material==Material::Electrical)queueReactiveLampRemoval(hit.thing);
    if(destructionTic!=leveltime) {
        destructionTic=leveltime;
        destructionEffects=0;
    }
    if(destructionEffects>=maxDestructionEffects)return;
    ++destructionEffects;
    const double length=std::hypot(shot.dx,shot.dy);
    const float dx=float(shot.dx/length),dy=float(shot.dy/length);
    if(spec.material==Material::Electrical) {
        const float normal[3]={-dx,-dy,0};
        const int frame=hit.thing->frame&FF_FRAMEMASK;
        if(auto *art=stockFrame(*hit.thing,hit.family,frame))
            reactiveLampFailure(decorationSource(*hit.thing,&cpuArtwork(*art)),normal,spec.sparks);
    } else {
        emitReactiveDecorationFragments(hit.x,hit.y,hit.z,dx,dy,spec.fragments,seed);
    }
}

} // namespace

void reactiveDecorationShot(const mobj_t *shooter,fixed_t x,fixed_t y,fixed_t z,
    fixed_t dx,fixed_t dy,fixed_t dz,fixed_t endfrac,int damage)
{
    if(!settings.accelerated||!settings.reactiveDecorations||gamestate!=GS_LEVEL||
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
                    const Hit hit=spriteHit(*thing,shot);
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
       !categoryEnabled(Material::Electrical)||gamestate!=GS_LEVEL||netgame||demoplayback||
       demorecording||Game_WadKind()!=DOOM_WAD_DOOM||(thing->flags&MF_SHOOTABLE)||
       !thing->subsector||!thing->subsector->sector||reactiveDecorationDestroyed(thing))return;
    const Family family=reactiveFamily(*thing);
    if(doom_reactive_decor::profile(family).material!=Material::Electrical)return;
    const int frame=thing->frame&FF_FRAMEMASK;
    if(frame>=familyArt[static_cast<size_t>(family)].frames||
       !stockFrame(*thing,family,frame)||voxelSpriteAvailable(thing->sprite,frame)||
       !otherStockFrames(*thing,family,frame))return;
    double dx=units(thing->x)-units(spot->x),dy=units(thing->y)-units(spot->y);
    if(dx==0&&dy==0)dx=1; // A coincident blast still has a valid effect direction.
    const Shot shot={units(spot->x),units(spot->y),units(spot->z),dx,dy,0,0,0,0,0,1};
    const Hit hit={thing,family,0,units(thing->x),units(thing->y),units(thing->z)};
    damageDecoration(hit,damage,shot);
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
    if(!state||state->stage!=Stage::Damaged||!doom_reactive_decor::profile(state->family).hanging)return 0;
    const float age=std::max(0.f,(leveltime-state->lastImpactTic+fraction)/TICRATE);
    return .025f*std::sin(age*19.f)*std::exp(-age*8.f);
}

Image *reactiveDecorationImage(const mobj_t &thing,int lump,int &key)
{
    const auto *state=stateFor(&thing);
    if(!state||reactiveFamily(thing)!=state->family)return nullptr;
    const bool destroyed=state->stage==Stage::Destroyed;
    const int frame=destroyed?0:thing.frame&FF_FRAMEMASK;
    if(frame>=familyArt[static_cast<size_t>(state->family)].frames||
        frameLump(thing,frame)!=lump||!stockFrame(thing,state->family,frame))return nullptr;
    const bool electrical=doom_reactive_decor::profile(state->family).material==Material::Electrical;
    const bool removeCoverage=destroyed&&!electrical&&doom_reactive_decor::profile(state->family).hanging&&!(thing.flags&MF_SOLID);
    const std::array<int,3> id={lump,int(state->stage),int(removeCoverage)};
    const auto found=variants.find(id);
    if(found!=variants.end()) {key=found->second;return &images.at(key);}
    if(variants.size()>=maxVariants)return nullptr;
    const Image &source=lumpImage(lump,false);
    auto pixels=source.pixels;
    const auto *palette=static_cast<const byte *>(W_CacheLumpName((char*)"PLAYPAL",PU_CACHE));
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x) {
        const size_t at=2*(size_t(y)*source.width+x);
        if(!pixels[at+1])continue;
        if(removeCoverage&&!retainedHangingPixel(state->family,x,y)) {
            pixels[at+1]=0;
            continue;
        }
        if(!impactRegion(state->family,x,y))continue;
        const auto *rgb=palette+3*pixels[at];
        const float mark=hash32(unsigned(x+y*source.width))%11<3?.74f:1.f;
        if(electrical) {
            const float value=(.299f*rgb[0]+.587f*rgb[1]+.114f*rgb[2])*mark/255.f;
            const float scale=destroyed?1.f:2.f;
            pixels[at]=paletteIndex({value*.26f*scale,value*.28f*scale,value*.29f*scale},palette);
        } else {
            const float scale=(destroyed?.50f:.82f)*mark/255.f;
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
    statesByActor.erase(thing);
    lampBindings.erase(thing);
}

void resetReactiveDecorations()
{
    statesByActor.clear();
    variants.clear();
    for(auto &family:checkedArt)for(auto &frame:family)frame={};
    resetReactiveLampBindings();
    nextIdentity=0;
    destructionTic=-1;
    destructionEffects=0;
}

} // namespace doom3d
