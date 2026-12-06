/* Blood splats on floors, walls and ceilings from hits, and pools under corpses. */
#include "internal.h"
#include "rain_rules.h"
#include "blood_contamination.generated.h"
#include "../liquid_runoff.h"
#include "footprint_rules.h"
#include "../material_light_coverage.h"
#include "../../../map_world.h"
extern "C" {
#include "p_solid.h"
#include "p_digwall.h"
}

extern const lab::MapWorld *SV_MapWorld();

namespace doom3d {
extern "C" int P_IsSawLineAttack(void);
// Blood: decals drawn in the world pass and lit like the surface under them.
// Their artwork is generated per WAD from the BLUD sprite's own palette
// indices, ordered dark to bright by how often each is used: one pool shape,
// four splat shapes, three specks, a drip run and a smear.
int bloodSourceTint=0;
static const mobj_t *bloodSourceActor=nullptr;
static CorpseLifetime sourceLifetime=0;
BloodSourceScope::BloodSourceScope(int tint,CorpseLifetime lifetime)
    :previousTint(bloodSourceTint),previousActor(bloodSourceActor),previousLifetime(sourceLifetime) {
    bloodSourceTint=tint;
    bloodSourceActor=nullptr;
    sourceLifetime=lifetime;
}
BloodSourceScope::BloodSourceScope(const mobj_t *thing):BloodSourceScope(thing,monsterBloodTint(thing)) {}
BloodSourceScope::BloodSourceScope(const mobj_t *thing,int tint):BloodSourceScope(tint) {
    bloodSourceActor=thing;
}
BloodSourceScope::~BloodSourceScope() {
    bloodSourceTint=previousTint;
    bloodSourceActor=previousActor;
    sourceLifetime=previousLifetime;
}
CorpseLifetime bloodSourceLifetime() {
    if(bloodSourceActor) {
        sourceLifetime=ensureBloodLifetime(bloodSourceActor);
        bloodSourceActor=nullptr;
    }
    return sourceLifetime;
}

int monsterBloodTint(const mobj_t *thing) {
    if(!thing)return 0;
    if(settings.ghoulPitchBlood&&P_AbyssalId(thing)==ABYSSAL_GHOUL)return LIQUID_TINT_PITCH;
    return thing->type==MT_HEAD?1:(thing->type==MT_BRUISER||thing->type==MT_KNIGHT)?2:0;
}
byte bloodTintIndex(byte index,int tint) {
    if(!tint)return index;
    const byte *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    static std::array<std::array<byte,256>,5> tables;
    static std::array<byte,768> previous{};
    static bool ready=false;
    if(!ready||!std::equal(previous.begin(),previous.end(),pal)){
        std::copy_n(pal,768,previous.begin());ready=true;
        for(int kind=0;kind<5;++kind)for(int i=0;i<256;++i){
            float intensity=std::max({pal[i*3],pal[i*3+1],pal[i*3+2]});
            std::array<float,3> color=kind==0?std::array<float,3>{.1f,.1f,1.f}:kind==1?std::array<float,3>{.16f,1.f,.29f}:kind==2?std::array<float,3>{.62f,1.f,.10f}:kind==3?std::array<float,3>{.21f,.17f,.22f}:std::array<float,3>{.74f,.025f,.105f};
            float best=1e9f;int match=0;
            for(int j=0;j<256;++j){float d=0;for(int k=0;k<3;++k){float delta=pal[j*3+k]-intensity*color[k];d+=delta*delta;}if(d<best){best=d;match=j;}}
            tables[kind][i]=byte(match);
        }
    }
    return tables[std::clamp(tint,1,5)-1][index];
}
constexpr int bloodKeyBase=-0x40000000; // Image keys clear of walls and lumps.
constexpr int bloodPool=0,bloodSplats=4,bloodSpeckFirst=1+bloodSplats,bloodSpecks=3,bloodDrip=bloodSpeckFirst+bloodSpecks,bloodSmear=bloodDrip+1;
constexpr int bloodFootHeavy=10,bloodFootMedium=11,bloodFootFaint=12;
static std::vector<byte> bloodShades;static bool bloodShadesLoaded=false;
const std::vector<byte> &bloodPalette() {
    if(bloodShadesLoaded)return bloodShades;
    bloodShadesLoaded=true;
    int sprite=Game_Sprite(GAME_SPRITE_BLOOD);
    if(sprite<0||sprite>=numsprites)return bloodShades;
    const int paletteLump=W_CheckNumForName("PLAYPAL");
    if(paletteLump<0||W_LumpLength(paletteLump)<768)return bloodShades;
    const auto *palette=(const byte*)W_CacheLumpNum(paletteLump,PU_CACHE);
    std::vector<std::pair<float,byte>> pixels;
    const auto &blood=sprites[sprite];
    for(int frame=0;frame<blood.numframes;++frame) {
        const Image &image=lumpImage(firstspritelump+blood.spriteframes[frame].lump[0],false);
        for(size_t i=0;i+1<image.pixels.size();i+=2) if(image.pixels[i+1]) {
            const byte *rgb=palette+image.pixels[i]*3;
            pixels.push_back({0.299f*rgb[0]+0.587f*rgb[1]+0.114f*rgb[2],image.pixels[i]});
        }
    }
    std::sort(pixels.begin(),pixels.end());
    for(const auto &pixel:pixels)bloodShades.push_back(pixel.second);
    return bloodShades;
}
bool bloodOn() {return settings.blood&&gamestate==GS_LEVEL&&!floors.empty()&&!bloodPalette().empty();}
bool acidLiquidOn() {return settings.accelerated&&settings.corrosiveBarrels&&settings.acidSplatters&&P_AcidEnabled()&&gamestate==GS_LEVEL&&!floors.empty()&&!bloodPalette().empty();}
static byte bloodIndex(float shade) {
    const auto &shades=bloodPalette();
    return shades[std::clamp((int)std::lround(std::clamp(shade,0.0f,1.0f)*(shades.size()-1)),0,(int)shades.size()-1)];
}
// Match the existing blood decals: normal monsters use the WAD's blood
// shades, Cacodemons use blue blood, and Baron/Hell Knight use green.
// The progressive skin-damage painter needs a palette INDEX, not RGB.
byte monsterSkinBloodIndex(int type,float shade) {
    if(bloodPalette().empty())return 0;
    const int tint=type==MT_HEAD?1:(type==MT_BRUISER||type==MT_KNIGHT)?2:0;
    return bloodTintIndex(bloodIndex(shade),tint);
}
static std::array<float,3> bloodColorForTint(float shade,int tint) {
    if(bloodPalette().empty())return {0.5f,0,0};
    const byte *rgb=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE)+bloodTintIndex(bloodIndex(shade),tint)*3;
    return {rgb[0]/255.0f,rgb[1]/255.0f,rgb[2]/255.0f};
}
std::array<float,3> bloodColor(float shade) {return bloodColorForTint(shade,bloodSourceTint);}
Image &bloodSpriteImage(int lump,int tint,int &key) {
    const int tag=std::clamp(tint,0,3);
    tint=tag==3?(settings.ghoulPitchBlood?LIQUID_TINT_PITCH:0):tag;
    key=-1-lump;
    if(!tint)return lumpImage(lump,false);
    key=-15000000-lump*3-tag;
    auto found=images.find(key);if(found!=images.end())return found->second;
    const auto &source=lumpImage(lump,false);auto pixels=source.pixels;
    for(size_t i=0;i<pixels.size();i+=2)pixels[i]=bloodTintIndex(pixels[i],tint);
    return images.emplace(key,upload(source.width,source.height,pixels.data(),source.left,source.top)).first->second;
}
template<class PutPixel>
static void paintFootprintMask(int depletion,PutPixel put) {
    // Toe at the top, heel at the bottom. The asymmetric tread is mirrored by geometry.
    constexpr int width=16,height=32;
    const uint32_t seed=hash32(bloodFootHeavy*7919u+17u);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x) {
        float px=(x+0.5f-8.f)/7.f,py=(y+0.5f)/32.f;
        float toe=std::pow(px,2.f)+std::pow((py-.23f)/.22f,2.f);
        float heel=std::pow((px+.08f)/.72f,2.f)+std::pow((py-.82f)/.16f,2.f);
        bool sole=toe<1.f||(py>.31f&&py<.63f&&px>-.72f&&px<.48f-(py-.31f)*.35f)||heel<1.f;
        if(!sole)continue;
        float noise=hashUnit(x,y,seed^0x41a7u);
        bool tread=(y>=8&&y<=19&&y%5==0&&x>3)||(y>=23&&y%4==0&&x<11);
        float threshold=depletion==0?.08f:depletion==1?.33f:.64f;
        if(noise<threshold||(tread&&noise<.75f))continue;
        put(x,y,.18f+.30f*hashUnit(x,y,seed^0xc317u));
    }
}
// All decal batches keep their existing keys. Invalidate only splat images
// on a setting transition, before preparing the next frame. Pools/acid stay cached.
void refreshBloodArtwork() {
    static bool enhanced=settings.bloodBcont!=0;
    bool requested=settings.bloodBcont!=0;
    if(enhanced==requested)return;
    enhanced=requested;
    for(int tint:{0,1,2,int(LIQUID_TINT_PITCH),int(LIQUID_TINT_CORRUPTED)})for(int i=1;i<=bloodSplats;++i)
        images.erase(bloodKeyBase+i+32*tint);
}
static Image &bloodImage(int variant) {
    int key=bloodKeyBase+variant;
    auto found=images.find(key);if(found!=images.end())return found->second;
    int tint=variant/32;variant%=32;
    bool footprint=variant>=bloodFootHeavy&&variant<=bloodFootFaint;
    uint32_t seed=hash32((footprint?bloodFootHeavy:variant)*7919u+17u);
    int width=footprint?16:variant==bloodPool?64:variant==bloodDrip?3:variant==bloodSmear?32:variant>=bloodSpeckFirst?8:32;
    int height=footprint?32:variant==bloodDrip?40:variant==bloodSmear?16:width;
    std::vector<byte> pixels((size_t)width*height*2,0);
    auto put=[&](int x,int y,float shade) {
        if(x<0||y<0||x>=width||y>=height)return;
        size_t i=((size_t)y*width+x)*2;
        pixels[i]=bloodTintIndex(bloodIndex(shade),tint);pixels[i+1]=255;
    };
    if(settings.bloodBcont&&tint!=LIQUID_TINT_ACID&&variant>=1&&variant<=bloodSplats) {
        // Same 32x32 physical footprint and palette-index upload as Classic.
        const uint8_t *mask=doom_bcont::worldMasks[variant-1];
        for(int y=0;y<32;++y)for(int x=0;x<32;++x) {
            const int coverage=mask[y*32+x];
            if(coverage)put(x,y,.16f+.55f*std::pow(coverage/255.f,.7f));
        }
    } else if(variant==bloodDrip) {
        // A run one texel wide down to a bead three wide: drawn from the
        // bottom up as it grows, so the bead leads.
        for(int y=0;y<height-4;++y)put(1,y,0.22f+0.12f*valueNoise(0,(float)y,3,seed));
        for(int y=height-4;y<height;++y)for(int x=0;x<3;++x)
            if(x==1||(y>height-4&&y<height-1))put(x,y,x==1&&y==height-3?0.6f:0.4f);
    } else if(variant==bloodSmear) {
        // Dragged blood: thick where the body was, thinning to streaks
        // along the drag, broken where the streaks run dry.
        float middle=height*0.5f;
        for(int y=0;y<height;++y)for(int x=0;x<width;++x) {
            float along=(x+0.5f)/width,reach=middle*(0.95f-0.6f*along)*(0.85f+0.3f*valueNoise((float)x,0,6,seed));
            float d=std::abs(y+0.5f-middle);
            if(d>=reach)continue;
            float streak=valueNoise((float)x*0.15f,(float)y,1.5f,seed^3u);
            if(streak<0.2f+0.55f*along*d/reach)continue;
            put(x,y,0.12f+0.35f*streak*(1-0.5f*along));
        }
    } else if(footprint) {
        paintFootprintMask(variant-bloodFootHeavy,put);
    } else if(variant>=bloodSpeckFirst) {
        // A drop's splat at one texel a unit: a blob and a stray texel or two.
        float center=width*0.5f,radius=1.6f+0.6f*(variant-bloodSpeckFirst)+0.4f*hashUnit(0,0,seed);
        for(int y=0;y<height;++y)for(int x=0;x<width;++x) {
            float d=std::hypot(x+0.5f-center,y+0.5f-center)+(hashUnit(x,y,seed)-0.5f)*0.9f;
            if(d<radius)put(x,y,0.3f+0.3f*(1-d/radius));
        }
        for(int n=int(hash32(seed)%3);n>0;--n) {
            float a=hashUnit(n,1,seed)*2*doomPi,r=radius+1+hashUnit(n,2,seed);
            put((int)(center+std::cos(a)*r),(int)(center+std::sin(a)*r),0.35f);
        }
    } else {
        bool pool=variant==bloodPool;
        int size=width;float center=size*0.5f;
        float phase[3];for(int i=0;i<3;++i)phase[i]=hashUnit(i,variant,seed)*2*doomPi;
        for(int y=0;y<size;++y)for(int x=0;x<size;++x) {
            float dx=x+0.5f-center,dy=y+0.5f-center,d=std::hypot(dx,dy),a=std::atan2(dy,dx);
            float edge=pool?size*0.40f*(0.82f+0.10f*std::sin(2*a+phase[0])+0.06f*std::sin(5*a+phase[1])+0.04f*std::sin(9*a+phase[2]))
                           :size*0.30f*(0.70f+0.22f*std::sin(3*a+phase[0])+0.12f*std::sin(7*a+phase[1]));
            edge+=(valueNoise((float)x,(float)y,4,seed)-0.5f)*size*0.08f;
            if(d>=edge)continue;
            float rim=1-d/edge;
            put(x,y,pool?0.12f+0.30f*valueNoise((float)x,(float)y,6,seed^1u)+0.12f*(1-rim)
                        :0.25f+0.45f*std::pow(rim,0.6f)+0.2f*(valueNoise((float)x,(float)y,3,seed^2u)-0.5f));
        }
        // Droplets thrown past the edge.
        int drops=pool?3:6+int(hash32(seed)%5);
        for(int n=0;n<drops;++n) {
            float a=hashUnit(n,1,seed)*2*doomPi,reach=size*(pool?0.42f:0.30f+0.17f*hashUnit(n,2,seed));
            float radius=pool?1.5f+hashUnit(n,3,seed)*1.5f:0.8f+hashUnit(n,3,seed)*1.4f,shade=0.35f+0.25f*hashUnit(n,4,seed);
            float px=center+std::cos(a)*reach,py=center+std::sin(a)*reach;
            for(int y=(int)(py-radius);y<=(int)(py+radius)+1;++y)for(int x=(int)(px-radius);x<=(int)(px+radius)+1;++x)
                if(std::hypot(x+0.5f-px,y+0.5f-py)<radius)put(x,y,pool?shade*0.6f:shade);
        }
    }
    return images.emplace(key,upload(width,height,pixels.data())).first->second;
}
// Bounded, reusable sprite composites preserve the original silhouette and pose.
static std::map<std::tuple<int,int,int>,int> acidSpriteCache;
static std::vector<int> acidSpriteKeys;
Image &acidCoatedImage(const mobj_t *actor,Image &source,int &key,float eyeX,float eyeY,bool flipped,
                     const Image *originalEyeArt) {
    float u,v;
    if(!acidCoatingPosition(actor,eyeX,eyeY,u,v)||source.pixels.empty())return source;
    if(flipped)u=1.f-u;
    int qu=std::clamp(int(u*8),0,7),qv=std::clamp(int(v*8),0,7);
    auto lookup=std::make_tuple(key,qu,qv);
    auto found=acidSpriteCache.find(lookup);
    if(found!=acidSpriteCache.end()) {auto image=images.find(found->second);if(image!=images.end()){key=found->second;return image->second;}acidSpriteCache.erase(found);}
    if(acidSpriteCache.size()>=512)return source;
    auto pixels=source.pixels;
    const Image &mask=bloodImage(1+32*LIQUID_TINT_ACID);
    int width=std::max(8,source.width/3),height=std::max(8,source.height/4);
    int cx=(2*qu+1)*source.width/16,cy=(2*qv+1)*source.height/16;
    for(int y=std::max(0,cy-height/2);y<std::min(source.height,cy+(height+1)/2);++y)
        for(int x=std::max(0,cx-width/2);x<std::min(source.width,cx+(width+1)/2);++x) {
            size_t target=((size_t)y*source.width+x)*2;
            // Leave the temporary eyelid legible under a facial splash.
            if (originalEyeArt && source.eyeDamageMask[target/2]) continue;
            int mx=std::clamp((x-(cx-width/2))*mask.width/width,0,mask.width-1);
            int my=std::clamp((y-(cy-height/2))*mask.height/height,0,mask.height-1);
            size_t sample=((size_t)my*mask.width+mx)*2;
            if(pixels[target+1]&&mask.pixels[sample+1])pixels[target]=mask.pixels[sample];
        }
    const int newKey=allocateGeneratedImageKey();
    auto normals=spriteNormals(source.width,source.height,originalEyeArt ? originalEyeArt->pixels.data() : pixels.data());
    Image derived=upload(source.width,source.height,pixels.data(),source.left,source.top,nullptr,normals.data());
    images.emplace(newKey,std::move(derived));acidSpriteCache.emplace(lookup,newKey);acidSpriteKeys.push_back(newKey);key=newKey;
    return images.at(newKey);
}

