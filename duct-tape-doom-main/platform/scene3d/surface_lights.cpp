/* Light from glowing wall and floor textures, grouped into tiles that
   see each other. */
#include "internal.h"
#include "../../linuxdoom-1.10/p_special_items.h"
#include "../material_light_coverage.h"
#include "wall_emission_history.h"
#include <tuple>
extern "C" {
}

namespace doom3d {
std::vector<SurfaceLight> surfaceLights;
static std::vector<SurfaceLight> switchLights;
// Signal LEDs pulse independently of sector flicker; never bake their light.
static std::vector<SurfaceLight> signalLights;
static std::vector<SurfaceLight> artworkLiveLights;
float surfaceEye[3];
// Individual physical sources, never merged light centroids. Reset at each world build.
static std::vector<doom_lens::Source> lensCandidates;
static std::array<doom_lens::Key,doom_lens::slots-1> lastLensKeys{};
static size_t lastLensCount=0;
float lensWallEligibility(const Image &image) {
    if(image.switchIndicator||image.liquidEmitter||image.leaded)return 0.f;
    if(image.lensNamedFixture)return .85f;
    float weight=doom_lens::eligibility(image.lightMaterial,image.emissionCoverage);
    // Mixed artwork: a qualified region is not vetoed by its parent kind.
    weight=std::max(weight,image.lensRegionWeight);
    return weight;
}
static void recordLensSource(const SurfaceLight &light,const Image &image,doom_material_light::Kind kind,int sector) {
    if(!settings.lensFlare||!settings.emissiveLensFlare||!settings.lensArchitecture||image.switchIndicator||image.liquidEmitter||image.leaded||
       light.shine<=0.f||lensCandidates.size()>=4096)return;
    const float weight=doom_lens::eligibility(kind,image.emissionCoverage);
    if(weight<=0.f)return;
    std::array<float,3> pos={light.x,light.y,light.z};
    // Environmental emitters are offset from their surfaces; project the actual artwork.
    if(light.key[0]==0&&sector>=0&&sector<numsectors)
        pos[2]=sectorHeight(&sectors[sector],light.facing==1);
    else if(light.key[0]==1&&light.key[1]>=0&&light.key[1]<numlines) {
        const auto &line=lines[light.key[1]];
        const float dx=units(line.dx),dy=units(line.dy),len=std::hypot(dx,dy);
        const float side=light.key[2]? -1.f:1.f;
        if(len>0.f){pos[0]-=side*dy/len*DOOM_PANEL_OFFSET;pos[1]+=side*dx/len*DOOM_PANEL_OFFSET;
            if(side*(dy*(surfaceEye[0]-pos[0])-dx*(surfaceEye[1]-pos[1]))<0.f)return;}
    }
    const float dx=pos[0]-surfaceEye[0],dy=pos[1]-surfaceEye[1],dz=pos[2]-surfaceEye[2];
    if(dx*dx+dy*dy+dz*dz>1024.f*1024.f)return;
    // The optical mask measures visible emission. Do not attenuate by the
    // unrelated environmental light radius, crowding or sector light level.
    lensCandidates.push_back({light.key,pos,weight,1.f,false,2.5f});
}
static size_t artworkSourceCount=0;
static bool artworkLimitReported=false;
static std::unordered_map<SurfaceLightKey,int,SurfaceLightKeyHash> surfaceGroups; // Lookup only; tile grouping order is explicit.
SurfaceLightSelection surfaceSelection;
uint64_t surfaceLightTime;
struct FlatLightSample { Point point; int u,v,component=0;float fraction=1;int bulb=-1; };
static std::map<std::tuple<int,int,bool,bool>,std::vector<FlatLightSample>> flatLightSamples;
static constexpr size_t flatCoverageLimit=4*1024*1024;
static size_t flatCoverageBudget=flatCoverageLimit;
static bool clippedWallLimitReported=false;
static std::vector<std::array<int,3>> wallMaterials;
static std::vector<std::array<int,2>> flatMaterials;
#ifdef DOOM_TEST_DRIVER
struct MaterialAudit {
    size_t surfaces=0,logical=0,off=0,clipped=0,destroyed=0;
};
static std::map<const Image *,MaterialAudit> auditedMaterials;
static bool auditMaterials=false;
static unsigned auditedLevel=~0u;
struct MaterialAuditFrame {
    ~MaterialAuditFrame() {
        if(!auditMaterials)return;
        size_t areaPieces=0,live=0,fog=0;
        for(const auto &area:bakeAreas)areaPieces+=area.pieces.size();
        for(unsigned i=0;i<flashes.count;++i) {
            fog+=fogOnly[i];
            live+=!fogOnly[i]&&lightKinds[i]==I_RENDER3D_LIGHT_SURFACE;
        }
        std::map<std::pair<bool,std::string>,std::pair<const Image *,MaterialAudit>> ordered;
        for(const auto &[key,image]:images) {
            const auto found=auditedMaterials.find(&image);
            if(found==auditedMaterials.end())continue;
            char name[9]={};
            if(key>=0)R_TextureName(key,name);
            else memcpy(name,lumpinfo[-1-key].name,8);
            ordered[{key<0,name}]={&image,found->second};
        }
        for(const auto &[name,entry]:ordered) {
            const auto &[image,counts]=entry;
            int rule=Game_GlowKind(name.second.c_str(),name.first);
            if(rule==DOOM_EMISSIVE_NONE&&!image->switchIndicator&&!image->emissionWeight&&!image->explicitEmissionHash)continue;
            fprintf(stderr,"Material audit %s %s kind %u coverage %.6f surfaces %zu logical %zu off %zu clipped %zu destroyed %zu\n",
                name.first?"flat":"wall",name.second.c_str(),unsigned(image->lightMaterial),image->emissionCoverage,
                counts.surfaces,counts.logical,counts.off,counts.clipped,counts.destroyed);
        }
        fprintf(stderr,"Material audit totals preset %d bake_only %d logical %zu switch %zu static %zu areas %zu pieces %zu slots %zu live %zu fog %zu\n",
            effectiveLightingModel(settings),bakeOnlyActive,surfaceLights.size(),switchLights.size(),bakeSources.size(),
            bakeAreas.size(),areaPieces,surfaceSelection.slots.size(),live,fog);
        auditMaterials=false;auditedLevel=r_levelserial;
    }
};
#endif
// Pixel integration depends only on the translated material and its clipped
// texture coordinates. Retain one entry per wall side/span, bounded by map size.
struct WallEmissionIntegral {
    int texture=-1;uint64_t mask=0;std::array<float,4> bounds{};
    double weight=0,centerU=0,centerV=0;
};
static std::vector<std::array<WallEmissionIntegral,8>> wallEmissionIntegrals;
struct WallPointSample {int u,v;float atU,atV,extent,coverage;};
struct WallPoints {
    int texture=-1;uint64_t mask=0;std::array<float,4> bounds{};
    std::vector<WallPointSample> points;
};
static std::unordered_map<size_t,WallPoints> wallPointSamples;
// Keep the original current-entry caches; retain additional animation states
// only within fixed per-level entry and payload budgets. Map-node and entry
// metadata are separately bounded by the entry limits.
struct IntegralPayload {size_t operator()(const WallEmissionIntegral &) const {return 0;}};
struct PointPayload {size_t operator()(const WallPoints &p) const {return p.points.capacity()*sizeof(WallPointSample);}};
static doom_wall_emission::History<WallEmissionIntegral,IntegralPayload> integralHistory(8192,0);
static doom_wall_emission::History<WallPoints,PointPayload> pointHistory(8192,16*1024*1024);

static bool animatedWallTransition(int texture,int previous,const std::array<float,4> &bounds,
                                  const std::array<float,4> &previousBounds) {
    if(previous<0||previous==texture||bounds!=previousBounds)return false;
    static const bool disabled=M_CheckParm((char*)"-nowallemissionhistory")!=0;
    if(disabled)return false;
    int next;
    return P_PicAnimationNext(true,texture,&next)>0;
}
struct CoverageTrace {
    unsigned flatMisses=0,pointMisses=0,pointRestores=0,integralMisses=0,integralRestores=0;
    uint64_t flatNs=0,pointNs=0,integralNs=0;
};
static bool coverageTracing=false;
static CoverageTrace coverageTrace;

static std::vector<SurfaceLight> mergeInputs,mergeResult;
static std::vector<size_t> mergeMembership;
static std::vector<float> mergeWeights;
static int mergeLightingModel=doom_lighting_model::Enhanced;
static bool lastMergeHit=false;
static bool sameSurface(const SurfaceLight &a,const SurfaceLight &b,bool shine=true) {
    return a.key==b.key&&a.x==b.x&&a.y==b.y&&a.z==b.z&&a.radius==b.radius&&a.strength==b.strength&&
        a.color==b.color&&a.facing==b.facing&&a.extent==b.extent&&a.group==b.group&&a.flickerSector==b.flickerSector&&
        a.radiusLimit==b.radiusLimit&&a.artworkRegion==b.artworkRegion&&a.animation==b.animation&&
        a.downlightCosine==b.downlightCosine&&a.bulb==b.bulb&&(!shine||a.shine==b.shine);
}


// A wall light's normal from its merge group (facing 2+ the normal's
// octant), for doom_panel_emission; flat lights have none.
std::array<float,2> panelNormal(const SurfaceLight &light) {
    if(light.facing<2)return {0,0};
    float angle=(light.facing-2)*(float)(M_PI/4);
    return {std::cos(angle),std::sin(angle)};
}
static std::array<float,4> surfaceDirection(const SurfaceLight &light) {
    if(light.downlightCosine>0.f)return {0.f,0.f,-1.f,1.f+light.downlightCosine};
    const auto normal=panelNormal(light);
    return {std::min(light.extent,light.radius),normal[0],normal[1],0.f};
}
// Visibility groups of emissive tiles (SurfaceLight::group), per level: in
// each merge cell, a tile joins the first group whose first tile it sees
// along a bake ray, else starts its own. Cells are regrouped whenever a tile
// first appears (a moving door reshapes its wall pieces); the bake map's
// heights at that moment decide.
static bool tileSees(const SurfaceLight &a,const SurfaceLight &b) {
    float d[3]={b.x-a.x,b.y-a.y,b.z-a.z},length=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
    if(length<1)return true;
    for(float &c:d)c/=length;
    int sector=(int)(R_PointInSubsector((fixed_t)(a.x*FRACUNIT),(fixed_t)(a.y*FRACUNIT))->sector-sectors);
    return traceRay(bakeMap,sector,a.x,a.y,a.z,d,length-0.5f,SkyCeiling::open);
}
static void groupSurfaceLights(std::vector<SurfaceLight> &tiles) {
    if(bakeMap.sectors.size()!=(size_t)numsectors)return;
    std::set<SurfaceLightKey> stale;
    for(auto &tile:tiles) {
        if(tile.artworkRegion||tile.downlightCosine>0.f)continue;
        auto known=surfaceGroups.find(tile.key);
        if(known!=surfaceGroups.end())tile.group=known->second;
        else {tile.group=0;stale.insert(surfaceCell(tile));}
    }
    if(stale.empty())return;
    std::map<SurfaceLightKey,std::vector<SurfaceLight*>> cells;
    for(auto &tile:tiles) {
        if(tile.artworkRegion||tile.downlightCosine>0.f)continue;
        SurfaceLight plain=tile;plain.group=0;
        SurfaceLightKey cell=surfaceCell(plain);
        if(stale.count(cell))cells[cell].push_back(&tile);
    }
    for(auto &entry:cells) {
        auto &members=entry.second;
        std::sort(members.begin(),members.end(),[](const SurfaceLight *a,const SurfaceLight *b){return a->key<b->key;});
        std::vector<const SurfaceLight*> seeds;
        std::vector<std::array<float,4>> sums; // Each group's weighted position sum and weight.
        auto centerOf=[](const SurfaceLight &like,const std::array<float,4> &sum) {
            SurfaceLight center=like;center.x=sum[0]/sum[3];center.y=sum[1]/sum[3];center.z=sum[2]/sum[3];
            return center;
        };
        // A tile joins the first group whose first tile it sees; strict, it
        // also needs the group's center with it added in view of both.
        auto seed=[&](const std::vector<SurfaceLight*> &tiles,size_t first,bool strict) {
            for(SurfaceLight *tile:tiles) {
                float w=std::max(tile->strength,0.001f);
                std::array<float,4> own={tile->x*w,tile->y*w,tile->z*w,w};
                int group=-1;
                for(size_t n=first;n<seeds.size()&&group<0;++n) {
                    if(!tileSees(*tile,*seeds[n]))continue;
                    if(strict) {
                        std::array<float,4> with=sums[n];for(int c=0;c<4;++c)with[c]+=own[c];
                        SurfaceLight center=centerOf(*tile,with);
                        if(!tileSees(*tile,center)||!tileSees(*seeds[n],center))continue;
                    }
                    group=(int)n;
                }
                if(group<0) {group=(int)seeds.size();seeds.push_back(tile);sums.push_back({});}
                for(int c=0;c<4;++c)sums[group][c]+=own[c];
                tile->group=group;
            }
        };
        seed(members,0,false);
        // The merged light stands at its group's weighted center (as in
        // mergeSurfaceLights); tiles that cannot see it, around a corner of
        // an odd-shaped room or pool, regroup strictly among themselves, and
        // any still cut off stand alone.
        for(int pass=0;pass<6;++pass) {
            std::vector<SurfaceLight*> cut;
            for(SurfaceLight *tile:members)
                if(!tileSees(*tile,centerOf(*tile,sums[tile->group])))cut.push_back(tile);
            if(cut.empty())break;
            for(SurfaceLight *tile:cut) {
                float w=std::max(tile->strength,0.001f);
                auto &sum=sums[tile->group];sum[0]-=tile->x*w;sum[1]-=tile->y*w;sum[2]-=tile->z*w;sum[3]-=w;
            }
            if(pass<3)seed(cut,seeds.size(),true);
            else for(SurfaceLight *tile:cut) {
                float w=std::max(tile->strength,0.001f);
                tile->group=(int)seeds.size();seeds.push_back(tile);sums.push_back({tile->x*w,tile->y*w,tile->z*w,w});
            }
        }
        for(const SurfaceLight *tile:members)surfaceGroups[tile->key]=tile->group;
    }
}
SurfaceLightKey surfaceCellOf(const SurfaceLight &tile) {
    if(tile.artworkRegion||tile.downlightCosine>0.f)return surfaceCell(tile);
    SurfaceLight grouped=tile;
    auto known=surfaceGroups.find(tile.key);
    grouped.group=known!=surfaceGroups.end()?known->second:0;
    return surfaceCell(grouped);
}
// Merged emissive lights, kept apart where walls divide their tiles.
std::vector<SurfaceLight> mergedSurfaceLights(std::vector<SurfaceLight> tiles) {
    const int model=effectiveLightingModel(settings);
    if(mergeLightingModel!=model) {
        // Visibility groups depend on the strength-weighted center.
        mergeLightingModel=model;
        surfaceGroups.clear();mergeResult.clear();surfaceSelection.clear();
    }
    bool hit=tiles.size()==mergeInputs.size()&&!mergeResult.empty();
    if(hit)for(size_t i=0;i<tiles.size();++i)if(!sameSurface(tiles[i],mergeInputs[i],false)){hit=false;break;}
    lastMergeHit=hit;
    if(!hit) {
        mergeInputs=tiles;
        groupSurfaceLights(tiles);mergeResult=mergeSurfaceLights<true>(tiles);
        mergeMembership.resize(tiles.size());mergeWeights.assign(mergeResult.size(),0);
        std::unordered_map<SurfaceLightKey,size_t,SurfaceLightKeyHash> indices;indices.reserve(mergeResult.size());
        for(size_t i=0;i<mergeResult.size();++i)indices.emplace(mergeResult[i].key,i);
        for(size_t i=0;i<tiles.size();++i) {
            auto key=surfaceCell(tiles[i]);
            size_t group=indices.at(key);mergeMembership[i]=group;
            mergeWeights[group]+=std::max(tiles[i].strength,0.001f);
        }
    } else {
        // Flicker is live. Sum in the original tile order with the same float
        // arithmetic; only unchanged positions/grouping/extent are reused.
        for(auto &light:mergeResult)light.shine=0;
        for(size_t i=0;i<tiles.size();++i)mergeResult[mergeMembership[i]].shine+=tiles[i].shine*std::max(tiles[i].strength,0.001f);
        for(size_t i=0;i<mergeResult.size();++i)mergeResult[i].shine/=mergeWeights[i];
    }
    if(M_CheckParm((char*)"-verifysurfacecache")) {
        groupSurfaceLights(tiles);auto fresh=mergeSurfaceLights(tiles);
        if(fresh.size()!=mergeResult.size())I_Error((char*)"Cached surface light count differs");
        for(size_t i=0;i<fresh.size();++i)if(!sameSurface(fresh[i],mergeResult[i]))I_Error((char*)"Cached surface light merge differs");
    }
    auto result=mergeResult;
    if(settings.performanceTrace&&settings.performanceTraceDetail)
        for(size_t i=0;i<tiles.size();++i)result[mergeMembership[i]].origin.merge(tiles[i].origin);
    return result;
}
// How strongly a sector's glowing textures light, from its light level:
// the mapper's stand-in for the strength of its lamps. The old 35% minimum
// made a lamp in a very dim sector almost half strength even at level 144.
// Keep a small 8% local contribution so emissive fixtures are visible in
// dark rooms without letting them flood neighboring metal. Approximate
// strengths: 96: 8%, 144: 25%, 160: 38%, 192: 76%, 208+: 100%.
// Flickering sectors
// count at their peak (their light thinker's maxlight), read once per level
// with the low they drop to, so a save loaded mid-flicker lights like a
// fresh start.
struct LampRange { int low,peak; bool flickers,smooth,lamps; };
static std::vector<LampRange> lampRanges;
// A glowing texture other than a screen: a lamp the sector's swing is for.
static bool isLamp(const Image &image) {return image.emissionWeight>0&&image.screens.empty()&&
    image.lightMaterial!=doom_material_light::Kind::Signal;}
// Whether a flickering sector shows a lamp texture: on its floor or
// ceiling, or on the wall sections of its sides as the map starts.
static void findLamps() {
    for(int i=0;i<numsectors;++i)for(int ceiling=0;ceiling<2;++ceiling) {
        int flat=ceiling?sectors[i].ceilingpic:sectors[i].floorpic;
        if(lampRanges[i].flickers&&flat!=skyflatnum&&isLamp(lumpImage(firstflat+flattranslation[flat],true)))lampRanges[i].lamps=true;
    }
    for(int i=0;i<numlines;++i)for(int side=0;side<2;++side) {
        if(lines[i].sidenum[side]<0)continue;
        const side_t &s=sides[lines[i].sidenum[side]];
        int index=int(s.sector-sectors);
        if(!lampRanges[index].flickers||lampRanges[index].lamps)continue;
        const sector_t *back=lines[i].sidenum[side^1]>=0?sides[lines[i].sidenum[side^1]].sector:nullptr;
        int shown[3]={s.midtexture,
                      back&&back->ceilingheight<s.sector->ceilingheight?s.toptexture:0,
                      back&&back->floorheight>s.sector->floorheight?s.bottomtexture:0};
        for(int tex:shown)if(tex>0&&isLamp(wallImage(texturetranslation[tex])))lampRanges[index].lamps=true;
    }
}
static void readLampRanges() {
    if(lampRanges.size()==(size_t)numsectors)return;
    lampRanges.resize(numsectors);
    for(int i=0;i<numsectors;++i)lampRanges[i]={sectors[i].lightlevel,sectors[i].lightlevel,false,false,false};
    Game_LightSwings([](int sector,int low,int high,int smooth,void*) {
        if(sector<0||sector>=numsectors)return;
        LampRange &range=lampRanges[sector];
        range={low,std::max(range.peak,high),true,smooth!=0,false};
    },nullptr);
    findLamps();
}
static std::array<float,3> emissionDensity={};
// Count emitting texels over actual map surface area, rather than texture
// dimensions: a small repeating texture can cover a whole cavern.
void measureEmissionDensity() {
    double total=0,sum[3]={};
    auto add=[&](const Image &image,double area) {
        if(area<=0)return;
        total+=area;
        for(int c=0;c<3;++c)sum[c]+=area*image.emissionCoverage*image.emissionColor[c];
    };
    for(size_t i=0;i<floors.size();++i) {
        const auto &poly=floors[i];double area=0;
        for(size_t n=0;n<poly.size();++n) {const auto &a=poly[n],&b=poly[(n+1)%poly.size()];area+=(double)a.x*b.y-(double)b.x*a.y;}
        const auto &s=*subsectors[i].sector;
        for(int pic:{s.floorpic,s.ceilingpic})if(pic!=skyflatnum)add(lumpImage(firstflat+flattranslation[pic],true),std::abs(area)*0.5);
    }
    for(int i=0;i<numlines;++i)for(int side=0;side<2;++side) {
        const auto &line=lines[i];if(line.sidenum[side]<0)continue;
        const auto &s=sides[line.sidenum[side]];const auto *other=side?line.frontsector:line.backsector;
        float floor=units(s.sector->floorheight),ceiling=units(s.sector->ceilingheight);
        double width=std::hypot(units(line.v2->x)-units(line.v1->x),units(line.v2->y)-units(line.v1->y));
        auto wall=[&](int pic,float height){if(pic>0&&height>0)add(wallImage(texturetranslation[pic]),width*height);};
        if(!other)wall(s.midtexture,ceiling-floor);
        else {
            wall(s.bottomtexture,std::min(ceiling,units(other->floorheight))-floor);
            if(s.sector->ceilingpic!=skyflatnum||other->ceilingpic!=skyflatnum)wall(s.toptexture,ceiling-std::max(floor,units(other->ceilingheight)));
            if(s.midtexture>0)wall(s.midtexture,std::min({ceiling,units(other->ceilingheight),floor+(float)wallImage(texturetranslation[s.midtexture]).height})-std::max(floor,units(other->floorheight)));
        }
    }
    for(int c=0;c<3;++c)emissionDensity[c]=total>0?(float)(sum[c]/total):0;
    fprintf(stderr,"3D emissive coverage: RGB %.3f %.3f %.3f of map surface area.\n",emissionDensity[0],emissionDensity[1],emissionDensity[2]);
}
float materialEmissionGain(const Image &image) {
    // Use the fixture's hue: red-dominated maps do not dim blue key lamps.
    return emissionCoverageGain(emissionDensity.data(),image.emissionColor.data(),image.liquidEmitter);
}
static float lampLevel(int sector) {
    readLampRanges();
    if(sector<0||sector>=numsectors)return 1;
    // The material's emissive texels are lit separately in world.frag;
    // this factor controls the light cast into the environment, not the texels.
    return doom_lighting_model::fixtureOutput(lampRanges[sector].peak,effectiveLightingModel(settings));
}
// Lamps in a flickering sector follow it. Blinking and strobing sectors
// switch them, as a shot-out lamp sputters: out while the sector stands in
// the lower half of its swing, their glowing texels dead (addBrokenWall,
// addBrokenFlat). MAP02's strips strobing between 128 and 144 stay out and
// flash on for 5 tics in 40. Glowing and fire-flickering sectors fade them
// with their swing instead, glow and all (lampGlow): E1M2's armor alcove
// (sector 28) pulses. Their baked light follows by flicker group
// (assignLampGroups), and the sector itself keeps its low (lampLightLevel).
// The swing is the lamps' and not the room's power: screens beside them
// stay on. A sector whose only glowing textures are screens was drawn for
// them, so there the screens are what flickers.
bool lampFlickers(int sector) {
    readLampRanges();
    return sector>=0&&sector<numsectors&&lampRanges[sector].flickers;
}
bool lampFlickers(int sector,const Image &image) {
    return lampFlickers(sector)&&(image.screens.empty()||!lampRanges[sector].lamps);
}
float lampShine(int sector) {
    if(!lampFlickers(sector))return 1;
    const LampRange &range=lampRanges[sector];
    int now=sectors[sector].lightlevel;
    if(range.smooth)return std::clamp((now-range.low)/(float)(range.peak-range.low),0.0f,1.0f);
    return now*2<range.low+range.peak?0.0f:1.0f;
}
bool lampOut(int sector,const Image &image) {return lampFlickers(sector,image)&&!lampRanges[sector].smooth&&lampShine(sector)<=0;}
int lampLightLevel(const sector_t *sector) {
    int index=int(sector-sectors);
    if(!lampGroupSector(index))return sector->lightlevel;
    return std::min<int>(sector->lightlevel,lampRanges[index].low);
}
void lampGlow(std::vector<Vertex> &out,size_t first,const sector_t *sector,const Image &image) {
    int index=int(sector-sectors);
    float shine=materialEmissionGain(image)*image.emissionScale;
    if(lampFlickers(index,image)&&lampRanges[index].smooth)shine*=lampShine(index);
    if(shine>=1)return;
    unsigned alpha=(unsigned)std::lround(shine*255);
    for(size_t n=first;n<out.size();++n)out[n].lampTint=(out[n].lampTint&0xFFFFFFu)|alpha<<24;
}
static void surfaceLight(const SurfaceLightKey &key,int sector,float x,float y,float z,const Image &image,int material,int facing,float radius=224,float extent=0,
                         float crowd=1,float coverage=1,int bulb=-1) {
    const bool sourceDriven=sourceDrivenLighting(settings);
    if(!settings.emissive||image.emissionWeight==0)return;
    if(sourceDriven?fixtureShotOut(key):tileDark(key)) {
#ifdef DOOM_TEST_DRIVER
        if(auditMaterials)++auditedMaterials[&image].destroyed;
#endif
        return;
    }
    // Lamps too dim to light stay listed (strength 0), and so do lamps
    // switched off: shots still find them.
    SurfaceLight light={key,x,y,z,radius,1.65f*image.emissionWeight*lampLevel(sector)*crowd*coverage,image.emissionColor,facing,extent};
    if(settings.performanceTrace&&settings.performanceTraceDetail)
        light.origin={material,sector,key[0]==1?key[1]:-1,key[0]==1?key[2]:-1,1};
    if(bulb>=0) {
        const float height=ceilZ(&sectors[sector])-floorZ(&sectors[sector]);
        light.downlightCosine=.8660254f; // 30-degree outer half-angle. The existing cone falloff softens the trim.
        light.bulb=bulb;
        light.radius=std::clamp(height*1.65f,64.f,320.f);
        light.radiusLimit=light.radius;
        light.strength=.30f*(.25f+.75f*lampLevel(sector))*std::min(1.f,128.f/height)*coverage;
        light.color={1.f,.23f,.15f};
        if(lampFlickers(sector,image)){light.flickerSector=sector;light.shine=lampShine(sector);}
        surfaceLights.push_back(light);
        recordLensSource(light,image,image.lightMaterial,sector);
        return;
    }
    if(image.switchIndicator) {
        // Switches change state dynamically and must not enter the static
        // bake. Unlike the old fixed 1.2 light, their contribution follows
        // the actual lit area, sector brightness, and emitter crowding.
        // Keep a compact halo without painting nearby walls a solid color.
        light.radius=88;
        light.strength=std::min(.30f,1.15f*image.emissionWeight*
            (.25f+.75f*lampLevel(sector))*crowd*coverage);
        light.extent=0;
        light.strength*=image.emissionScale;
        switchLights.push_back(light);
#ifdef DOOM_TEST_DRIVER
        if(auditMaterials)++auditedMaterials[&image].logical;
#endif
        return;
    }
    const auto profile=doom_material_light::artworkProfile(image.lightMaterial);
    if(image.adaptiveEmission!=DOOM_ADAPTIVE_NONE) {
        // Never inherit the legacy minimum emission weight for tiny inferred
        // indicators. The same bounded nominal power feeds live and baked lights.
        const int peak=sector>=0&&sector<numsectors?lampRanges[sector].peak:255;
        const bool ceiling=key[0]==0&&key[2]==1;
        light.strength=doom_material_light::adaptiveStrength(image.adaptiveEmission,
            image.emissionCoverage,peak,effectiveLightingModel(settings),crowd,coverage,ceiling);
        light.radius=std::min(radius,doom_material_light::adaptiveRadius(image.adaptiveEmission,ceiling));
        light.radiusLimit=light.radius;
        light.extent=std::min(light.extent,light.radius);
        if(!doom_material_light::canEmit(light.strength,light.radius))return;
    } else if(profile.radius>0.f) {
        light.strength=1.65f*image.emissionWeight*
            std::max(lampLevel(sector),profile.minimumFixtureOutput)*
            profile.power*crowd*coverage;
        light.radius=doom_material_light::sourceRadius(radius,image.lightMaterial,sourceDriven);
        light.radiusLimit=light.radius;
        if(image.lightMaterial==doom_material_light::Kind::Signal)light.extent=0;
        if(!doom_material_light::canEmit(light.strength,light.radius))return;
    } else if(sourceDriven) {
        light.radius=doom_material_light::sourceRadius(radius,image.lightMaterial,true);
        if(light.radius<radius)light.radiusLimit=light.radius;
        if(!doom_material_light::canEmit(light.strength,light.radius))return;
    }
    if(lampFlickers(sector,image)) {light.flickerSector=sector;light.shine=lampShine(sector);}
    // Report at most 16 distinct signal sources per level, only on request.
    if(image.lightMaterial==doom_material_light::Kind::Signal&&M_CheckParm((char*)"-signalsourceaudit")) {
        static unsigned auditLevel=~0u;
        static std::set<SurfaceLightKey> reported;
        if(auditLevel!=r_levelserial) {auditLevel=r_levelserial;reported.clear();}
        if(reported.size()<16&&reported.insert(key).second) {
            fprintf(stderr,"Signal source: material=%d sector=%d line=%d xyz=(%.1f,%.1f,%.1f) radius=%.1f strength=%.4f shine=%.3f coverage=%.3f crowd=%.3f model=%d\n",
                material,sector,key[0]==1?key[1]:-1,x,y,z,light.radius,light.strength,light.shine,coverage,crowd,effectiveLightingModel(settings));
        }
    }
    if(image.lightMaterial==doom_material_light::Kind::Signal) {
        // Keep the emitter origin and nominal radius fixed; animate only output.
        // Independent signals must not merge with static fixtures.
        light.strength=std::min(light.strength,.50f)*image.emissionScale;
        signalLights.push_back(light);
    } else {
        light.strength*=image.emissionScale;
        surfaceLights.push_back(light);
    }
    recordLensSource(light,image,image.lightMaterial,sector);
#ifdef DOOM_TEST_DRIVER
    if(auditMaterials) {
        auto &counts=auditedMaterials[&image];
        ++counts.logical;counts.off+=light.shine<=0;counts.clipped+=coverage<1;
    }
#endif
}
static void materialReplaced() {
    integralHistory.clear();pointHistory.clear();
    lightBakeKey=-1;
    surfaceGroups.clear();mergeResult.clear();surfaceSelection.clear();
}
// Raw material IDs change on a permanent replacement. An animation advances
// only the translation, and its live copy is reconciled every frame.
void trackWallLightMaterial(int side,const side_t &surface) {
    if(!sourceDrivenLighting(settings))return;
    if(wallMaterials.size()!=(size_t)numsides)wallMaterials.assign(numsides,{-1,-1,-1});
    auto &previous=wallMaterials[side];
    const std::array<int,3> current={surface.midtexture,surface.toptexture,surface.bottomtexture};
    if(previous==current)return;
    auto isStaticEmitter=[](int tex) {
        if(tex<=0)return false;
        auto emitting=[](const Image &image) {return image.emissionWeight>0&&!image.switchIndicator&&image.lightMaterial!=doom_material_light::Kind::Signal;};
        return emitting(wallImage(tex))||emitting(wallImage(texturetranslation[tex]));
    };
    if(previous[0]>=0)
        for(size_t i=0;i<current.size();++i)if(previous[i]!=current[i]&&(isStaticEmitter(previous[i])||isStaticEmitter(current[i]))) {
            materialReplaced();
            break;
        }
    previous=current;
}

static void addClippedFlatSamples(int sector,const Image &image,const std::map<std::pair<int,int>,Point> &whole,
                                  std::vector<FlatLightSample> &result) {
    using namespace doom_material_light;
    struct Piece {int leaf;std::vector<CoveragePoint> footprint;CoveredEmission emission;};
    std::map<std::pair<int,int>,std::vector<Piece>> repeats;
    std::vector<CoveragePoint> scratch;
    const auto limitMessage=[] {fprintf(stderr,"3D material lighting: clipped flat coverage budget reached.\n");};
    for(int leaf:sectorFloors[sector]) {
        const auto &polygon=floors[leaf];
        if(polygon.size()<3)continue;
        const auto &bounds=floorBounds[leaf];
        const int u0=(int)std::floor(bounds[0]/image.width),u1=(int)std::ceil(bounds[2]/image.width);
        const int v0=(int)std::floor(-bounds[3]/image.height),v1=(int)std::ceil(-bounds[1]/image.height);
        for(int u=u0;u<u1;++u)for(int v=v0;v<v1;++v) {
            if(whole.count({u,v}))continue;
            std::vector<CoveragePoint> footprint;
            footprint.reserve(polygon.size());
            for(auto p:polygon)footprint.push_back({p.x-u*float(image.width),-p.y-v*float(image.height)});
            clipBox(footprint,scratch,0,0,float(image.width),float(image.height));
            const auto emission=integrateEmission(footprint,image.emission.data(),image.width,image.height,flatCoverageBudget);
            if(!flatCoverageBudget) {limitMessage();return;}
            if(emission.weight>0)repeats[{u,v}].push_back({leaf,std::move(footprint),emission});
        }
    }
    const double nominal=image.emissionCoverage*image.width*image.height*255.0;
    for(auto &[tile,pieces]:repeats) {
        std::sort(pieces.begin(),pieces.end(),[](const Piece &a,const Piece &b){return a.leaf<b.leaf;});
        std::vector<size_t> parents(pieces.size());
        for(size_t i=0;i<pieces.size();++i)parents[i]=i;
        auto root=[&](size_t i) {while(parents[i]!=i)i=parents[i];return i;};
        const uint64_t comparisons=uint64_t(pieces.size())*(pieces.size()-1)/2;
        if(comparisons>=flatCoverageBudget) {flatCoverageBudget=0;limitMessage();return;}
        flatCoverageBudget-=size_t(comparisons);
        for(size_t i=0;i<pieces.size();++i)for(size_t j=0;j<i;++j)if(sharesEdge(pieces[i].footprint,pieces[j].footprint)) {
            const auto a=root(i),b=root(j);
            parents[std::max(a,b)]=std::min(a,b);
        }
        std::map<size_t,std::vector<const Piece *>> components;
        for(size_t i=0;i<pieces.size();++i)components[root(i)].push_back(&pieces[i]);
        const auto [u,v]=tile;
        for(const auto &[owner,members]:components) {
            CoveredEmission sum;
            const Piece *largest=members.front();
            for(const auto *piece:members) {
                sum.add(piece->emission);
                if(piece->emission.weight>largest->emission.weight)largest=piece;
            }
            auto center=sum.center();
            if(std::none_of(members.begin(),members.end(),[&](const Piece *piece) {
                return insideConvex(piece->footprint,center.x,center.y);
            }))center=largest->emission.center();
            result.push_back({{center.x+u*image.width,-center.y-v*image.height},u,v,
                components.size()==1?0:pieces[owner].leaf+2,float(std::min(1.0,sum.weight/nominal))});
        }
    }
}

static std::map<std::pair<int,int>,Point> flatEmitterRepeats(int sectorIndex,const Image &image,float centerU,float centerV) {
    std::map<std::pair<int,int>,Point> samples;
    // Sample the texture's emission center on its world-aligned repeat grid.
    // BSP polygons only test membership; their centers never place lights.
    for(int leaf:sectorFloors[sectorIndex]) {
        const auto &poly=floors[leaf];if(poly.size()<3) continue;
        const auto &bounds=floorBounds[leaf];
        int firstU=(int)std::ceil((bounds[0]-centerU)/image.width);
        int lastU=(int)std::floor((bounds[2]-centerU)/image.width);
        int firstV=(int)std::ceil((-bounds[3]-centerV)/image.height);
        int lastV=(int)std::floor((-bounds[1]-centerV)/image.height);
        for(int u=firstU;u<=lastU;++u) for(int v=firstV;v<=lastV;++v) {
            Point point={centerU+u*image.width,-centerV-v*image.height};
            if(doom_material_light::insideConvex(poly,point.x,point.y))samples[{u,v}]=point;
        }
    }
    return samples;
}

static const std::vector<FlatLightSample> &flatSamples(int sectorIndex,int lump,const Image &image,bool downlight) {
    const bool clipped=!downlight&&(image.adaptiveEmission!=DOOM_ADAPTIVE_NONE||
        (sourceDrivenLighting(settings)&&image.lightMaterial!=doom_material_light::Kind::Liquid&&image.emissionCoverage<.4f));
    auto key=std::make_tuple(sectorIndex,lump,clipped,downlight);
    auto cached=flatLightSamples.find(key);
    if(cached!=flatLightSamples.end()) return cached->second;
    const uint64_t start=coverageTracing?SDL_GetTicksNS():0;
    std::vector<FlatLightSample> result;
    if(downlight) {
        for(size_t bulb=0;bulb<image.downlightBulbs.size();++bulb) {
            const auto &profile=image.downlightBulbs[bulb];
            if(profile[2]<=0.f)continue;
            for(const auto &[repeat,point]:flatEmitterRepeats(sectorIndex,image,profile[0],profile[1]))
                result.push_back({point,repeat.first,repeat.second,0,profile[2],int(bulb)});
        }
    } else {
        const auto samples=flatEmitterRepeats(sectorIndex,image,image.emissionU,image.emissionV);
        for(const auto &sample:samples)result.push_back({sample.second,sample.first.first,sample.first.second});
        if(clipped&&flatCoverageBudget)addClippedFlatSamples(sectorIndex,image,samples,result);
    }
    const auto &stored=flatLightSamples.emplace(key,std::move(result)).first->second;
    if(coverageTracing) {
        ++coverageTrace.flatMisses;
        coverageTrace.flatNs+=SDL_GetTicksNS()-start;
    }
    return stored;
}
void collectFlatLights() {
    coverageTracing=M_CheckParm((char*)"-profilespikes")!=0;
    if(coverageTracing)coverageTrace={};
    switchLights.clear();
    signalLights.clear();
    artworkLiveLights.clear();
    artworkSourceCount=0;
    lensCandidates.clear();
#ifdef DOOM_TEST_DRIVER
    static const bool audit=M_CheckParm((char*)"-materiallightaudit")!=0;
    auditMaterials=audit&&leveltime>=12&&auditedLevel!=r_levelserial&&bakedLightsActive;
    if(auditMaterials)auditedMaterials.clear();
#endif
    if(!settings.emissive) return;
    const bool track=sourceDrivenLighting(settings);
    if(track&&flatMaterials.size()!=(size_t)numsectors)flatMaterials.assign(numsectors,{-1,-1});
    for(int i=0;i<numsectors;++i) for(int ceiling=0;ceiling<2;++ceiling) {
        const sector_t &sector=sectors[i];int flat=ceiling?sector.ceilingpic:sector.floorpic;
        if(track) {
            auto &previous=flatMaterials[i][ceiling];
            if(previous>=0&&previous!=flat) {
                auto emitting=[](int pic) {
                    return pic!=skyflatnum&&(lumpImage(firstflat+pic,true).emissionWeight>0||
                        lumpImage(firstflat+flattranslation[pic],true).emissionWeight>0);
                };
                if(emitting(previous)||emitting(flat))materialReplaced();
            }
            previous=flat;
        }
        if(flat==skyflatnum)continue;
        int lump=firstflat+flattranslation[flat];const Image &image=lumpImage(lump,true);
#ifdef DOOM_TEST_DRIVER
        if(auditMaterials)++auditedMaterials[&image].surfaces;
#endif
        if(image.emissionWeight==0)continue;
        const bool downlight=ceiling&&image.recessedDownlight;
        if(downlight&&ceilZ(&sector)-floorZ(&sector)<=4.f)continue;
        float z=sectorHeight(&sector,ceiling)+(downlight?-2.f:ceiling?-8.f:8.f);
        for(const auto &sample:flatSamples(i,lump,image,downlight))
            surfaceLight({0,i,ceiling,sample.u,sample.v,sample.component},i,sample.point.x,sample.point.y,z,image,-1-lump,ceiling,256,0,1,sample.fraction,sample.bulb);
    }
}
void collectSurfaceLights() {
    if(coverageTracing) {
        const auto &s=coverageTrace;
        if(s.flatNs+s.pointNs+s.integralNs>2000000||s.pointRestores||s.integralRestores)
            fprintf(stderr,"Surface coverage tic %d leveltic %d: flat misses %u %.3f ms, wall point misses %u restores %u %.3f ms, wall integral misses %u restores %u %.3f ms, raw %zu, point history %zu entries %zu bytes, integral history %zu entries\n",
                gametic,leveltime,s.flatMisses,s.flatNs/1e6,s.pointMisses,s.pointRestores,s.pointNs/1e6,
                s.integralMisses,s.integralRestores,s.integralNs/1e6,surfaceLights.size(),
                pointHistory.size(),pointHistory.payloadBytes(),integralHistory.size());
    }
#ifdef DOOM_TEST_DRIVER
    MaterialAuditFrame report;
#endif
    uint64_t now=SDL_GetTicksNS();
    float seconds=surfaceLightTime?(now-surfaceLightTime)/1e9f:1.0f/60;
    surfaceLightTime=now;
    // Switches change texture independently of sector lighting. Keep their
    // small light live, including bake-only mode, so neither state is baked in.
    lightKind=I_RENDER3D_LIGHT_SURFACE;
    if(settings.emissive) {
        std::vector<std::pair<float,size_t>> nearby;
        for(size_t i=0;i<switchLights.size();++i) {
            const auto &p=switchLights[i];
            float distance=std::hypot(std::hypot(p.x-surfaceEye[0],p.y-surfaceEye[1]),p.z-surfaceEye[2]);
            if(distance<1024)nearby.emplace_back(distance,i);
        }
        std::sort(nearby.begin(),nearby.end());
        // Bound the combined strength as well as each individual switch:
        // eight clustered indicators must not flood a small control room.
        float switchBudget=.9f;
        for(size_t i=0;i<std::min(size_t(8),nearby.size())&&flashes.count<maxLights&&switchBudget>0;++i) {
            const auto &p=switchLights[nearby[i].second];auto n=panelNormal(p);
            float fade=std::clamp((1024-nearby[i].first)/256.0f,0.0f,1.0f);
            float strength=std::min(p.strength*fade,switchBudget);
            if(strength<.01f)continue;
            const auto slot=flashes.count;
            appendLight(p.x,p.y,p.z,p.radius,strength,p.color,nullptr,0.35f,true,0,{0,n[0],n[1],0});
            if(slot<flashes.count&&settings.performanceTrace&&settings.performanceTraceDetail)traceLightOrigins[slot]=p.origin;
            switchBudget-=strength;
        }
    }
    // Signals use the same live, occluded path as switches, even in bake-only
    // mode. Use the shader's clock and waveform, not a separate wall clock.
    if(settings.emissive&&!signalLights.empty()) {
        const float pulse=doom_material_light::signalGlow(gameSeconds());
        std::vector<std::pair<float,size_t>> nearby;
        for(size_t i=0;i<signalLights.size();++i) {
            const auto &p=signalLights[i];
            const float distance=std::hypot(std::hypot(p.x-surfaceEye[0],p.y-surfaceEye[1]),p.z-surfaceEye[2]);
            if(distance<1024&&p.shine>0.f)nearby.emplace_back(distance,i);
        }
        std::sort(nearby.begin(),nearby.end());
        float budget=.9f;
        for(size_t i=0;i<std::min(size_t(8),nearby.size())&&flashes.count<maxLights&&budget>0.f;++i) {
            const auto &p=signalLights[nearby[i].second];
            const float fade=std::clamp((1024-nearby[i].first)/256.f,0.f,1.f);
            const float nominal=std::min(p.strength*fade,budget);
            // Allocate the nominal budget before applying the pulse so nearby
            // lights do not exchange brightness as the pulse changes.
            const float strength=doom_material_light::effectivePower(nominal,p.shine)*pulse;
            if(strength<.01f)continue;
            const auto n=panelNormal(p);
            const auto slot=flashes.count;
            appendLight(p.x,p.y,p.z,p.radius,strength,p.color,nullptr,.35f,true,0,{0,n[0],n[1],0});
            if(slot<flashes.count) {
                if(settings.performanceTrace&&settings.performanceTraceDetail)traceLightOrigins[slot]=p.origin;
                budget-=nominal;
            }
        }
    }
    if(settings.emissive&&!artworkLiveLights.empty()) {
        std::vector<std::pair<float,size_t>> nearby;
        for(size_t i=0;i<artworkLiveLights.size();++i) {
            const auto &p=artworkLiveLights[i];
            const float d=std::hypot(std::hypot(p.x-surfaceEye[0],p.y-surfaceEye[1]),p.z-surfaceEye[2]);
            if(d<512&&p.shine>0.f&&p.strength>0.f)nearby.emplace_back(d,i);
        }
        std::sort(nearby.begin(),nearby.end());
        float budget=.75f;
        const float time=gameSeconds();
        const size_t limit=settings.fewerSurfaceLights?4:8;
        for(size_t i=0;i<std::min(limit,nearby.size())&&flashes.count<maxLights&&budget>0.f;++i) {
            const auto &p=artworkLiveLights[nearby[i].second];
            const float fade=std::clamp((512-nearby[i].first)/128.f,0.f,1.f);
            const float nominal=std::min(p.strength*fade,budget);
            const float strength=doom_material_light::effectivePower(nominal,p.shine)*
                doom_material_light::animationGain(p.animation,time);
            // Reserve nominal strength even at the bottom of a pulse so
            // steady neighbors do not brighten when a console LED dims.
            if(strength<.01f) {
                if(p.animation==doom_material_light::EmitterAnimation::SignalPulse)budget-=nominal;
                continue;
            }
            const auto n=panelNormal(p);const auto slot=flashes.count;
            appendLight(p.x,p.y,p.z,p.radius,strength,p.color,nullptr,.35f,true,0,{0,n[0],n[1],0});
            if(slot<flashes.count) {
                budget-=nominal;
                if(settings.performanceTrace&&settings.performanceTraceDetail)traceLightOrigins[slot]=p.origin;
            }
        }
    }
    lightKind=bakeOnlyActive?I_RENDER3D_LIGHT_FOG:I_RENDER3D_LIGHT_SURFACE;
    if(bakeOnlyActive) {
        // The bake holds these lights; the nearest static lights stay as
        // fog-only lights so the glow around torches and pools remains.
        surfaceSelection.clear();
        const bool rainLight=settings.atmosphericLight&&settings.illuminatedRain&&settings.weather&&(rainNow>.01f||wetNow>.01f);
        const bool directional=settings.atmosphericLight&&((settings.fog&&settings.atmosphericScattering)||rainLight);
        if(!settings.fog&&!rainLight)return;
        const bool sourceDriven=sourceDrivenLighting(settings);
        if(settings.emissive)for(const auto &light:mergedSurfaceLights(surfaceLights)) {
            float strength=sourceDriven?doom_material_light::effectivePower(light.strength,light.shine):light.strength;
            if(sourceDriven&&strength<=0)continue;
            if(directional) {
                // Preserve lamp power and animation for atmospheric copies.
                if(!sourceDriven)strength*=std::clamp(light.shine,0.f,1.f);
                strength*=doom_material_light::animationGain(light.animation,gameSeconds());
                if(strength<=0.f)continue;
            }
            staticFog.push_back({light.x,light.y,light.z,light.radius,strength,light.color,surfaceDirection(light)});
        }
        std::vector<std::pair<float,size_t>> scored;
        for(size_t n=0;n<staticFog.size();++n) {
            const StaticFog &f=staticFog[n];
            if((sourceDriven||directional)&&!doom_material_light::canEmit(f.strength,f.radius))continue;
            float distance=std::hypot(f.x-surfaceEye[0],f.y-surfaceEye[1]);
            if(distance<=f.radius+512)scored.emplace_back(f.strength/(1+distance/128),n);
        }
        std::sort(scored.begin(),scored.end(),[](const auto &a,const auto &b){return a.first>b.first;});
        for(size_t n=0;n<std::min(size_t(4),scored.size())&&flashes.count<maxLights;++n) {
            const StaticFog &f=staticFog[scored[n].second];
            const auto before=flashes.count;
            const bool fixedCone=f.direction[3]>1.f;
            appendLight(f.x,f.y,f.z,f.radius,f.strength,f.color,nullptr,0.75f,directional||fixedCone,0.f,
                directional||fixedCone?f.direction:std::array<float,4>{});
            if(flashes.count>before)fogOnly[before]=true;
        }
        return;
    }
    if(!settings.emissive) {surfaceSelection.clear();return;}
    surfaceSelection.capacity=settings.fewerSurfaceLights?8:24;
    bool trace=M_CheckParm((char*)"-profilespikes")!=0;
    uint64_t t0=trace?SDL_GetTicksNS():0;
    std::vector<SurfaceLight> lit=mergedSurfaceLights(surfaceLights);
    uint64_t t1=trace?SDL_GetTicksNS():0;
    const bool sourceDriven=sourceDrivenLighting(settings);
    if(!sourceDriven)lit.erase(std::remove_if(lit.begin(),lit.end(),[](const SurfaceLight &l){return l.strength<=0;}),lit.end());
    surfaceSelection.update(lit,surfaceEye,seconds,sourceDriven);
    uint64_t t2=trace?SDL_GetTicksNS():0;
    // Surface lights reach a short way, but walls still stop them: the bake
    // subtracts only their flat share, so their gloss would otherwise show on
    // shiny surfaces through walls. The Performance switch skips the tests.
    // A flickering lamp's copy dims and goes out with its baked light.
    for(const auto &slot:surfaceSelection.slots) {
        const auto &p=slot.light;
        const float strength=sourceDriven?doom_material_light::effectivePower(p.strength,p.shine)*slot.gain:
            p.strength*slot.gain*p.shine;
        if(p.shine<=0||(sourceDriven&&strength<=0))continue;
        const auto index=flashes.count;
        appendLight(p.x,p.y,p.z,p.radius,strength,p.color,nullptr,0.35f,!settings.unoccludedSurfaceLights,
                    bakedLightsActive?1.0f:0,surfaceDirection(p));
        if(index<flashes.count&&settings.performanceTrace&&settings.performanceTraceDetail)traceLightOrigins[index]=p.origin;
    }
    if(trace){auto end=SDL_GetTicksNS();if(end-t0>2000000)fprintf(stderr,"Surface spike tic %d: merge %.3f select %.3f blockers %.3f ms, merge cache %s, raw %zu merged %zu\n",gametic,(t1-t0)/1e6,(t2-t1)/1e6,(end-t2)/1e6,lastMergeHit?"hit":"miss",surfaceLights.size(),mergeResult.size());}
}

// How much glowing wall is round a point, as glowing area (texels that glow, in square units) within
// about 384 units, from the map as it starts. A lamp strip or a fire wall's few lines is a fixture and
// lights in full; SIGIL lines whole rooms with fire and red rock (FIREWALA, ROCKRED1), and every 256-unit
// cell of it was a lamp of its own, flooding the room in red. Past glowCrowdRef the wall lights dim by
// the square root, so a room of glow lights about as a room twice its glow would, not N times; the
// walls' own glow, drawn on them, stays.
constexpr float glowCrowdCell=64,glowCrowdRadius=384,glowCrowdRef=32000;
static std::vector<float> glowCrowd;
static unsigned glowCrowdLevel=~0u;
static float glowCrowdX,glowCrowdY;
static int glowCrowdW,glowCrowdH;
static void buildGlowCrowding() {
    glowCrowdLevel=r_levelserial;
    float minX=1e30f,minY=1e30f,maxX=-1e30f,maxY=-1e30f;
    for(int i=0;i<numvertexes;++i) {
        float vx=units(vertexes[i].x),vy=units(vertexes[i].y);
        minX=std::min(minX,vx);minY=std::min(minY,vy);maxX=std::max(maxX,vx);maxY=std::max(maxY,vy);
    }
    if(numvertexes==0)minX=minY=maxX=maxY=0;
    glowCrowdX=minX;glowCrowdY=minY;
    glowCrowdW=(int)((maxX-minX)/glowCrowdCell)+2;glowCrowdH=(int)((maxY-minY)/glowCrowdCell)+2;
    std::vector<float> area((size_t)glowCrowdW*glowCrowdH,0);
    auto add=[&](const line_t &line,int tex,float height) {
        if(tex<=0||height<=0)return;
        const Image &image=wallImage(tex);
        if(image.emissionWeight<=0)return;
        float ax=units(line.v1->x),ay=units(line.v1->y),bx=units(line.v2->x),by=units(line.v2->y),len=std::hypot(bx-ax,by-ay);
        int steps=std::max(1,(int)std::ceil(len/32));
        float each=image.emissionCoverage*len*height/steps;
        for(int k=0;k<steps;++k) {
            float t=(k+0.5f)/steps;
            int cx=(int)((ax+(bx-ax)*t-glowCrowdX)/glowCrowdCell),cy=(int)((ay+(by-ay)*t-glowCrowdY)/glowCrowdCell);
            area[(size_t)cy*glowCrowdW+cx]+=each;
        }
    };
    for(int i=0;i<numlines;++i)for(int side=0;side<2;++side) {
        const line_t &line=lines[i];
        if(line.sidenum[side]<0)continue;
        const side_t &s=sides[line.sidenum[side]];
        const sector_t *front=s.sector,*back=line.sidenum[side^1]>=0?sides[line.sidenum[side^1]].sector:nullptr;
        float floor=units(front->floorheight),ceiling=units(front->ceilingheight);
        if(!back) {add(line,s.midtexture,ceiling-floor);continue;}
        float backFloor=units(back->floorheight),backCeiling=units(back->ceilingheight);
        if(!(front->ceilingpic==skyflatnum&&back->ceilingpic==skyflatnum))add(line,s.toptexture,ceiling-backCeiling);
        add(line,s.bottomtexture,backFloor-floor);
        if(s.midtexture>0)add(line,s.midtexture,std::min((float)wallImage(s.midtexture).height,std::min(ceiling,backCeiling)-std::max(floor,backFloor)));
    }
    // A tent round each cell, out to glowCrowdRadius, in x and then y.
    int reach=(int)(glowCrowdRadius/glowCrowdCell);
    std::vector<float> across(area.size(),0);glowCrowd.assign(area.size(),0);
    for(int y=0;y<glowCrowdH;++y)for(int x=0;x<glowCrowdW;++x) {
        float sum=0;
        for(int d=-reach;d<=reach;++d)if(x+d>=0&&x+d<glowCrowdW)sum+=area[(size_t)y*glowCrowdW+x+d]*(1-std::abs(d)/(reach+1.0f));
        across[(size_t)y*glowCrowdW+x]=sum;
    }
    for(int y=0;y<glowCrowdH;++y)for(int x=0;x<glowCrowdW;++x) {
        float sum=0;
        for(int d=-reach;d<=reach;++d)if(y+d>=0&&y+d<glowCrowdH)sum+=across[(size_t)(y+d)*glowCrowdW+x]*(1-std::abs(d)/(reach+1.0f));
        glowCrowd[(size_t)y*glowCrowdW+x]=sum;
    }
}
// The strength a wall tile's light keeps where glow crowds (1: a fixture, in full).
static float glowCrowding(float x,float y) {
    if(glowCrowdLevel!=r_levelserial)buildGlowCrowding();
    float fx=(x-glowCrowdX)/glowCrowdCell-0.5f,fy=(y-glowCrowdY)/glowCrowdCell-0.5f;
    int x0=std::clamp((int)std::floor(fx),0,glowCrowdW-1),y0=std::clamp((int)std::floor(fy),0,glowCrowdH-1);
    int x1=std::min(x0+1,glowCrowdW-1),y1=std::min(y0+1,glowCrowdH-1);
    float tx=std::clamp(fx-x0,0.0f,1.0f),ty=std::clamp(fy-y0,0.0f,1.0f);
    auto cell=[&](int cx,int cy){return glowCrowd[(size_t)cy*glowCrowdW+cx];};
    float crowd=(cell(x0,y0)*(1-tx)+cell(x1,y0)*tx)*(1-ty)+(cell(x0,y1)*(1-tx)+cell(x1,y1)*tx)*ty;
    return crowd>glowCrowdRef?std::sqrt(glowCrowdRef/crowd):1.0f;
}

static const std::vector<WallPointSample> &clippedWallPoints(size_t key,int texture,const Image &image,
        const std::array<float,4> &bounds,int firstU,int lastU,int firstV,int lastV) {
    auto &cached=wallPointSamples[key];
    if(cached.texture==texture&&cached.mask==image.explicitEmissionHash&&cached.bounds==bounds)return cached.points;
    if(animatedWallTransition(texture,cached.texture,bounds,cached.bounds)&&
       pointHistory.transition(key,texture,image.explicitEmissionHash,bounds,cached)) {
        if(coverageTracing)++coverageTrace.pointRestores;
        return cached.points;
    }
    const uint64_t start=coverageTracing?SDL_GetTicksNS():0;
    cached={texture,image.explicitEmissionHash,bounds,{}};
    const auto [left,length,top,bottom]=bounds;
    const float right=left+length;
    const int w=image.width,h=image.height,stepU=std::max(1,64/w),stepV=std::max(1,64/h);
    const bool single=lastU<firstU||lastV<firstV;
    if(single) {lastU=firstU;lastV=firstV;}
    // A complete narrow inferred fixture is one emitter, even when the
    // repeat grouping could hold several. Keep the existing grouped sample
    // count and cap; actual clipped luminous texels still determine coverage.
    const bool adaptiveArchitecture=image.adaptiveEmission==DOOM_ADAPTIVE_FIXTURE||
        image.adaptiveEmission==DOOM_ADAPTIVE_WINDOW;
    const double fullWeight=image.emissionCoverage*w*h*255.0*
        (adaptiveArchitecture?1:stepU*stepV);
    size_t budget=256*1024;
    for(int u=firstU;u<=lastU;u+=stepU)for(int v=firstV;v<=lastV;v+=stepV) {
        const float a=u==firstU?left:float(u*w),b=u+stepU>lastU?right:float((u+stepU)*w);
        const float c=v==firstV?top:float(v*h),d=v+stepV>lastV?bottom:float((v+stepV)*h);
        const bool complete=a==u*w&&b==(u+stepU)*w&&c==v*h&&d==(v+stepV)*h;
        if(complete) {
            const float atV=image.emissionV+v*h;
            cached.points.push_back({u,v,image.emissionU+u*w,atV,
                std::max(0.f,std::min({h*stepV*.5f,atV-top,bottom-atV})),1.f});
        } else if(budget) {
            const auto emission=doom_material_light::integrateWallEmission(image.emission.data(),w,h,a,c,b,d,budget);
            if(emission.weight>0) {
                const auto p=emission.center();
                cached.points.push_back({u,v,p.x,p.y,std::max(0.f,std::min(p.y-c,d-p.y)),
                    float(std::min(1.0,emission.weight/fullWeight))});
            }
        }
    }
    if(!budget&&!clippedWallLimitReported) {
        fprintf(stderr,"3D material lighting: clipped wall coverage budget reached.\n");
        clippedWallLimitReported=true;
    }
    if(coverageTracing) {
        ++coverageTrace.pointMisses;
        coverageTrace.pointNs+=SDL_GetTicksNS()-start;
    }
    return cached.points;
}

struct ArtworkWallPoint { int u,v; unsigned region; float atU,atV,coverage; };
struct ArtworkWallCache {
    uint64_t serial=0;
    std::array<float,4> bounds{};
    std::vector<ArtworkWallPoint> points;
    bool overflow=false;
};
static std::unordered_map<size_t,ArtworkWallCache> artworkWallCache;
static size_t artworkWallCacheBytes=0;

static bool artworkWallLights(const line_t &line,int side,int span,const Image &image,
        int material,const doom_material_light::ArtworkEmission &data,Point a,Point b,
        float u,float len,float bottom,float top,float anchor,float nx,float ny,int facing) {
    using namespace doom_material_light;
    const int index=int(&line-lines),sector=int(sides[line.sidenum[side]].sector-sectors);
    const size_t key=size_t(index)*8+side*4+span;
    // Keep a bounded cache. Rare very large maps can use a temporary entry.
    ArtworkWallCache temporary;
    auto found=artworkWallCache.find(key);
    auto &cached=found!=artworkWallCache.end()?found->second:
        artworkWallCache.size()<8192?artworkWallCache[key]:temporary;
    const std::array<float,4> bounds={u,u+len,anchor-top,anchor-bottom};
    if(cached.serial!=data.serial||cached.bounds!=bounds) {
        const bool retained=&cached!=&temporary;
        if(retained)artworkWallCacheBytes-=cached.points.capacity()*sizeof(ArtworkWallPoint);
        cached.serial=data.serial;cached.bounds=bounds;cached.points.clear();cached.overflow=false;
        size_t budget=256*1024;
        const int w=image.width,h=image.height;
        for(unsigned r=0;r<data.regions.size()&&!cached.overflow;++r) {
            const auto &region=data.regions[r];const auto &box=region.bounds;
            const int u0=int(std::floor((bounds[0]-box[2])/w))+1;
            const int u1=int(std::ceil((bounds[1]-box[0])/w))-1;
            const int v0=int(std::floor((bounds[2]-box[3])/h))+1;
            const int v1=int(std::ceil((bounds[3]-box[1])/h))-1;
            if(u1<u0||v1<v0)continue;
            if(uint64_t(u1-u0+1)*uint64_t(v1-v0+1)>256){cached.overflow=true;break;}
            for(int tu=u0;tu<=u1&&!cached.overflow;++tu)for(int tv=v0;tv<=v1;++tv) {
                const float du=float(tu)*w,dv=float(tv)*h;
                const auto clipped=clippedRegion(region,bounds[0]-du,bounds[2]-dv,bounds[1]-du,bounds[3]-dv,budget);
                if(!budget){cached.overflow=true;break;}
                if(clipped.weight<=0)continue;
                if(cached.points.size()>=256){cached.overflow=true;break;}
                const auto center=clipped.center();
                cached.points.push_back({tu,tv,r,center.x+du,center.y+dv,
                    float(std::min(1.0,clipped.weight/region.full.weight))});
            }
        }
        if(cached.overflow)cached.points.clear();
        if(retained) {
            const size_t bytes=cached.points.capacity()*sizeof(ArtworkWallPoint);
            if(bytes>8*1024*1024-artworkWallCacheBytes) {
                temporary=std::move(cached);
                // Use the temporary entry for this call below; no retained
                // payload or stale moved-from cache metadata.
                cached={};
            } else artworkWallCacheBytes+=bytes;
        }
    }
    const auto &resolved=temporary.serial==data.serial?temporary:cached;
    // Skip environmental sources rather than turning a huge number of tiny
    // LEDs into one broad, wrongly colored aggregate. Surface glow survives.
    if(resolved.overflow||resolved.points.size()>4096-artworkSourceCount) {
        if(!artworkLimitReported) {
            fprintf(stderr,"3D material lighting: independent artwork source budget reached.\n");
            artworkLimitReported=true;
        }
        return true;
    }
    artworkSourceCount+=resolved.points.size();
    const bool sourceDriven=sourceDrivenLighting(settings);
    const SurfaceLightKey whole={3,index,side,span,0,0};
    for(const auto &p:resolved.points) {
        const SurfaceLightKey tile={1,index,side,p.u,p.v,span};
        if(sourceDriven?fixtureShotOut(tile):(tileDark(tile)||tileDark(whole)))continue;
        const auto &region=data.regions[p.region];const auto profile=artworkProfile(region.kind);
        const float t=std::clamp((p.atU-u)/len,0.f,1.f);
        const float x=a.x+(b.x-a.x)*t+nx*DOOM_PANEL_OFFSET,y=a.y+(b.y-a.y)*t+ny*DOOM_PANEL_OFFSET;
        const float z=std::clamp(anchor-p.atV,bottom,top);
        float radius=sourceRadius(224.f,region.kind,sourceDriven);
        float strength=1.65f*region.weight*std::max(lampLevel(sector),profile.minimumFixtureOutput)*profile.power*glowCrowding(x,y)*p.coverage;
        if(profile.radius>0)strength=std::min(strength,profile.maximumStrength*p.coverage);
        if(image.adaptiveEmission==DOOM_ADAPTIVE_DOOR) {
            // Same retained-ambient headroom as other adaptive sources.
            // Preserve the compact indicator profile and live-light budget.
            const int peak=sector>=0&&sector<numsectors?lampRanges[sector].peak:255;
            const float ambient=std::clamp(peak/255.f,0.f,1.f)*
                doom_lighting_model::ambientRetention(effectiveLightingModel(settings));
            strength*=1.f-.5f*ambient;
        }
        strength*=image.emissionScale;
        if(sourceDriven&&!canEmit(strength,radius))continue;
        SurfaceLight light={tile,x,y,z,radius,strength,region.color,facing,0};
        light.artworkRegion=p.region+1;
        light.animation=profile.animation;
        if(profile.radius>0||radius<224.f)light.radiusLimit=radius;
        if(lampFlickers(sector,image)){light.flickerSector=sector;light.shine=lampShine(sector);}
        if(settings.performanceTrace&&settings.performanceTraceDetail)light.origin={material,sector,index,side,1};
        if(region.kind==Kind::Signal)signalLights.push_back(light);
        else if(profile.live)artworkLiveLights.push_back(light);
        else surfaceLights.push_back(light);
        recordLensSource(light,image,region.kind,sector);
        if(M_CheckParm((char*)"-signalsourceaudit")) {
            static unsigned auditLevel=~0u;
            static std::set<SurfaceLightKey> reported;
            if(auditLevel!=r_levelserial){auditLevel=r_levelserial;reported.clear();}
            if(reported.size()<48&&reported.insert(surfaceCell(light)).second)
                fprintf(stderr,"Artwork source: material=%d region=%u kind=%u xyz=(%.1f,%.1f,%.1f) radius=%.1f strength=%.4f rgb=(%.2f,%.2f,%.2f) live=%d shine=%.3f coverage=%.3f\n",
                    material,p.region+1,unsigned(region.kind),x,y,z,radius,strength,region.color[0],region.color[1],region.color[2],int(profile.live),light.shine,p.coverage);
        }
#ifdef DOOM_TEST_DRIVER
        if(auditMaterials){auto &counts=auditedMaterials[&image];++counts.logical;counts.off+=light.shine<=0;counts.clipped+=p.coverage<1;}
#endif
    }
    return true;
}

void wallLights(const line_t &line,int side,Point a,Point b,float bottom,float top,int tex,float anchor,int span) {
    if(!settings.emissive||tex<=0||top<=bottom)return;
    const Image &image=wallImage(texturetranslation[tex]);
#ifdef DOOM_TEST_DRIVER
    if(auditMaterials)++auditedMaterials[&image].surfaces;
#endif
    float u=units(sides[line.sidenum[side]].textureoffset),len=std::hypot(b.x-a.x,b.y-a.y);
    if(len<=0)return;
    float nx=(b.y-a.y)/len,ny=-(b.x-a.x)/len;
    int facing=2+((int)std::lround(std::atan2(ny,nx)/(float)(M_PI/4))+8)%8;
    const int material=texturetranslation[tex];
    if(settings.lensFlare&&settings.emissiveLensFlare&&settings.lensArchitecture&&image.lensWallAnchor.weight>0.f&&image.width>0&&image.height>0&&
       (surfaceEye[0]-a.x)*nx+(surfaceEye[1]-a.y)*ny>=0.f) {
        const float opticalWeight=lensWallEligibility(image);
        const float cu=image.lensWallAnchor.u,cv=image.lensWallAnchor.v;
        const int u0=int(std::ceil((u-cu)/image.width)),u1=int(std::floor((u+len-cu)/image.width));
        const int v0=int(std::ceil((anchor-top-cv)/image.height)),v1=int(std::floor((anchor-bottom-cv)/image.height));
        int considered=0;
        for(int uu=u0;uu<=u1&&considered<128;++uu)for(int vv=v0;vv<=v1&&considered<128;++vv) {
            ++considered;
            const SurfaceLightKey tile={1,int(&line-lines),side,uu,vv,span};
            const SurfaceLightKey whole={3,int(&line-lines),side,span,0,0};
            const int sector=int(sides[line.sidenum[side]].sector-sectors);
            if(sourceDrivenLighting(settings)?fixtureShotOut(tile):(tileDark(tile)||tileDark(whole)))continue;
            if(lampOut(sector,image))continue;
            const float t=(cu+uu*image.width-u)/len;
            std::array<float,3> pos={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,anchor-cv-vv*image.height};
            const float dx=pos[0]-surfaceEye[0],dy=pos[1]-surfaceEye[1],dz=pos[2]-surfaceEye[2];
            if(dx*dx+dy*dy+dz*dz>1024.f*1024.f||lensCandidates.size()>=4096)continue;
            if(opticalWeight>0.f)lensCandidates.push_back({tile,pos,opticalWeight,1.f,false,2.f});
        }
    }
    if(const auto *regions=wallArtworkEmission(material))
        if(artworkWallLights(line,side,span,image,material,*regions,a,b,u,len,bottom,top,anchor,nx,ny,facing))return;
    if(image.emissionWeight<=0)return;
    int firstU=(int)std::ceil((u-image.emissionU)/image.width);
    int lastU=(int)std::floor((u+len-image.emissionU)/image.width);
    int firstV=(int)std::ceil((anchor-top-image.emissionV)/image.height);
    int lastV=(int)std::floor((anchor-bottom-image.emissionV)/image.height);
    int stepV=std::max(1,64/image.height);
    if((sourceDrivenLighting(settings)||image.adaptiveEmission!=DOOM_ADAPTIVE_NONE)&&!image.emission.empty()) {
        const auto &points=clippedWallPoints(size_t(&line-lines)*8+side*4+span,texturetranslation[tex],image,
            {u,len,anchor-top,anchor-bottom},firstU,lastU,firstV,lastV);
        for(const auto &point:points) {
            const float t=std::clamp((point.atU-u)/len,0.f,1.f);
            const float x=a.x+(b.x-a.x)*t+nx*DOOM_PANEL_OFFSET,y=a.y+(b.y-a.y)*t+ny*DOOM_PANEL_OFFSET;
            surfaceLight({1,int(&line-lines),side,point.u,point.v,span},int(sides[line.sidenum[side]].sector-sectors),
                x,y,anchor-point.atV,image,texturetranslation[tex],facing,224,point.extent,glowCrowding(x,y),point.coverage);
        }
        return;
    }
    // A clipped strip may contain glowing pixels without containing the whole
    // texture's emission centroid. Place a light at the visible glow instead.
    if((firstU>lastU||firstV>lastV)&&!image.emission.empty()){
        if(wallEmissionIntegrals.size()!=size_t(numlines))wallEmissionIntegrals.resize(numlines);
        auto &cached=wallEmissionIntegrals[&line-lines][side*4+span];
        std::array<float,4> bounds={u,len,anchor-top,anchor-bottom};
        int material=texturetranslation[tex];
        bool hit=cached.texture==material&&cached.mask==image.explicitEmissionHash&&cached.bounds==bounds;
        if(!hit&&animatedWallTransition(material,cached.texture,bounds,cached.bounds)) {
            const size_t key=size_t(&line-lines)*8+side*4+span;
            hit=integralHistory.transition(key,material,image.explicitEmissionHash,bounds,cached);
            if(hit&&coverageTracing)++coverageTrace.integralRestores;
        }
        if(!hit||M_CheckParm((char*)"-verifysurfacecache")) {
            const uint64_t start=coverageTracing?SDL_GetTicksNS():0;
            double weight=0,centerU=0,centerV=0;
            for(int v=(int)std::floor(anchor-top);v<(int)std::ceil(anchor-bottom);++v)
                for(int uu=(int)std::floor(u);uu<(int)std::ceil(u+len);++uu){
                    int px=(uu%image.width+image.width)%image.width,py=(v%image.height+image.height)%image.height;
                    float cover=std::max(0.f,std::min(u+len,uu+1.f)-std::max(u,float(uu)))
                        *std::max(0.f,std::min(anchor-bottom,v+1.f)-std::max(anchor-top,float(v)));
                    double w=image.emission[py*image.width+px]*cover;
                    weight+=w;centerU+=(uu+.5)*w;centerV+=(v+.5)*w;
                }

            if(hit&&(cached.weight!=weight||cached.centerU!=centerU||cached.centerV!=centerV))
                I_Error((char*)"Cached wall emission differs from pixel integration");
            cached={material,image.explicitEmissionHash,bounds,weight,centerU,centerV};
            if(coverageTracing) {
                if(!hit)++coverageTrace.integralMisses;
                coverageTrace.integralNs+=SDL_GetTicksNS()-start;
            }
        }
        double weight=cached.weight,centerU=cached.centerU,centerV=cached.centerV;
        if(weight>0){
            float t=std::clamp(float(centerU/weight-u)/len,0.f,1.f),z=std::clamp(float(anchor-centerV/weight),bottom,top);
            float px=a.x+(b.x-a.x)*t+nx*DOOM_PANEL_OFFSET;
            float py=a.y+(b.y-a.y)*t+ny*DOOM_PANEL_OFFSET;
            surfaceLight({1,(int)(&line-lines),side,firstU,firstV,span},int(sides[line.sidenum[side]].sector-sectors),
                px,py,z,image,texturetranslation[tex],facing,224,std::min(top-z,z-bottom),glowCrowding(px,py));
        }
        return;
    }
    for(int tileU=firstU;tileU<=lastU;tileU+=std::max(1,64/image.width)) {
        float along=image.emissionU+tileU*image.width-u,t=along/len;
        for(int tileV=firstV;tileV<=lastV;tileV+=stepV) {
            // Each sample stands for the rows of tiles it skips, within the wall piece.
            float z=anchor-image.emissionV-tileV*image.height;
            float extent=std::max(0.0f,std::min({image.height*stepV*0.5f,top-z,z-bottom}));
            float x=a.x+(b.x-a.x)*t+nx*DOOM_PANEL_OFFSET,y=a.y+(b.y-a.y)*t+ny*DOOM_PANEL_OFFSET;

            surfaceLight({1,(int)(&line-lines),side,tileU,tileV,span},int(sides[line.sidenum[side]].sector-sectors),
                x,y,z,image,texturetranslation[tex],facing,224,extent,glowCrowding(x,y));
        }
    }
}
float lensSpriteWeight(const mobj_t &thing,int sprite) {
    if(!settings.lensFlare||!settings.emissiveLensFlare||!settings.emissive||thing.player||
       (thing.flags&(MF_COUNTKILL|MF_SHADOW|MF_MISSILE|MF_CORPSE)))return 0.f;
    if(thing.flags&MF_SPECIAL) {
        if(!settings.lensItems||P_ProtonState(&thing))return 0.f;
        float w=0.f;
        switch(sprite){case SPR_SOUL:w=.25f;break;case SPR_MEGA:w=.30f;break;case SPR_PINV:w=.35f;break;
        case SPR_PINS:case SPR_PVIS:case SPR_PMAP:case SPR_ARM1:case SPR_ARM2:case SPR_CELL:case SPR_CELP:w=.15f;break;default:break;}
        return w*std::clamp(settings.lensItemIntensity*.01f,0.f,1.f);
    }
    if(!decorationLight(thing))return 0.f;
    float w=0.f;
    switch(sprite){case SPR_TLMP:w=.85f;break;case SPR_TLP2:w=.75f;break;case SPR_COLU:w=.55f;break;
    case SPR_TBLU:case SPR_TGRN:case SPR_TRED:case SPR_SMBT:case SPR_SMGT:case SPR_SMRT:case SPR_CAND:case SPR_CBRA:case SPR_FCAN:
        if(settings.lensFire)w=.15f;break;default:break;}
    return settings.lensDecoration?w*std::clamp(settings.lensDecorationIntensity*.01f,0.f,1.f):0.f;
}
void recordLensSprite(const mobj_t &thing,int sprite,const std::array<float,3>& pos,float weight) {
    if(weight<=0.f||lensCandidates.size()>=4096)return;
    const float dx=pos[0]-surfaceEye[0],dy=pos[1]-surfaceEye[1],dz=pos[2]-surfaceEye[2];
    if(dx*dx+dy*dy+dz*dz>1024.f*1024.f)return;
    lensCandidates.push_back({{5,int(sprite),int(thing.x),int(thing.y),int(thing.z),int(thing.type)},pos,weight,1.f,true,1.75f});
}
void collectLensFlares(FrameView &view) {
    using namespace doom_lens;
    const auto &c=view.camera;
    // Work in viewport UV until conversion at GPU submission. The scene may be letterboxed.
    if(settings.solarLensFlare&&settings.solarLensIntensity>0.f&&c.fx2[3]>0.f&&
       activeCelestial==CelestialSource::Sun&&atmosphericMoonShare()<1.f) {
        const float horizontal=std::cos(c.outdoor[3]);
        std::array<float,3> direction={std::cos(c.fx2[2])*horizontal,std::sin(c.fx2[2])*horizontal,std::sin(c.outdoor[3])};
        Projected p;
        if(project(direction,c.right,c.forward,c.up,c.projection,p)) {
            p.gain=std::clamp(settings.solarLensIntensity*.01f,0.f,1.f)*edgeFade(p.x,p.y);
            // Nine positions inside the solar disc (angular radius ~.016 rad).
            p.stepX=.006f*c.projection[0]/std::max(.4f,p.depth);
            p.stepY=.006f*c.projection[1]/std::max(.4f,p.depth);
            p.depth=-1.f;view.lensSources[0]=p;
        }
    }
    static std::vector<Projected> best;best.clear();best.reserve(doom_lens::slots-1);
    const int cap=doom_lens::slots-1; // GPU chooses up to the configured number of visible sources.
    if(settings.emissive&&settings.emissiveLensFlare&&settings.emissiveLensIntensity>0.f)for(const auto &s:lensCandidates) {
        const std::array<float,3> d={s.position[0]-c.eye[0],s.position[1]-c.eye[1],s.position[2]-c.eye[2]};
        Projected p;p.key=s.key;
        if(!project(d,c.right,c.forward,c.up,c.projection,p)||p.depth<8.f)continue;
        float distance=std::sqrt(dot(d,d.data()));
        if(distance>1024.f)continue;
        const float fade=edgeFade(p.x,p.y)*std::clamp((1024.f-distance)/192.f,0.f,1.f);
        const float apparent=1.f/(1.f+distance*distance/(360.f*360.f));
        p.sprite=s.sprite;
        // The final mask still gates all optical energy. Increase local gain
        // without raising world-light intensity or changing solar optics.
        p.gain=(s.sprite?1.f:std::clamp(settings.lensArchitectureIntensity*.01f,0.f,1.f))*1.65f*std::clamp(settings.emissiveLensIntensity*.01f,0.f,1.f)*s.weight*apparent*fade;
        p.score=p.gain;
        for(size_t i=0;i<lastLensCount;++i)if(p.key==lastLensKeys[i]){p.score*=1.20f;break;}
        // Keep probe offsets close to the original luminous region, not the whole lamp group.
        p.stepX=std::clamp(.5f*s.probeRadius*c.projection[0]/p.depth,.0005f,.018f);
        p.stepY=std::clamp(.5f*s.probeRadius*c.projection[1]/p.depth,.0005f,.018f);
        // Avoid multiple ghosts from adjacent tiles representing one visible fixture.
        bool duplicate=false;
        for(auto &q:best)if(q.sprite==p.sprite&&std::abs(q.x-p.x)<.025f&&std::abs(q.y-p.y)<.035f&&std::abs(q.depth-p.depth)<16.f){
            if(better(p,q)){q=p;std::sort(best.begin(),best.end(),better);}duplicate=true;break;}
        if(!duplicate)insert(best,p,cap);
    }
    if(M_CheckParm((char*)"-lensflareaudit")) {
        static int last=-TICRATE;if(leveltime<last||leveltime-last>=TICRATE){last=leveltime;
            fprintf(stderr,"Lens candidates=%zu projected=%zu solar=%d\n",lensCandidates.size(),best.size(),int(view.lensSources[0].gain>0.f));
            for(const auto &p:best)fprintf(stderr," Lens type=%s key=%d:%d uv=(%.3f,%.3f) depth=%.1f gain=%.3f\n",p.sprite?"sprite":"surface",p.key[0],p.key[1],p.x,p.y,p.depth,p.gain);
        }
    }
    lastLensCount=best.size();
    for(size_t i=0;i<best.size();++i){view.lensSources[i+1]=best[i];lastLensKeys[i]=best[i].key;}
}
void clearSurfaceLights() {
    lensCandidates.clear();lastLensCount=0;
    switchLights.clear();
    signalLights.clear();
    artworkLiveLights.clear();
    artworkSourceCount=0;
    artworkWallCache.clear();artworkWallCacheBytes=0;artworkLimitReported=false;
    integralHistory.clear();pointHistory.clear();coverageTrace={};coverageTracing=false;
    wallEmissionIntegrals.clear();wallPointSamples.clear();mergeInputs.clear();mergeResult.clear();mergeMembership.clear();mergeWeights.clear();
    surfaceLights.clear();surfaceSelection.clear();flatLightSamples.clear();surfaceGroups.clear();lampRanges.clear();surfaceLightTime=0;
    flatCoverageBudget=flatCoverageLimit;clippedWallLimitReported=false;wallMaterials.clear();flatMaterials.clear();
}
} // namespace doom3d