static int variantOf(int kind,const uint32_t *seed=nullptr) {
    int pick=seed?int(hash32(*seed)&3u):int(randomRange(0,4));
    return kind==BLOOD_SPECK?bloodSpeckFirst+pick%bloodSpecks:kind==BLOOD_SMEAR?bloodSmear:1+pick%bloodSplats;
}
struct BloodFloor { float x,y,born,size,angle,stretch;int sector,variant;bool flip,ceiling;bool decoration=false;uint64_t markId=0;CorpseLifetime lifetime=0; float rainExposure=0; };
static uint64_t nextBloodMarkId;
struct BloodWall { int line,side,section;float along,dz,born,size,stretch;int variant;bool flip;int drips;float dripU[2],dripLength[2]; int texture=0; fixed_t offset=0; bool thickDeposit=false;CorpseLifetime lifetime=0; float rainExposure=0; };
struct BloodPool { float x,y,born,size,angle;int sector,tint;const mobj_t *owner=nullptr;CorpseLifetime lifetime=0; float rainExposure=0; };
static std::vector<BloodFloor> environmentFloors;
static std::vector<BloodWall> environmentWalls;
static std::vector<BloodFloor> bloodFloors;static std::vector<BloodWall> bloodWalls;static std::vector<BloodPool> bloodPools;
static std::vector<BloodFloor> acidFloors;
static std::vector<BloodWall> acidWalls;
void clearAcidMarks() {
    acidFloors.clear();acidWalls.clear();
    for(int key:acidSpriteKeys)images.erase(key);
    acidSpriteKeys.clear();acidSpriteCache.clear();
}
static std::vector<BloodWall> severeWallMarks;
static std::vector<BloodPool> severePools;
struct PooledCorpse { CorpseLifetime lifetime=0;bool seen=false,dry=false; };
static std::unordered_map<const mobj_t*,PooledCorpse> pooledCorpses;
static unsigned bloodLevelSerial;
using footprint::Contact;
using footprint::Material;
using footprint::Origin;
constexpr float footprintLength=17.f,bootOffset=4.5f,poolFreshSeconds=8.f;
struct Footprint {
    float x,y,born,angle;
    int sector,flat,stage;
    Contact source;
    float lifetime;
    bool flip;
    fixed_t supportHeight;
    uint64_t supportRevision;
    float rainExposure=0;
};
static footprint::Tracker footsteps;
static std::vector<Footprint> footprints;

void resetFootprints() {
    footsteps={};
    footprints.clear();
}
static bool environmentalEnabled() {
    return settings.accelerated&&settings.environmentalFootprints&&Game_HasEffect(GAME_EFFECT_ENVIRONMENTAL_FOOTPRINTS);
}
static bool materialEnabled(Material material) {
    switch(material) {
    case Material::Water: return settings.footprintWater!=0;
    case Material::Blood: return settings.footprintBlood!=0;
    case Material::Mud: return settings.footprintMud!=0;
    default: return false;
    }
}
void applyFootprintSettings() {
    const bool enabled=environmentalEnabled();
    auto disabled=[enabled](Contact c){return c.origin==Origin::Flat&&(!enabled||!materialEnabled(c.material));};
    if(disabled(footsteps.trail.carry))footsteps.trail={};
    footprints.erase(std::remove_if(footprints.begin(),footprints.end(),
        [&](const Footprint &p){return disabled(p.source);}),footprints.end());
}
namespace {
// A critical injury is a compact impact, not a pressurized fountain.
// Five bounded effects can coexist, each with just six tiny ballistic drops.
constexpr size_t severeBurstLimit=5;
constexpr float severeLifetime=.55f,fallGravity=650.f,criticalImpactTime=.22f;
constexpr int severeFragments=20,regularSevereFragments=6,mancubusSevereFragments=20;
struct SevereFragment {
    float x=0,y=0,z=0,vx=0,vy=0,vz=0;
    float release=0,end=0,size=0;
    int sector=-1;
    WallHit wall{}; // A true wall impact can leave one small decal.
    bool deposited=false;
    std::array<float,3> position(float t) const {
        return {x+vx*t,y+vy*t,z+vz*t-fallGravity*t*t};
    }
};
struct SevereBurst {
    wp_severe_burst_t event{};
    float born=-1,heading=0;
    uint32_t seed=0;
    int fragments=0,wallMarks=0;
    float lifetime=severeLifetime;
    std::array<SevereFragment,severeFragments> fallout{};
};
std::array<SevereBurst,severeBurstLimit> severeBursts{};
unsigned severeLevel=~0u;
const sector_t *severeSectorAt(float x,float y) {
    return R_PointInSubsector(fixed_t(x*FRACUNIT),fixed_t(y*FRACUNIT))->sector;
}
void planSevereFall(SevereFragment &drop,float lifetime) {
	drop.end=lifetime-drop.release;
    const auto finish=drop.position(drop.end);
    const float distance=std::hypot(finish[0]-drop.x,finish[1]-drop.y);
    // Trace the ballistic arc in short chords. A blocked fragment cannot
    // leave a pool in another room, or cross a solid-map obstruction.
    const int steps=std::max(1,int(std::ceil(distance/24.f)));
    for(int n=0;n<steps;++n) {
        const float previous=drop.end*n/steps,next=drop.end*(n+1)/steps;
        const auto a=drop.position(previous),b=drop.position(next);
        const float dx=b[0]-a[0],dy=b[1]-a[1],dz=b[2]-a[2];
        const float reach=std::hypot(dx,dy);
        WallHit hit;
        float wallStop=1.f;
        if(reach>.01f&&firstSolidWall(a[0],a[1],a[2],dx/reach,dy/reach,dz/reach,reach,hit))
            wallStop=std::clamp(hit.t/reach,0.f,1.f);
        const float solidStop=SV_Active()?SV_TraceTagged(SVRay_Blood,a[0],a[1],a[2],dx,dy,dz,nullptr,nullptr):1.f;
        const float stop=std::min(wallStop,solidStop);
        const auto *sector=severeSectorAt(b[0],b[1]);
        const float floor=floorZ(sector);
        if(b[2]<=floor&&a[2]>floor) {
            const float contact=(a[2]-floor)/(a[2]-b[2]);
            if(contact<stop||stop==1.f) {
                drop.end=previous+(next-previous)*contact;
                const auto p=drop.position(drop.end);
                const auto *landing=severeSectorAt(p[0],p[1]);
                if(std::abs(p[2]-floorZ(landing))<=2.f)drop.sector=int(landing-sectors);
                return;
            }
        }
        if(stop<1.f||b[2]<=floor|| (sector->ceilingpic!=skyflatnum&&b[2]>=ceilZ(sector))) {
            drop.end=previous+(next-previous)*stop;
            if(stop<1.f&&hit.line>=0&&wallStop<=solidStop+.001f)
                drop.wall=hit;
            return;
        }
    }
}
void collectSevereFall(const SevereBurst &burst,const SevereFragment &drop) {
    if(drop.sector<0||drop.sector>=numsectors)return;
    const size_t sector=size_t(drop.sector);
    if(suppressHazardFloorBlood(drop.sector)||(sector<sectorMist.size()&&sectorMist[sector].liquid))return;
    const auto p=drop.position(drop.end);
    if(std::abs(p[2]-floorZ(&sectors[sector]))>3.f)return;
    for(auto &pool:severePools) {
        if(pool.sector!=drop.sector||pool.tint!=burst.event.tint||pool.lifetime!=burst.event.bloodLifetime||
           std::hypot(pool.x-p[0],pool.y-p[1])>14.f)continue;
        pool.size=std::min(25.f,pool.size+2.5f);
        return;
    }
    constexpr size_t poolLimit=32;
    if(severePools.size()>=poolLimit)severePools.erase(severePools.begin());
    severePools.push_back({p[0],p[1],burst.born+drop.release+drop.end,
                           7.f+drop.size*2.f,burst.heading,drop.sector,burst.event.tint,nullptr,burst.event.bloodLifetime});
}
void markSevereWall(const SevereBurst &burst,const SevereFragment &drop,int index) {
    const auto &hit=drop.wall;
    if(hit.line<0||hit.line>=numlines)return;
    WallSpan span;
    if(!wallSpan(lines[hit.line],hit.side,hit.section,span)||span.texture<=0||span.texture==skytexture)return;
    const auto p=drop.position(drop.end);
    const float ex=span.b.x-span.a.x,ey=span.b.y-span.a.y,len=std::hypot(ex,ey);
    if(len<1||p[2]<span.bottom||p[2]>span.top)return;
    const float along=std::clamp(((p[0]-span.a.x)*ex+(p[1]-span.a.y)*ey)/len,0.f,len);
    constexpr size_t markLimit=32;
    if(severeWallMarks.size()>=markLimit)severeWallMarks.erase(severeWallMarks.begin());
    const uint32_t hash=hash32(burst.seed+uint32_t(index));
    const bool mancubus=burst.event.targetType==MT_FATSO;
    severeWallMarks.push_back({hit.line,hit.side,hit.section,along,p[2]-span.anchor,
        burst.born+drop.release+drop.end,mancubus?14.f+10.f*hashUnit(index,26,burst.seed):9.f+5.f*hashUnit(index,26,burst.seed),1.f,
        1+int(hash%bloodSplats)+32*burst.event.tint,(hash&4u)!=0,0,{},{}});
    severeWallMarks.back().lifetime=burst.event.bloodLifetime;
}
void finishSevereDrop(SevereBurst &burst,SevereFragment &drop,int index) {
    if(drop.deposited)return;
    if(drop.wall.line>=0) {
        const int wallMarkLimit=burst.event.targetType==MT_FATSO?5:1;
        if(burst.wallMarks<wallMarkLimit) {
            markSevereWall(burst,drop,index);
            ++burst.wallMarks;
        }
    } else collectSevereFall(burst,drop);
    drop.deposited=true;
}
bool severeBloodOn() {
    return settings.accelerated&&settings.severeBloodspill&&settings.bloodSpray&&
           levelSerial==r_levelserial&&totalkills<200&&bloodOn();
}
void expireSevereBlood(float now) {
    if(severeLevel!=r_levelserial||!severeBloodOn()) {
        severeLevel=r_levelserial;
        severeBursts={};
        severeWallMarks.clear();
        severePools.clear();
        return;
    }
    for(auto &burst:severeBursts) {
        if(burst.born<0)continue;
        if(now<burst.born)burst={};
        else if(now-burst.born>=burst.lifetime) {
            for(int i=0;i<burst.fragments;++i)
                finishSevereDrop(burst,burst.fallout[i],i);
            burst={};
        }
    }
}
}
void severeBloodBurst(const wp_severe_burst_t *event) {
    if(!severeBloodOn())return;
    const float now=leveltime/float(TICRATE);
    expireSevereBlood(now);
    auto slot=std::find_if(severeBursts.begin(),severeBursts.end(),
                           [](const SevereBurst &burst){return burst.born<0;});
    if(slot==severeBursts.end())return;
    const uint32_t seed=hash32(uint32_t(event->seed)^uint32_t(event->seed>>32));
    // Severe hits use deterministic cosmetic drops, never gameplay RNG.
    const bool mancubus=event->targetType==MT_FATSO;
    const int fragments=mancubus?mancubusSevereFragments:regularSevereFragments;
    const float lifetime=mancubus?.8f:severeLifetime;
    const float heading=std::atan2(-event->directionY,-event->directionX);
    *slot={*event,now,heading,seed,fragments,0,lifetime};
    const auto &origin=event->impact;
    for(int i=0;i<fragments;++i) {
        auto &drop=slot->fallout[i];
	 drop.release=.01f+(mancubus?.09f:.055f)*hashUnit(i,9,seed);
        drop.x=origin.x;drop.y=origin.y;drop.z=origin.z;
	 const float direction=mancubus?2*doomPi*hashUnit(i,11,seed):heading+(hashUnit(i,11,seed)-.5f)*1.65f;
	 const float speed=mancubus?75.f+105.f*hashUnit(i,12,seed):26.f+42.f*hashUnit(i,12,seed);
        drop.vx=std::cos(direction)*speed;
        drop.vy=std::sin(direction)*speed;
	 drop.vz=mancubus?45.f+120.f*hashUnit(i,13,seed):12.f+48.f*hashUnit(i,13,seed);
	 drop.size=mancubus?.9f+.8f*hashUnit(i,14,seed):.65f+.60f*hashUnit(i,14,seed);
	 planSevereFall(drop,lifetime);
    }
}

static void buildSevereBlood(const Uniforms &camera) {
    const float now=gameSeconds();
    expireSevereBlood(now);
    if(std::none_of(severeBursts.begin(),severeBursts.end(),
                   [](const SevereBurst &burst){return burst.born>=0;}))return;
    const auto &speckMask=bloodImage(bloodSpeckFirst);
    auto &speckVertices=effectBatches[-1-(bloodKeyBase+bloodSpeckFirst)];
    for(auto &burst:severeBursts) {
        if(burst.born<0)continue;
        const float age=now-burst.born;
        const auto &origin=burst.event.impact;
        const auto color=bloodColorForTint(.54f,burst.event.tint);
        auto vertex=[&](const std::array<float,3> &p,const std::array<float,3> &axis,
                        float halfWidth,float u,float v,float opacity) {
            Vertex result={p[0]+axis[0]*halfWidth,p[1]+axis[1]*halfWidth,
                           p[2]+axis[2]*halfWidth,u,v,opacity,0u};
            result.red=color[0];result.green=color[1];result.blue=color[2];
            return result;
        };
        // One irregular, quickly fading impact blossom at the original hit,
        // using an existing WAD-derived blood splat mask. No stream geometry.
        if(age>=0.f&&age<criticalImpactTime) {
            const int variant=1+int(burst.seed%bloodSplats);
            const auto &impactMask=bloodImage(variant);
            auto &impactVertices=effectBatches[-1-(bloodKeyBase+variant)];
            const float phase=age/criticalImpactTime;
            const float radius=burst.event.targetType==MT_FATSO?11.f+5.f*phase:6.0f+2.0f*phase;
            const float opacity=(burst.event.targetType==MT_FATSO?.9f:.84f)*(1.f-phase)*(1.f-phase);
            const std::array<float,3> right={camera.right[0],camera.right[1],camera.right[2]};
            auto corner=[&](float x,float y,float u,float v) {
                std::array<float,3> point={origin.x,origin.y,origin.z};
                for(int axis=0;axis<3;++axis)point[axis]+=camera.up[axis]*y*radius;
                return vertex(point,right,x*radius,u,v,opacity);
            };
		    quad(impactVertices,
                 corner(-1,1,0,0),corner(1,1,float(impactMask.width),0),
                 corner(1,-1,float(impactMask.width),float(impactMask.height)),
                 corner(-1,-1,0,float(impactMask.height)));
        }
        for(int i=0;i<burst.fragments;++i) {
            auto &drop=burst.fallout[i];
            const float t=age-drop.release;
            if(t<=0)continue;
            if(t>=drop.end) {
                finishSevereDrop(burst,drop,i);
                continue;
            }
            const auto p=drop.position(t);
            const std::array<float,3> right={camera.right[0],camera.right[1],camera.right[2]};
            const float size=drop.size,elongation=1.f+.30f*std::min(1.f,t*3.f);
            auto corner=[&](float x,float y,float u,float v) {
                auto point=p;
                for(int axis=0;axis<3;++axis)point[axis]+=camera.up[axis]*y*size*elongation;
			    return vertex(point,right,x*size,u,v,.78f*std::clamp((burst.lifetime-age)/.14f,0.f,1.f));
            };
            quad(speckVertices,corner(-1,1,0,0),corner(1,1,float(speckMask.width),0),
                 corner(1,-1,float(speckMask.width),float(speckMask.height)),
                 corner(-1,-1,0,float(speckMask.height)));
        }
    }
}
constexpr size_t maxFloorBlood=320,maxWallBlood=160;
void clearWallAmbienceBlood() {
    environmentFloors.clear();environmentWalls.clear();clearWallBloodDrops();
}
void tickWallAmbienceBlood() {
    const float now=leveltime/float(TICRATE);
    environmentFloors.erase(std::remove_if(environmentFloors.begin(),environmentFloors.end(),
        [now](const BloodFloor &d){return now-d.born>18.f;}),environmentFloors.end());
    environmentWalls.erase(std::remove_if(environmentWalls.begin(),environmentWalls.end(),[now](const BloodWall &d) {
        WallSpan span;
        if(now-d.born>12.f||!wallAmbienceSpan({d.line,d.side,d.section},span,true)||
           span.texture!=d.texture||sides[lines[d.line].sidenum[d.side]].textureoffset!=d.offset)return true;
        const float z=span.anchor+d.dz;
        if(z<span.bottom||z>span.top)return true;
        if(!SV_Active())return false;
        const float dx=span.b.x-span.a.x,dy=span.b.y-span.a.y,len=std::hypot(dx,dy);
        if(len<1.f)return true;
        const float x=span.a.x+dx*d.along/len,y=span.a.y+dy*d.along/len;
        return SV_Edited(x,y,z)||SV_Edited(x+dy/len,y-dx/len,z)||SV_Edited(x-dy/len,y+dx/len,z);
    }),environmentWalls.end());
}
static int washTic=-1,corpsePoolTic=-1;
static void checkBloodLevel() {
    if(bloodLevelSerial==r_levelserial)return;
    clearFatalCeilingDrips();
    bloodFloors.clear();bloodWalls.clear();acidFloors.clear();acidWalls.clear();bloodPools.clear();pooledCorpses.clear();
    clearWallAmbienceBlood();
    washTic=corpsePoolTic=-1;
    resetFootprints();bloodLevelSerial=r_levelserial;
}
void dryCorpseBlood(const mobj_t *thing,CorpseLifetime lifetime) {
    if(!lifetime||corpseLifetime(thing)!=lifetime)return;
    checkBloodLevel();
    auto &marker=pooledCorpses[thing];
    if(marker.lifetime==lifetime&&marker.dry)return;
    marker={lifetime,true,true};
    bloodPools.erase(std::remove_if(bloodPools.begin(),bloodPools.end(),[&](const BloodPool &pool) {
        return pool.owner==thing&&pool.lifetime==lifetime;
    }),bloodPools.end());
}

void forgetCorpseBlood(const mobj_t *thing,CorpseLifetime lifetime) {
    const auto marker=pooledCorpses.find(thing);
    if(marker!=pooledCorpses.end()&&marker->second.lifetime==lifetime)pooledCorpses.erase(marker);
    for(auto &pool:bloodPools)if(pool.owner==thing&&pool.lifetime==lifetime) {
        pool.owner=nullptr;
        pool.lifetime=0;
    }
}
void removeCorpseBlood(const mobj_t *thing,CorpseLifetime lifetime) {
    const auto marker=pooledCorpses.find(thing);
    if(marker!=pooledCorpses.end()&&marker->second.lifetime==lifetime)pooledCorpses.erase(marker);
    const auto owned=[lifetime](const auto &mark){return mark.lifetime==lifetime;};
    bloodPools.erase(std::remove_if(bloodPools.begin(),bloodPools.end(),owned),bloodPools.end());
    bloodWalls.erase(std::remove_if(bloodWalls.begin(),bloodWalls.end(),owned),bloodWalls.end());
    severePools.erase(std::remove_if(severePools.begin(),severePools.end(),owned),severePools.end());
    severeWallMarks.erase(std::remove_if(severeWallMarks.begin(),severeWallMarks.end(),owned),severeWallMarks.end());
    for(auto &burst:severeBursts)if(burst.event.bloodLifetime==lifetime)burst={};
    bloodFloors.erase(std::remove_if(bloodFloors.begin(),bloodFloors.end(),[&](const BloodFloor &mark) {
        if(!owned(mark))return false;
        if(mark.markId)forgetFatalCeilingDrip(mark.markId);
        return true;
    }),bloodFloors.end());
}
bool bloodFloorSplat(float x,float y,int sector,float size,float angle,float stretch,bool ceiling,float born,int kind,const uint32_t *decorationSeed,bool replaceOld,LiquidMaterial material,LiquidSource source,uint64_t *markId) {
    if(!(material==LiquidMaterial::Acid?acidLiquidOn():bloodOn())||sector<0||sector>=numsectors)return false;
    checkBloodLevel();
    if(!ceiling&&material==LiquidMaterial::Blood&&suppressHazardFloorBlood(sector))return false;
    const bool environment=source==LiquidSource::Environment;
    auto &marks=environment?environmentFloors:material==LiquidMaterial::Acid?acidFloors:bloodFloors;
    const size_t limit=environment?24:material==LiquidMaterial::Acid?96:maxFloorBlood;
    if(marks.size()>=limit) {
        if(!replaceOld)return false;
        if(marks.front().markId)forgetFatalCeilingDrip(marks.front().markId);
        marks.erase(marks.begin());
    }
    const int variant=variantOf(kind,decorationSeed)+32*(material==LiquidMaterial::Acid?LIQUID_TINT_ACID:bloodSourceTint);
    const bool flip=kind!=BLOOD_SMEAR&&(decorationSeed?((hash32(*decorationSeed)&4u)!=0):randomRange(0,1)<.5f);
    marks.push_back({x,y,born,size,angle,std::max(1.0f,stretch),sector,variant,flip,ceiling,decorationSeed!=nullptr&&!environment});
    if(!environment&&!decorationSeed&&material==LiquidMaterial::Blood)marks.back().lifetime=bloodSourceLifetime();
    if(markId)*markId=marks.back().markId=++nextBloodMarkId;
    return true;
}
bool goreWallSupport(const WallHit &hit,const WallSpan &span,float along,float z) {
    float dx=span.b.x-span.a.x,dy=span.b.y-span.a.y,len=std::hypot(dx,dy);
    if(len<.01f||along<0.f||along>len||z<span.bottom||z>span.top||
       span.texture<=0||span.texture>=numtextures||span.texture==skytexture)return false;
    if(P_GlobalDigEnabled()&&P_GlobalDigDepth(hit.line,hit.side,along,z)>0.f)return false;
    float tx=dx/len,ty=dy/len,x=span.a.x+tx*along,y=span.a.y+ty*along;
    return !SV_Active()||(!SV_Edited(x,y,z)&&!SV_Edited(x+ty,y-tx,z)&&!SV_Edited(x-ty,y+tx,z));
}

bool bloodWallSplat(const WallHit &hit,float x,float y,float z,float size,float stretch,float born,int kind,bool drips,bool replaceOld,LiquidMaterial material,const uint32_t *environmentSeed,bool thickDeposit) {
    if(!(material==LiquidMaterial::Acid?acidLiquidOn():bloodOn()))return false;
    if(hit.line<0||hit.line>=numlines||hit.side<0||hit.side>1)return false;
    checkBloodLevel();
    WallSpan span;if(!(environmentSeed?wallAmbienceSpan(hit,span,true):wallSpan(lines[hit.line],hit.side,hit.section,span)))return false;
    float ex=span.b.x-span.a.x,ey=span.b.y-span.a.y,len=std::hypot(ex,ey);if(len<1)return false;
    if(z<span.bottom||z>span.top)return false;
    float along=std::clamp(((x-span.a.x)*ex+(y-span.a.y)*ey)/len,0.0f,len);
    if(material==LiquidMaterial::Acid&&(span.texture<=0||span.texture==skytexture))return false;
    auto &marks=environmentSeed?environmentWalls:material==LiquidMaterial::Acid?acidWalls:bloodWalls;
    const size_t limit=environmentSeed?32:material==LiquidMaterial::Acid?64:maxWallBlood;
    if(marks.size()>=limit) {
        if(!replaceOld)return false;
        marks.erase(marks.begin());
    }
    const int variant=variantOf(kind,environmentSeed)+32*(material==LiquidMaterial::Acid?LIQUID_TINT_ACID:bloodSourceTint);
    const bool flip=environmentSeed?(hash32(*environmentSeed)&4u)!=0:randomRange(0,1)<.5f;
    BloodWall wall={hit.line,hit.side,hit.section,along,z-span.anchor,born,size,std::max(1.0f,stretch),variant,flip,0,{},{}};
    if(!environmentSeed&&material==LiquidMaterial::Blood)wall.lifetime=bloodSourceLifetime();
    wall.thickDeposit=thickDeposit&&material==LiquidMaterial::Blood&&!environmentSeed;
    if(wall.thickDeposit)wall.texture=span.texture;
    // Runs from a heavy splat: one or two, down from its lower half.
    if(environmentSeed) {
        wall.texture=span.texture;
        wall.offset=sides[lines[hit.line].sidenum[hit.side]].textureoffset;
        wall.drips=drips?1:0;wall.dripU[0]=-1.5f;wall.dripLength[0]=11.f;
    } else if(drips) {
        wall.drips=1+(randomRange(0,1)<0.4f);
        for(int n=0;n<wall.drips;++n) {wall.dripU[n]=randomRange(-0.3f,0.3f)*size;wall.dripLength[n]=randomRange(8,26);}
    }
    marks.push_back(wall);
    return true;
}
// Hitscan blood without the spray: splats land on the floor a little past
// the hit after their fall, and with harder hits on a wall close behind.
static void placeSplats(float x,float y,float z,float dx,float dy,int damage) {
    float now=gameSeconds();
    int count=1+(randomRange(0,30)<damage);
    for(int i=0;i<count;++i) {
        float reach=randomRange(4,36),side=randomRange(-10,10);
        float px=x+dx*reach-dy*side,py=y+dy*reach+dx*side,sx=px-x,sy=py-y,span=std::hypot(sx,sy);
        WallHit wall;
        if(span>0.5f&&firstSolidWall(x,y,z,sx/span,sy/span,0,span,wall))continue;
        const sector_t *sector=R_PointInSubsector((fixed_t)(px*FRACUNIT),(fixed_t)(py*FRACUNIT))->sector;
        float drop=z-floorZ(sector);
        if(sector->floorpic==skyflatnum||drop<0||drop>160)continue;
        float fall=(70+std::sqrt(4900+2450*drop))/1225; // Doom gravity after the 2 unit/tic hop.
        bloodFloorSplat(px,py,int(sector-sectors),randomRange(14,24)*(damage>=15?1.25f:1.0f),randomRange(0,2*doomPi),1,false,now+fall,BLOOD_SPLAT);
    }
    if(randomRange(0,1)>=std::min(0.75f,damage/16.0f))return;
    float sz=z+randomRange(-10,6);
    WallHit hit;
    if(!firstSolidWall(x,y,sz,dx,dy,0,96,hit))return;
    bloodWallSplat(hit,x+dx*hit.t,y+dy*hit.t,sz,randomRange(16,26),1,now+hit.t/400,BLOOD_SPLAT,false);
}
void bloodHit(mobj_t *target,mobj_t *shooter,fixed_t fx,fixed_t fy,fixed_t fz,fixed_t fdx,fixed_t fdy,fixed_t slope,int damage) {
    bool sawTrace=P_IsSawLineAttack()!=0;
    bool sawTarget=target&&(target->type==MT_SERGEANT||target->type==MT_SHADOWS||target->type==MT_POSSESSED||target->type==MT_SHOTGUY||target->type==MT_CHAINGUY);
    bool boostedSaw=damage>0&&sawTrace&&sawTarget&&shooter&&shooter->player&&!(target->flags&MF_NOBLOOD)&&
        p_wp_vulnerabilities&&P_WeakpointActive();
    const bool sawCut=boostedSaw&&target->type==MT_SERGEANT;
    int visualDamage=boostedSaw?std::max(damage,35):damage;
    // Revenants are bloodless but still use their material-specific bone gore.
    // Capture that contact before the biological-effects early return; leave
    // every other species on the original blood-scoped capture path.
    const bool revenant=target&&target->type==MT_UNDEAD;
    if(revenant)goreCapture(target,shooter,fx,fy,fz,fdx,fdy,slope);
    if(!P_BiologicalEffectsAllowed(target)) {
        shotThrough(target,fx,fy,fz,fdx,fdy,visualDamage);
        bodyHit(target,fx,fy,fz,fdx,fdy,visualDamage);
        return;
    }
    BloodSourceScope bloodSource(target);
    if(!revenant)goreCapture(target,shooter,fx,fy,fz,fdx,fdy,slope);
    shotThrough(target,fx,fy,fz,fdx,fdy,visualDamage);
    bodyHit(target,fx,fy,fz,fdx,fdy,visualDamage);
    float z=units(fz);
    if(sawCut)sawWoundHit(target,shooter,z);
    else if(!boostedSaw)woundHit(target,fx,fy,fz,fdx,fdy,slope,visualDamage,shooter);
    if(!bloodOn()||(settings.bloodSpray&&combatHeadSprayHandled(target,shooter)))return;
    checkBloodLevel();
    float x=units(fx),y=units(fy),dx=units(fdx),dy=units(fdy),length=std::hypot(dx,dy);
    if(length<0.001f)return;
    dx/=length;dy/=length;
    if(settings.bloodSpray) {
        if(sawCut)spraySawCut(*target,x,y,z,dx,dy);
        else sprayHit(target,x,y,z,dx,dy,units(slope),visualDamage);
    }
    else placeSplats(x,y,z,dx,dy,visualDamage);
}
// A rotated rectangle of blood clipped to its sector's floor (or ceiling)
// polygons: size across, stretched along angle.
static void emitFloorDecal(const Image &image,std::vector<Vertex> &out,int sectorIndex,
                           float cx,float cy,float size,float angle,float stretch,bool flip,bool ceiling,
                           float wet,float dark,float wash,const Uniforms &camera,bool biological=true,unsigned biologicalTag=SPECTRAL_BLOOD_TAG) {
    if(sectorIndex<0||sectorIndex>=numsectors||size_t(sectorIndex)>=sectorFloors.size())return;
    const sector_t &sector=sectors[sectorIndex];
    float h=size*0.5f,w=h*stretch*image.width/std::max(1,image.height),c=std::cos(angle),s=std::sin(angle),reach=std::hypot(w,h);
    Point across={c,s},up={-s,c};
    auto corner=[&](float u,float v){return Point{cx+across.x*u+up.x*v,cy+across.y*u+up.y*v};};
    std::vector<Point> square={corner(-w,-h),corner(w,-h),corner(w,h),corner(-w,h)};
    float lift=decalLift(cx,cy,camera),z=ceiling?ceilZ(&sector)-lift:floorZ(&sector)+lift,light=lighting(&sector);
    unsigned mode=MODE_BLOOD|sectorMode(&sector);
    for(int leaf:sectorFloors[sectorIndex]) {
        const auto &b=floorBounds[leaf];
        if(b[2]<cx-reach||b[0]>cx+reach||b[3]<cy-reach||b[1]>cy+reach)continue;
        auto polygon=floors[leaf];
        for(size_t n=0;n<square.size()&&!polygon.empty();++n) {
            Point a=square[n],d=square[(n+1)%square.size()];
            polygon=clip(polygon,a,{d.x-a.x,d.y-a.y},false);
        }
        auto vertex=[&](Point p) {
            float u=((p.x-cx)*across.x+(p.y-cy)*across.y+w)/(2*w),v=(h-((p.x-cx)*up.x+(p.y-cy)*up.y))/size;
            Vertex vtx{p.x,p.y,z,(flip?1-u:u)*image.width,v*image.height,light,mode,wet,dark,wash};
            if(biological)vtx.lampTint=biologicalTag;
            return vtx;
        };
        for(size_t n=1;n+1<polygon.size();++n)
            for(Point p:{polygon[0],polygon[n],polygon[n+1]})out.push_back(vertex(p));
    }
}
static void flatBlood(int variant,int sectorIndex,float cx,float cy,float size,float angle,float stretch,bool flip,bool ceiling,
                      float wet,float dark,float wash,const Uniforms &camera,bool biological=true) {
    if(sectorIndex<0||sectorIndex>=numsectors)return;
    const sector_t &sector=sectors[sectorIndex];
    if((ceiling?sector.ceilingpic:sector.floorpic)==skyflatnum)return;
    const Image &image=bloodImage(variant);
    emitFloorDecal(image,batches[bloodKeyBase+variant],sectorIndex,cx,cy,size,angle,stretch,
                   flip,ceiling,wet,dark,wash,camera,biological,variant/32==LIQUID_TINT_PITCH?SPECTRAL_PITCH_TAG:variant/32==LIQUID_TINT_CORRUPTED?SPECTRAL_CORRUPTED_TAG:SPECTRAL_BLOOD_TAG);
}
// Wet blood steps from glossy to matte, darkening as it dries; values move
// in quarters and eighths at tic-rate ages, never smoothly.
static void bloodAge(float age,float wetFor,float dryOver,float &wet,float &dark) {
    float fresh=std::clamp(1-(age-wetFor)/dryOver,0.0f,1.0f);
    wet=settings.bloodShine?std::ceil(fresh*4)/4:0;
    dark=1-std::round((1-fresh)*0.28f*8)/8;
}
// Rained on (under the open sky, or on the floor a broken window lets the
// rain soak), blood never dries dark: it pales over 6 seconds, its red
// fading toward a dull grey in four steps (never brighter), on the floor
// spreading as it thins (spread: up to 1.6 times as big), then the rain
// takes it texel by texel, all gone after 21 full-intensity exposure seconds. Not a
// simulation: exaggerated, so it shows. Returns what the shader reads
// (world.frag): the pale step (0-4) times two plus how much is washed away
// (in eighths, below 1); 2 or more with the wash at 1: gone.
static float rainWash(float exposure,float &dark,float &spread) {
    spread=1;
    if(exposure<=0)return 0;
    if(exposure>=rainfx::washComplete)return -1;
    const float pale=std::ceil(rainfx::unit(exposure/rainfx::washPale)*4.f);
    const float removed=rainfx::unit((exposure-rainfx::washPale)/rainfx::washRemove);
    dark=1;spread=1+.15f*pale;
    return pale*2.f+std::floor(removed*8.f)*.125f;
}
// Test the live base flat. Animation frame translation is a rendering detail.
struct FootprintFloor {
    int flat=-1;
    Material material=Material::None;
    bool blocked=true;
};
static FootprintFloor footprintFloor(int index) {
    const sector_t &sector=sectors[index];
    const int pic=sector.floorpic;
    if(pic<0||pic>=numflats||pic==skyflatnum||firstflat<0||firstflat>=numlumps||
       pic>=numlumps-firstflat)return {};
#ifdef DOOM_BOOM_SECTORS
    if(sector.heightsec>=0)return {};
#endif
    char name[9]={};
    std::memcpy(name,lumpinfo[firstflat+pic].name,8);
    for(char &c:name)if(c>='a'&&c<='z')c=char(c-'a'+'A');
    if(!name[0]||Game_HotFlat(name))return {};
    const auto material=footprint::doomFlatMaterial(name);
    if(material!=Material::None)return {pic,material,false};
    if(P_HazardSectorDamage(&sector)>0||suppressHazardFloorBlood(index))return {};
    int next;
    const bool animatedLiquid=Game_LiquidFlat(name)!=GAME_LIQUID_NONE&&P_PicAnimationNext(false,pic,&next)>0;
    const bool sludge=!std::strncmp(name,"SLIME",5)&&
        std::strcmp(name,"SLIME13")&&std::strcmp(name,"SLIME14")&&
        std::strcmp(name,"SLIME15")&&std::strcmp(name,"SLIME16");
    return {pic,Material::None,animatedLiquid||sludge||Game_FlatSurface(name)==GAME_SURFACE_LIQUID};
}
static const subsector_t *footprintSubsector(float x,float y) {
    constexpr double min=INT32_MIN/double(FRACUNIT),max=INT32_MAX/double(FRACUNIT);
    if(!(x>=min&&x<=max&&y>=min&&y<=max))return nullptr;
    return R_PointInSubsector(fixed_t(double(x)*FRACUNIT),fixed_t(double(y)*FRACUNIT));
}
static bool editedSupport(float x,float y,float z) {
    return SV_Active()&&(SV_Edited(x,y,z)||SV_Edited(x,y,z-2.f)||
                        SV_TraceTagged(SVRay_Blood,x,y,z+2.f,0,0,-4.f,nullptr,nullptr)>=1.f);
}
static uint64_t footprintSupportRevision() {
    return SV_GeometryRevision();
}
static bool printSupported(const Footprint &p) {
    const sector_t *sector=&sectors[p.sector];
    const float z=units(sector->floorheight);
    const float c=std::cos(p.angle),s=std::sin(p.angle);
    const float halfLength=footprintLength*.5f,halfWidth=halfLength*.5f;
    auto supported=[&](float x,float y){
        const auto *sub=footprintSubsector(x,y);
        if(!sub||sub->sector!=sector)return false;
        const auto leaf=size_t(sub-subsectors);
        if(leaf>=floors.size()||floors[leaf].size()<3||
           !doom_material_light::insideConvex(floors[leaf],x,y))return false;
        return !editedSupport(x,y,z);
    };
    if(!supported(p.x,p.y))return false;
    for(float u:{-halfWidth,0.f,halfWidth})for(float v:{-halfLength,0.f,halfLength}) {
        if(u==0.f&&v==0.f)continue;
        if(!supported(p.x+c*u-s*v,p.y+s*u+c*v))return false;
    }
    return true;
}
static Contact corpsePoolContact(float x,float y,float z,float now) {
    const BloodPool *contact=nullptr;float nearest=INFINITY;
    for(const auto &pool:bloodPools) {
        float age=now-pool.born;
        if(age<0||age>poolFreshSeconds||pool.sector<0||pool.sector>=numsectors)continue;
        const sector_t *surface=&sectors[pool.sector];
        if(surface->floorpic==skyflatnum||std::abs(floorZ(surface)-z)>2.f)continue;
        float grow=.3f+.7f*std::min(1.f,std::floor(age*2.f)/8.f);
        float wet,dark,spread;bloodAge(age,4,6,wet,dark);
        const float wash=rainWash(pool.rainExposure,dark,spread);
        if(wash<0)continue;
        const float coverage=1.f-rainfx::unit((pool.rainExposure-rainfx::washPale)/rainfx::washRemove);
        float px=pool.x-x,py=pool.y-y,distance=std::hypot(px,py);
        if(distance>pool.size*grow*spread*.4f*std::sqrt(coverage)+4.f||distance>=nearest)continue;
        WallHit wall;
        if(distance>.01f&&firstSolidWall(x,y,z+2,px/distance,py/distance,0,distance,wall))continue;
        if(SV_Active()&&distance>.01f&&SV_TraceTagged(SVRay_Blood,x,y,z+2,px,py,0,nullptr,nullptr)<1.f)continue;
        contact=&pool;nearest=distance;
    }
    return contact?Contact{Material::Blood,Origin::Pool,contact->tint}:Contact{};
}

void cancelEnvironmentalFootstep(const mobj_t *actor) {
    if(environmentalEnabled())footsteps.teleported(actor);
}

void tickBloodFootsteps() {
    checkBloodLevel();
    const bool environmental=environmentalEnabled();
    const bool legacy=settings.accelerated&&totalkills<200&&bloodOn();
    if((!environmental&&!legacy)||gamestate!=GS_LEVEL||floors.empty()||levelSerial!=r_levelserial||
       displayplayer<0||displayplayer>=MAXPLAYERS) {footsteps={};return;}
    const player_t &player=players[displayplayer];
    const mobj_t *mo=player.mo;
    if(!mo||player.health<=0||mo->health<=0||!mo->subsector||!mo->subsector->sector) {
        footsteps={};return;
    }
    if(environmental&&!footprints.empty()&&leveltime!=footsteps.lastTic) {
        const bool rewound=leveltime<footsteps.lastTic;
        const float ticTime=leveltime/float(TICRATE);
        footprints.erase(std::remove_if(footprints.begin(),footprints.end(),
            [&](const Footprint &p){return p.source.origin==Origin::Flat&&
                (rewound||footprint::expired(p.source,ticTime-p.born,p.lifetime));}),footprints.end());
    }
    const float x=units(mo->x),y=units(mo->y),z=units(mo->z),now=gameSeconds();
    float dx,dy;
    if(!footsteps.sample(mo,displayplayer,leveltime,x,y,dx,dy))return;
    const float moved=std::hypot(dx,dy);
    const bool grounded=mo->z<=mo->floorz+2*FRACUNIT;
    const int currentIndex=int(mo->subsector->sector-sectors);
    if(currentIndex<0||currentIndex>=numsectors) {footsteps={};return;}
    auto &trail=footsteps.trail;
    if((footprint::legacy(trail.carry)&&!legacy)||
       (trail.carry.origin==Origin::Flat&&(!environmental||!materialEnabled(trail.carry.material))))trail={};

    constexpr float contactTolerance=2.f,stepHeight=24.f;
    const float base=units(sectors[currentIndex].floorheight),collisionFloor=units(mo->floorz);
    const bool carryingFlat=trail.carry.origin==Origin::Flat;
    // A drop within Doom's walking step height briefly leaves the player
    // above the floor. Start this exception only when walking off support.
    const bool steppingDown=carryingFlat&&!grounded&&mo->momz<=0&&z<=footsteps.z&&
        std::abs(collisionFloor-base)<=contactTolerance&&
        (footsteps.steppingDown||(footsteps.grounded&&moved>=.001f))&&footsteps.z-base<=stepHeight;
    footsteps.z=z;
    footsteps.grounded=grounded;
    footsteps.steppingDown=steppingDown;

    Contact source;
    bool blocked=false;
    if(environmental&&(grounded||steppingDown)) {
        const auto floor=footprintFloor(currentIndex);
        blocked=floor.blocked||editedSupport(x,y,base);
        // The player's collision box can rest on a higher floor before its
        // center crosses the step. Wait for flat contact before stamping.
        const bool onStepEdge=carryingFlat&&grounded&&mo->momz==0&&
            std::abs(z-collisionFloor)<=contactTolerance&&collisionFloor>base+contactTolerance&&
            collisionFloor-base<=stepHeight;
        if(!blocked&&(steppingDown||onStepEdge))return;
        blocked=blocked||std::abs(z-base)>contactTolerance||std::abs(collisionFloor-base)>contactTolerance;
        if(!blocked&&floor.material!=Material::None) {
            if(materialEnabled(floor.material))source={floor.material,Origin::Flat,0};
            else blocked=true;
        }
    }
    if(legacy&&grounded&&!blocked&&source.origin==Origin::None)source=corpsePoolContact(x,y,z,now);
    if(!trail.advance(source,blocked,grounded,leveltime,TICRATE,moved))return;
    float direction=std::atan2(dy,dx);
    const float facing=float(mo->angle*(2.0*doomPi/4294967296.0));
    if(dx*std::cos(facing)+dy*std::sin(facing)<-.1f*moved)direction+=float(doomPi);
    const float side=trail.left?-bootOffset:bootOffset;
    const float fx=x-std::sin(direction)*side,fy=y+std::cos(direction)*side;
    const auto *sub=footprintSubsector(fx,fy);
    if(!sub||!sub->sector)return;
    const int sector=int(sub->sector-sectors);
    if(sector<0||sector>=numsectors)return;
    int flat=-1;
    if(environmental) {
        const auto floor=footprintFloor(sector);
        if(floor.blocked||floor.material!=Material::None||
           std::abs(units(sub->sector->floorheight)-z)>2.f)return;
        flat=floor.flat;
    } else if(suppressHazardFloorBlood(sector)||sub->sector->floorpic==skyflatnum||
              std::abs(floorZ(sub->sector)-z)>2.f||
              (size_t(sector)<sectorMist.size()&&sectorMist[sector].liquid))return;
    WallHit wall;
    if(firstSolidWall(x,y,z+2,-std::sin(direction)*(side<0?-1.f:1.f),
                      std::cos(direction)*(side<0?-1.f:1.f),0,std::abs(side),wall))return;
    if(SV_Active()&&SV_TraceTagged(SVRay_Blood,x,y,z+2,fx-x,fy-y,0,nullptr,nullptr)<1.f)return;
    const bool pool=footprint::legacy(trail.carry);
    const Footprint print{fx,fy,pool?now:leveltime/float(TICRATE),direction-float(doomPi)*.5f,
                          sector,flat,trail.stage(leveltime,TICRATE),trail.carry,
                          footprint::lifetime(trail.carry,settings.footprintPersistence),trail.left,
                          sub->sector->floorheight,pool?0:footprintSupportRevision()};
    if(!pool&&!printSupported(print))return;
    if(footprints.capacity()==0)footprints.reserve(footprint::limit);
    if(footprint::insert(footprints,print))trail.accepted();
}
static void updateCorpsePools(float now) {
    // Permanent pools are owned by one death and use the visual body if rigged.
    for(auto &entry:pooledCorpses)entry.second.seen=false;
    for(int i=0;i<numsectors;++i)for(mobj_t *thing=sectors[i].thinglist;thing;thing=thing->snext) {
        if(!(thing->flags&MF_CORPSE)||thing->health>0||!P_BiologicalEffectsAllowed(thing))continue;
        const auto lifetime=corpseLifetime(thing);
        const auto marker=pooledCorpses.find(thing);
        const bool marked=marker!=pooledCorpses.end()&&marker->second.lifetime==lifetime;
        if(marked)marker->second.seen=true;
        if(P_HazardAcidCorpse(thing)) {
            if(lifetime)dryCorpseBlood(thing,lifetime);
            continue;
        }
        if(suppressHazardCorpseBlood(*thing)||(thing->flags&MF_NOBLOOD)||(marked&&marker->second.dry))continue;
        if(corpseDecayStage(thing)>=2) {
            dryCorpseBlood(thing,lifetime);
            continue;
        }
        if(marked)continue;

        CorpseRestLocation rest;
        switch(ragdollRestLocation(thing,rest)) {
        case CorpseRestState::Moving:
        case CorpseRestState::Invalid:continue;
        case CorpseRestState::NoRagdoll:
            if(thing->z>thing->floorz||thing->momx||thing->momy)continue;
            rest={units(thing->x),units(thing->y),units(thing->floorz),i};
            break;
        case CorpseRestState::Resting:break;
        }
        if(sectors[rest.sector].floorpic==skyflatnum||suppressHazardFloorBlood(rest.sector))continue;
        const auto newLifetime=ensureCorpseLifetime(thing);
        if(!newLifetime)continue;
        pooledCorpses[thing]={newLifetime,true};
        if(bloodPools.size()>=64)bloodPools.erase(bloodPools.begin());
        bloodPools.push_back({rest.x,rest.y,now,std::clamp(units(thing->radius)*2.4f,28.f,64.f),
                              randomRange(0,2*doomPi),rest.sector,monsterBloodTint(thing),thing,newLifetime});
    }
    for(auto it=pooledCorpses.begin();it!=pooledCorpses.end();) {
        if(it->second.seen) {++it;continue;}
        const auto *owner=it->first;
        const auto lifetime=it->second.lifetime;
        ++it;
        forgetCorpseBlood(owner,lifetime);
    }
}

void tickCorpseBloodPools() {
    if(gamestate!=GS_LEVEL||levelSerial!=r_levelserial||!settings.accelerated||!settings.blood)return;
    checkBloodLevel();
    if(corpsePoolTic>=0&&leveltime>=corpsePoolTic&&leveltime-corpsePoolTic<4)return;
    corpsePoolTic=leveltime;
    updateCorpsePools(float(leveltime)/TICRATE);
}

static float wallRainSupply(const BloodWall &d,bool environment) {
    if(d.line<0||d.line>=numlines||d.side<0||d.side>1)return 0;
    const auto &line=lines[d.line];
    if(line.sidenum[d.side]<0)return 0;
    const auto *sector=sides[line.sidenum[d.side]].sector;
    if(!sector)return 0;
    const WallHit hit={d.line,d.side,d.section};
    WallSpan span;
    if(!(environment?wallAmbienceSpan(hit,span):wallSpan(line,d.side,d.section,span)))return 0;
    const float z=span.anchor+d.dz;
    if((environment&&(span.texture!=d.texture||sides[line.sidenum[d.side]].textureoffset!=d.offset))||
       (d.thickDeposit&&span.texture!=d.texture)||!goreWallSupport(hit,span,d.along,z))return 0;
    const float ex=span.b.x-span.a.x,ey=span.b.y-span.a.y,len=std::hypot(ex,ey);
    const float nx=ey/len,ny=-ex/len;
    const float x=span.a.x+ex*d.along/len+nx*1.5f,y=span.a.y+ey*d.along/len+ny*1.5f;
    if(std::abs(x)>=32767.f||std::abs(y)>=32767.f||severeSectorAt(x,y)!=sector)return 0;
    const float supply=wallRainExposureAt(int(sector-sectors),d.line*2+d.side,x,y,z);
    if(sector->ceilingpic!=skyflatnum)return supply;
    const float wind=std::hypot(rainWind[0],rainWind[1]);
    return supply*(wind<.001f?.6f:.25f+.75f*rainfx::unit(-(rainWind[0]*nx+rainWind[1]*ny)/wind));
}

void tickRainBloodWashout() {
    if(gamestate!=GS_LEVEL||levelSerial!=r_levelserial||!settings.accelerated)return;
    checkBloodLevel();
    if(washTic==leveltime)return;
    washTic=leveltime;
    if(!settings.blood||!settings.weather||rainNow<=rainfx::rainThreshold)return;
    const float now=float(leveltime)/TICRATE;
    constexpr float dt=1.f/TICRATE;
    auto advance=[&](auto &mark,float supply) {
        mark.rainExposure=std::min(rainfx::washComplete,
            mark.rainExposure+std::clamp(now-mark.born,0.f,dt)*rainfx::unit(supply));
        return mark.rainExposure>=rainfx::washComplete;
    };
    auto erase=[&](auto &marks,auto predicate) {
        marks.erase(std::remove_if(marks.begin(),marks.end(),predicate),marks.end());
    };
    for(auto *marks:{&bloodFloors,&environmentFloors})erase(*marks,[&](BloodFloor &d) {
        if(d.ceiling||d.born>=now||d.variant/32==LIQUID_TINT_ACID||
           !advance(d,rainExposureAt(d.sector,d.x,d.y)*(d.variant/32==LIQUID_TINT_PITCH?.5f:1.f)))return false;
        if(d.markId)forgetFatalCeilingDrip(d.markId);
        return true;
    });
    // The pool is removed independently of its owner's already-pooled marker.
    erase(bloodPools,[&](BloodPool &d) {
        return d.born<now&&advance(d,rainExposureAt(d.sector,d.x,d.y)*(d.tint==LIQUID_TINT_PITCH?.5f:1.f));
    });
    if(severeLevel==r_levelserial)erase(severePools,[&](BloodPool &d) {
        return d.born<now&&advance(d,rainExposureAt(d.sector,d.x,d.y)*(d.tint==LIQUID_TINT_PITCH?.5f:1.f));
    });
    auto walls=[&](auto &marks,bool environment) {
        erase(marks,[&](BloodWall &d) {
            return d.born<now&&d.variant/32!=LIQUID_TINT_ACID&&advance(d,wallRainSupply(d,environment)*(d.variant/32==LIQUID_TINT_PITCH?.5f:1.f));
        });
    };
    walls(bloodWalls,false);
    if(severeLevel==r_levelserial)walls(severeWallMarks,false);
    walls(environmentWalls,true);
    erase(footprints,[&](Footprint &p) {
        return p.source.material==Material::Blood&&p.born<now&&
            (footprint::legacy(p.source)||(environmentalEnabled()&&settings.footprintBlood))&&
            advance(p,rainExposureAt(p.sector,p.x,p.y));
    });
}

#ifdef DOOM_TEST_DRIVER
void testUpdateCorpsePools() {
    checkBloodLevel();
    if(settings.blood)updateCorpsePools((leveltime+renderFraction)/TICRATE);
}
int testCorpsePools(const mobj_t *owner,CorpseRestLocation *position) {
    int count=0;
    const auto lifetime=corpseLifetime(owner);
    for(const auto &pool:bloodPools) {
        if(pool.owner!=owner||pool.lifetime!=lifetime)continue;
        ++count;
        if(position)*position={pool.x,pool.y,units(sectors[pool.sector].floorheight),pool.sector};
    }
    return count;
}
int testOwnedBloodMarks(CorpseLifetime lifetime) {
    const auto owned=[lifetime](const auto &mark){return mark.lifetime==lifetime;};
    return int(std::count_if(bloodFloors.begin(),bloodFloors.end(),owned)+
               std::count_if(bloodWalls.begin(),bloodWalls.end(),owned)+
               std::count_if(bloodPools.begin(),bloodPools.end(),owned));
}
#endif

static int footprintImageKey(Contact source,int stage) {
    if(footprint::legacy(source)||(source.material==Material::Blood&&!bloodPalette().empty()))
        return bloodKeyBase+bloodFootHeavy+stage+32*source.tint;
    const int offset=source.material==Material::Water?0:source.material==Material::Mud?3:6;
    return footprint::imageBase+offset+stage;
}

static std::array<std::array<byte,4>,2> footprintRamps;
static bool footprintRampsReady=false;

static const Image *footprintImage(int key,Material material,int stage) {
    const auto found=images.find(key);
    if(found!=images.end())return &found->second;
    if(key>=bloodKeyBase)return &bloodImage(key-bloodKeyBase);
    if(material!=Material::Water&&!footprintRampsReady) {
        int lump=W_CheckNumForName("PLAYPAL");
        if(lump<0||W_LumpLength(lump)<768)return nullptr;
        const auto *palette=(const byte*)W_CacheLumpNum(lump,PU_CACHE);
        constexpr int colors[2][4][3]={
            {{47,32,21},{70,47,29},{94,65,40},{119,84,54}},
            {{45,8,8},{78,13,13},{116,20,18},{151,32,27}}
        };
        for(size_t kind=0;kind<footprintRamps.size();++kind)
        for(size_t shade=0;shade<footprintRamps[kind].size();++shade) {
            int best=INT_MAX;
            for(int i=0;i<256;++i) {
                int error=0;
                for(int c=0;c<3;++c) {
                    int diff=palette[i*3+c]-colors[kind][shade][c];
                    error+=diff*diff;
                }
                if(error<best){best=error;footprintRamps[kind][shade]=byte(i);}
            }
        }
        footprintRampsReady=true;
    }
    const auto &ramp=footprintRamps[material==Material::Mud?0:1];
    std::array<byte,16*32*2> pixels{};
    paintFootprintMask(stage,[&](int x,int y,float shade){
        const size_t i=size_t(y*16+x)*2;
        pixels[i]=material==Material::Water?0:ramp[std::clamp(int(std::lround((shade-.18f)*10.f)),0,3)];
        pixels[i+1]=255;
    });
    return &images.emplace(key,upload(16,32,pixels.data())).first->second;
}

static void buildFootprints(const Uniforms &camera,float now,bool showBlood) {
    if(!settings.accelerated||levelSerial!=r_levelserial)return;
    const bool environmental=environmentalEnabled();
    const uint64_t revision=environmental&&!footprints.empty()?footprintSupportRevision():0;
    footprints.erase(std::remove_if(footprints.begin(),footprints.end(),[&](Footprint &p){
        if(footprint::legacy(p.source)&&!showBlood)return false;
        if(footprint::expired(p.source,now-p.born,p.lifetime))return true;
        if(footprint::legacy(p.source))return false;
        if(!environmental||!materialEnabled(p.source.material)||p.sector<0||p.sector>=numsectors)return true;
        const auto floor=footprintFloor(p.sector);
        if(floor.blocked||floor.material!=Material::None||floor.flat!=p.flat)return true;
        const auto height=sectors[p.sector].floorheight;
        if(height!=p.supportHeight||revision!=p.supportRevision) {
            if(SV_Active()&&!printSupported(p))return true;
            p.supportHeight=height;p.supportRevision=revision;
        }
        return false;
    }),footprints.end());
    for(const auto &p:footprints) {
        if(p.sector<0||p.sector>=numsectors||camera.eye[2]<floorZ(&sectors[p.sector]))continue;
        const float age=now-p.born;
        if(footprint::legacy(p.source)) {
            if(!showBlood||totalkills>=200)continue;
            float wet,dark,spread;
            bloodAge(age,0,3,wet,dark);
            const float wash=rainWash(p.rainExposure,dark,spread);
            if(wash>=0)flatBlood(bloodFootHeavy+p.stage+32*p.source.tint,p.sector,p.x,p.y,
                footprintLength*spread,p.angle,1,p.flip,false,wet,dark,wash,camera);
            continue;
        }
        if(p.source.material==Material::Blood&&!settings.blood)continue;
        const int key=footprintImageKey(p.source,p.stage);
        const Image *image=footprintImage(key,p.source.material,p.stage);
        if(!image)continue;
        float shine=0,dark=1,wash=1-footprint::pigmentCoverage(age,p.lifetime);
        if(p.source.material==Material::Water) {
            // Negative drying multiplier tags the wet decal payload in the world shader.
            shine=footprint::waterShine(p.stage,age,p.lifetime);
            dark=-footprint::waterOpacity(p.stage,age,p.lifetime);
            wash=0;
        } else if(p.source.material==Material::Blood) {
            const float coverage=1.f-rainfx::unit(p.rainExposure/rainfx::washComplete);
            wash=1.f-(1.f-wash)*coverage;
            if(settings.bloodShine)shine=std::max(0.f,1.f-age/3.f);
        }
        emitFloorDecal(*image,batches[key],p.sector,p.x,p.y,footprintLength,p.angle,1,
                       p.flip,false,shine,dark,wash,camera,p.source.material==Material::Blood);
    }
}

// Independent, non-flammable Abyssal Pitch traces; native positions/tic age.
static void buildAbyssalPitch(const Uniforms &camera) {
    if(!settings.ghoulTrail||!settings.abyssalVisuals||bloodPalette().empty())return;
    P_AbyssalVisitPitch(+[](int32_t fx,int32_t fy,int32_t fz,int ticks,unsigned direction,void *opaque){
        const auto &camera=*static_cast<const Uniforms*>(opaque);
        const float x=units(fx),y=units(fy),z=units(fz),age=ticks/float(TICRATE);
        if(std::hypot(x-camera.eye[0],y-camera.eye[1])>1000.f)return;
        const auto *sub=footprintSubsector(x,y);if(!sub||!sub->sector)return;
        const int sector=int(sub->sector-sectors);if(sector<0||sector>=numsectors||suppressHazardFloorBlood(sector)||
            std::abs(floorZ(sub->sector)-z)>2.f||editedSupport(x,y,z)||camera.eye[2]<z)return;
        // Check a small supported footprint before clipping to the original floor.
        for(float dx:{-4.f,4.f})for(float dy:{-4.f,4.f}){
            const auto *q=footprintSubsector(x+dx,y+dy);if(!q||q->sector!=sub->sector||editedSupport(x+dx,y+dy,z))return;
        }
        const float angle=float(double(direction)*(2.0*doomPi/4294967296.0));
        const float wet=settings.bloodShine?std::clamp((45.f-age)/15.f,0.f,1.f):0.f;
        const float wash=std::clamp((age-65.f)/25.f,0.f,1.f);
        flatBlood(bloodFootHeavy+32*LIQUID_TINT_PITCH,sector,x,y,12.f,angle,1.f,false,false,wet,.95f,wash,camera);
    },const_cast<Uniforms*>(&camera));
}
static void buildCorruptedBlood(const Uniforms &camera) {
    if(!settings.bloodySoulLiquid||!settings.abyssalVisuals||!settings.blood||bloodPalette().empty())return;
    P_AbyssalVisitCorruption(+[](int32_t fx,int32_t fy,int32_t fz,int ticks,unsigned direction,void *opaque){
        const auto &camera=*static_cast<const Uniforms*>(opaque);
        const float x=units(fx),y=units(fy),z=units(fz),age=ticks/float(TICRATE);
        if(std::hypot(x-camera.eye[0],y-camera.eye[1])>1000.f)return;
        const auto *sub=footprintSubsector(x,y);if(!sub||!sub->sector)return;
        const int sector=int(sub->sector-sectors);if(sector<0||sector>=numsectors||suppressHazardFloorBlood(sector)||
            std::abs(floorZ(sub->sector)-z)>2.f||editedSupport(x,y,z)||camera.eye[2]<z)return;
        for(float dx:{-4.f,4.f})for(float dy:{-4.f,4.f}){
            const auto *q=footprintSubsector(x+dx,y+dy);if(!q||q->sector!=sub->sector||editedSupport(x+dx,y+dy,z))return;
        }
        const float angle=float(double(direction)*(2.0*doomPi/4294967296.0));
        const float wet=settings.bloodShine?std::clamp((12.f-age)/8.f,0.f,1.f):0.f;
        const float wash=std::clamp((age-20.f)/10.f,0.f,1.f);
        flatBlood(1+int(hash32(uint32_t(fx)^uint32_t(fy))%bloodSplats)+32*LIQUID_TINT_CORRUPTED,sector,x,y,12.f,angle,1.f,false,false,wet,.65f,wash,camera);
    },const_cast<Uniforms*>(&camera));
}
void buildBlood(const Uniforms &camera) {
    buildSevereBlood(camera);
    float now=gameSeconds();
    if(!settings.blood||!horrorDecorEnabled())
        bloodFloors.erase(std::remove_if(bloodFloors.begin(),bloodFloors.end(),[&](const BloodFloor &d){
            return d.decoration&&now<d.born;
        }),bloodFloors.end());
    const bool showBlood=settings.blood&&!bloodPalette().empty();
    const bool showAcid=acidLiquidOn();
    if(!showAcid){acidFloors.clear();acidWalls.clear();}
    checkBloodLevel();
    buildAbyssalPitch(camera);
    buildCorruptedBlood(camera);
    if(!showBlood&&!showAcid) {
        buildFootprints(camera,now,false);
        return;
    }
    if(showBlood) {
    for(auto it=bloodPools.begin();it!=bloodPools.end();) {
        if(suppressHazardFloorBlood(it->sector)) {
            it=bloodPools.erase(it);
            continue;
        }
        const auto &pool=*it++;
        float age=now-pool.born;
        // The pool spreads over four seconds in eight steps.
        float grow=0.3f+0.7f*std::min(1.0f,std::floor(age*2)/8);
        float wet,dark;bloodAge(age,pool.tint==LIQUID_TINT_PITCH?20.f:4.f,pool.tint==LIQUID_TINT_PITCH?25.f:6.f,wet,dark);
        float spread,wash=rainWash(pool.rainExposure,dark,spread);
        if(wash<0)continue;
        flatBlood(bloodPool+32*pool.tint,pool.sector,pool.x,pool.y,pool.size*grow*spread,pool.angle,1,false,false,wet,dark,wash,camera);
    }
    severePools.erase(std::remove_if(severePools.begin(),severePools.end(),
        [&](const BloodPool &pool){return now-pool.born>45.f||suppressHazardFloorBlood(pool.sector);}),severePools.end());
    for(const auto &pool:severePools) {
        const float age=now-pool.born;
        if(age<0||camera.eye[2]<floorZ(&sectors[pool.sector]))continue;
        const float grow=.45f+.55f*std::min(1.f,age*1.5f);
        float wet,dark;bloodAge(age,pool.tint==LIQUID_TINT_PITCH?20.f:2.f,pool.tint==LIQUID_TINT_PITCH?25.f:6.f,wet,dark);
        float spread,wash=rainWash(pool.rainExposure,dark,spread);
        if(wash>=0)flatBlood(bloodPool+32*pool.tint,pool.sector,pool.x,pool.y,
            pool.size*grow*spread,pool.angle,1,false,false,wet,dark,wash,camera);
    }
    } // blood-only pools
    bloodFloors.erase(std::remove_if(bloodFloors.begin(),bloodFloors.end(),[&](const BloodFloor &d){
        const bool remove=now-d.born>180||(!d.ceiling&&suppressHazardFloorBlood(d.sector));
        if(remove&&d.markId)forgetFatalCeilingDrip(d.markId);
        return remove;
    }),bloodFloors.end());
    acidFloors.erase(std::remove_if(acidFloors.begin(),acidFloors.end(),[&](const BloodFloor &d){return now-d.born>25;}),acidFloors.end());
    for(const auto *marks:{&bloodFloors,&acidFloors,&environmentFloors})for(const auto &d:*marks) {
        if(marks==&acidFloors?!showAcid:!showBlood)continue;
        if(marks==&environmentFloors&&!wallBloodEnabled())continue;
        if(now<d.born||(!d.ceiling&&marks!=&acidFloors&&suppressHazardFloorBlood(d.sector)))continue;
        if(d.ceiling?camera.eye[2]>ceilZ(&sectors[d.sector]):camera.eye[2]<floorZ(&sectors[d.sector]))continue; // Back of the flat.
        float wet,dark;const bool pitch=d.variant/32==LIQUID_TINT_PITCH;
        bloodAge(now-d.born,pitch?12.f:0.f,pitch?24.f:3.f,wet,dark);
        float spread,wash=rainWash(d.rainExposure,dark,spread);
        if(wash<0)continue;
        flatBlood(d.variant,d.sector,d.x,d.y,d.size*spread,d.angle,d.stretch,d.flip,d.ceiling,d.ceiling?0:wet,dark,wash,camera,marks!=&acidFloors);
    }
    buildFootprints(camera,now,showBlood);
    // Wall splats stay matte; thin spray doesn't glint believably.
    bloodWalls.erase(std::remove_if(bloodWalls.begin(),bloodWalls.end(),[&](const BloodWall &d){return now-d.born>180;}),bloodWalls.end());
    acidWalls.erase(std::remove_if(acidWalls.begin(),acidWalls.end(),[&](const BloodWall &d){return now-d.born>30;}),acidWalls.end());
    severeWallMarks.erase(std::remove_if(severeWallMarks.begin(),severeWallMarks.end(),
        [&](const BloodWall &d){return now-d.born>45;}),severeWallMarks.end());
    for(const auto *wallMarks:{&bloodWalls,&severeWallMarks,&acidWalls,&environmentWalls})for(const auto &d:*wallMarks) {
        if((wallMarks==&acidWalls&&!showAcid)||(wallMarks!=&acidWalls&&!showBlood))continue;
        if(now<d.born)continue;
        const bool environment=wallMarks==&environmentWalls;
        if(environment&&!wallBloodEnabled())continue;
        WallSpan span;
        if(!(environment?wallAmbienceSpan({d.line,d.side,d.section},span):wallSpan(lines[d.line],d.side,d.section,span)))continue;
        if(environment&&(span.texture!=d.texture||
           sides[lines[d.line].sidenum[d.side]].textureoffset!=d.offset))continue;
        float ex=span.b.x-span.a.x,ey=span.b.y-span.a.y,len=std::hypot(ex,ey);
        if(len<1||ex*(camera.eye[1]-span.a.y)-ey*(camera.eye[0]-span.a.x)>0)continue; // Back of the wall.
        const Image &image=bloodImage(d.variant);
        float zc=span.anchor+d.dz,h=d.size*0.5f,hu=h*d.stretch*image.width/std::max(1,image.height);
        if((wallMarks==&acidWalls||environment)&&SV_Active()) {
            float px=span.a.x+ex*d.along/len,py=span.a.y+ey*d.along/len;
            if(SV_Edited(px,py,zc)||SV_Edited(px+ey/len,py-ex/len,zc)||SV_Edited(px-ey/len,py+ex/len,zc))continue;
        }
        float u0=std::max(0.0f,d.along-hu),u1=std::min(len,d.along+hu),z0=std::max(span.bottom,zc-h),z1=std::min(span.top,zc+h);
        if(u1<=u0||z1<=z0)continue;
        const WallHit wallHit={d.line,d.side,d.section};
        if(d.thickDeposit&&d.texture!=span.texture)continue;
        if(d.thickDeposit) {
            bool supported=goreWallSupport(wallHit,span,d.along,zc);
            for(float u:{u0,u1})for(float z:{z0,z1})supported=supported&&goreWallSupport(wallHit,span,u,z);
            if(!supported)continue;
        }
        float wet,dark;const bool pitch=d.variant/32==LIQUID_TINT_PITCH;
        bloodAge(now-d.born,pitch?12.f:0.f,pitch?24.f:3.f,wet,dark);
        float wallWet=(pitch||(d.thickDeposit&&horrorGoreEnabled(settings)&&settings.goreWetDeposits&&settings.goreWallBlood))&&settings.bloodShine?
            .35f*std::clamp(wet,0.f,1.f):0.f;
        const line_t &line=lines[d.line];const sector_t *front=sides[line.sidenum[d.side]].sector;
        float spread,wash=rainWash(d.rainExposure,dark,spread);
        if(wash<0)continue;
        float light=lighting(front);
        if(std::abs(ey)<0.01f)light=std::max(0.1f,light-0.04f);
        if(std::abs(ex)<0.01f)light=std::min(1.0f,light+0.04f);
        float tx=ex/len,ty=ey/len,lift=decalLift(span.a.x+tx*d.along,span.a.y+ty*d.along,camera)+0.25f,nx=ty*lift,ny=-tx*lift;
        unsigned mode=MODE_BLOOD|sectorMode(front);
        auto vertex=[&](float u,float z,float s,float t) {
            Vertex v={span.a.x+tx*u+nx,span.a.y+ty*u+ny,z,s,t,light,mode,wallWet,dark,wash};
            if(wallMarks!=&acidWalls)v.lampTint=d.variant/32==LIQUID_TINT_PITCH?SPECTRAL_PITCH_TAG:SPECTRAL_BLOOD_TAG;
            bakeWallCoordinates(line,d.side,u,v);
            return v;
        };
        auto texU=[&](float u){float t=(u-(d.along-hu))/(2*hu);return (d.flip?1-t:t)*image.width;};
        auto texV=[&](float z){return ((zc+h)-z)/(2*h)*image.height;};
        quad(batches[bloodKeyBase+d.variant],vertex(u0,z1,texU(u0),texV(z1)),vertex(u1,z1,texU(u1),texV(z1)),
             vertex(u1,z0,texU(u1),texV(z0)),vertex(u0,z0,texU(u0),texV(z0)));
        // Drips run down from the splat's lower half over three seconds,
        // slowing, in four-tic steps: the bead leads, the run follows.
        const Image &drip=bloodImage(bloodDrip+(d.variant/32)*32);
        for(int n=0;n<d.drips;++n) {
            float age=std::floor((now-d.born-0.3f)*TICRATE/4)*4/TICRATE;
            if(age<=0)continue;
            float length=std::round(d.dripLength[n]*doom_liquid::runoffGrowth(pitch?age*.5f:age)),u=d.along+d.dripU[n];
            float top=zc-h*0.35f;
            float width=environment?1.2f:float(drip.width);
            const int shape=d.variant%32;
            const bool authored=settings.bloodBcont&&d.variant/32!=LIQUID_TINT_ACID&&shape>=1&&shape<=bloodSplats;
            if(authored&&h>0.f&&hu>0.f) {
                // Locate a precomputed opaque texel near the original drip
                // column, respecting the decal's actual flip and clipping.
                const int column=std::clamp(int(texU(u)),0,31);
                const auto anchor=doom_bcont::worldAnchors[shape-1][column];
                const float a=(anchor.x+.5f)/32.f;
                const float center=d.along-hu+2*hu*(d.flip?1.f-a:a);
                top=zc+h-2*h*(anchor.y+.5f)/32.f;
                if(center<u0||center>u1||top<z0||top>z1)continue;
                u=center-width*.5f;
                if(u<0.f||u+width>len)continue;
            }
            float bottom=std::max(span.bottom,top-length);
            if(length<1||top<=bottom||u<0.5f||u>len-1.5f)continue;
            float shown=std::min((float)drip.height,top-bottom);
            if(environment&&!authored)u+=.9f;
            float texWidth=float(drip.width);
            if(d.thickDeposit) {
                top=std::min(top,span.top);
                width=std::min(width,len-u);
                if(top<=bottom||width<=0.f||!goreWallSupport(wallHit,span,u,bottom)||
                   !goreWallSupport(wallHit,span,u+width,(top+bottom)*.5f))continue;
                shown=std::min((float)drip.height,top-bottom);
                texWidth=width;
            }
            quad(batches[bloodKeyBase+bloodDrip+(d.variant/32)*32],vertex(u,top,0,drip.height-shown),vertex(u+width,top,texWidth,drip.height-shown),
                 vertex(u+width,bottom,texWidth,(float)drip.height),vertex(u,bottom,0,(float)drip.height));
        }
    }
    buildSpray(camera);
}
void bloodShutdown() {
    washTic=corpsePoolTic=-1;
    footprintRampsReady=false;
    clearWallAmbienceBlood();
    resetFootprints();
    severeBursts={};severeLevel=~0u;
    severeWallMarks.clear();
    severePools.clear();
    bloodFloors.clear();bloodWalls.clear();acidFloors.clear();acidWalls.clear();bloodPools.clear();pooledCorpses.clear();bloodShades.clear();bloodShadesLoaded=false;
    sprayShutdown();
}
} // namespace doom3d

#ifdef DOOM_TEST_DRIVER
extern "C" int I_TestAcidWallMarks() {return int(doom3d::acidWalls.size());}
extern "C" int I_TestAcidWallDrips() {int count=0;for(const auto &d:doom3d::acidWalls)count+=d.drips;return count;}
extern "C" int I_TestAcidFloorMarks() {return int(doom3d::acidFloors.size());}
extern "C" int I_TestSevereWallMarks() {return int(doom3d::severeWallMarks.size());}
extern "C" int I_TestSeverePools() {return int(doom3d::severePools.size());}
extern "C" int I_TestCombatBloodWalls(int *out,int capacity) {
    int count=(int)doom3d::bloodWalls.size();
    for(int i=0;i<std::min(count,capacity);++i)out[i]=doom3d::bloodWalls[count-std::min(count,capacity)+i].line;
    return count;
}
#endif
