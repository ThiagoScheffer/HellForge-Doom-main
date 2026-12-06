/* Wear: what the weather has left on the map's surfaces, drawn by
   world/wear.glsl over the artwork, read from the map itself.
   - Window streaks (settings.windowStreaks): rain has run down the outside
     wall below every window looking out under the sky; rusty on metal.
     Inside, under a broken pane, they start as rain blows in, with the
     floor and sill beneath going dark and wet (weather.cpp's soak).
   - Puddles and runoff collect where the map supports them. A few rooms
     beside the sky have damp ceiling cracks that feed drips (weather.cpp).
   The shader finds them in the sector buffer after the sector entries:
   per sector its first record, how many, a seed; then the records, two
   entries each (kind, three numbers; four more). */
#include "internal.h"
#include "../performance_engine.h"
#include "rain_rules.h"
#include "../episode_atmosphere.h"
#include "footprint_rules.h"
#include "../material_light_coverage.h"
#include <deque>
#include "../../../map_world.h"
extern "C" {
#include "p_solid.h"
}
extern const lab::MapWorld *SV_MapWorld();
extern bool SV_SpatialRayDependencies();

namespace doom3d {
namespace {
// Record kinds, as world/wear.glsl reads them.
enum { WEAR_STREAK=1,WEAR_WET=3,WEAR_CRACK=4,WEAR_PUDDLE=5 };
struct Record { int sector; std::array<float,4> a,b; };
unsigned wearLevelSerial=~0u,wearPaneSerial=~0u;
bool built=false;
std::vector<Record> streaks;
// Below a broken pane, inside: the sill and the floor of the room in front
// of it (strip a-b, wet depth units in), and the wall under the sill on the
// room's side (key: line*2+side).
struct Inside {
    int pane,frame,inner,key;
    float ax,ay,bx,by,tx,ty,length;
    bool metal,facesInside;
};
std::vector<Inside> insides;
std::vector<CeilingLeak> leaks;
bool leaksFound=false,sitesBuilt=false;
std::vector<std::vector<int>> insideBySector,puddlesBySector,runoffIntoSector;
std::vector<RainPuddleSite> puddles;
std::vector<WindowDripSite> windowDrips;
std::vector<RainRunoffEdge> runoff;
std::vector<RoofRunoffSite> roofRunoff;
bool roofSitesBuilt=false;
std::vector<RainPortal> portals;
std::vector<std::vector<int>> portalsIntoSector;
bool portalsBuilt=false;
struct RunoffLink { int index=-1; float proximity=0; };
std::vector<std::array<RunoffLink,4>> runoffLinks;
std::vector<Record> dynamicRecords;
std::vector<int> wearCounts,newCounts;
std::vector<size_t> writeOffsets;
std::vector<std::array<float,4>> packedWear;
int wearTic=-1,packedTic=-1,packedOptions=-1;
uint64_t supportRevision=0;

// Exact metadata used by wallSpan() and crossesRainBarrier(). Geometry
// revisions do not describe switch textures or blocking flags.
struct SupportLineState {
    int index=-1;
    std::array<int,15> state{};
};
SupportLineState supportLineState(const line_t& line){
    SupportLineState out;out.index=int(&line-lines);
    out.state[0]=line.flags;
    for(int i=0;i<2;++i){
        const int side=line.sidenum[i];
        out.state[1+i*4]=side;
        if(side>=0){out.state[2+i*4]=sides[side].toptexture;
            out.state[3+i*4]=sides[side].bottomtexture;out.state[4+i*4]=sides[side].midtexture;}
        const sector_t* sector=i?line.backsector:line.frontsector;
        out.state[9+i*3]=sector?int(sector-sectors):-1;
        if(sector){out.state[10+i*3]=sector->floorheight;out.state[11+i*3]=sector->ceilingheight;}
    }
    return out;
}
struct SupportDependencies {
    lab::GeometryRegion region{};
    std::array<SupportLineState,8> linesRead{};
    size_t count=0;
    bool complete=true;
    void line(const line_t& l){
        if(!complete)return;
        int index=int(&l-lines);
        for(size_t i=0;i<count;++i)if(linesRead[i].index==index)return;
        if(count==linesRead.size()){complete=false;return;}
        linesRead[count++]=supportLineState(l);
    }
    bool metadataCurrent()const{
        if(!complete)return false;
        for(size_t i=0;i<count;++i){const auto& old=linesRead[i];
            if(old.index<0||old.index>=numlines||supportLineState(lines[old.index]).state!=old.state)return false;
        }
        return true;
    }
};
struct Support {
    uint64_t revision=~uint64_t(0);
    fixed_t floor=0,ceiling=0,otherFloor=0,otherCeiling=0;
    bool valid=false;
    SupportDependencies dependencies{};
    bool spatial=false;
};
std::array<Support,rainfx::maxPuddles> puddleSupport;
std::array<Support,rainfx::maxWindowDrips> windowSupport;
std::array<Support,rainfx::maxRunoff> runoffSupport;
std::array<Support,rainfx::maxRoofRunoff> roofSupport;
std::array<Support,rainfx::maxPortals> portalSupport;
std::array<Support,rainfx::maxLeaks> leakSupport;

bool validSector(int sector) {return sector>=0&&sector<numsectors;}
bool wearReady() {
    return gamestate==GS_LEVEL&&levelSerial==r_levelserial&&wearLevelSerial==r_levelserial&&
        wearPaneSerial==windowPaneSerial()&&built;
}
uint64_t geometryRevision() {
    return SV_GeometryRevision();
}

// Capture actual query dependencies, including short-circuit paths. Wall
// and barrier checks record exact metadata, not hashes. Overflow disables
// reuse for that validation rather than dropping dependencies.
SupportDependencies* collectingSupport=nullptr;
struct SupportCapture {
    SupportDependencies* previous;
    explicit SupportCapture(SupportDependencies* dependencies):previous(collectingSupport){collectingSupport=dependencies;}
    ~SupportCapture(){collectingSupport=previous;}
};
float wearTrace(float x,float y,float z,float dx,float dy,float dz,float *point,int *owner){
    if(collectingSupport)collectingSupport->region.ray(x,y,dx,dy);
    return SV_TraceTagged(SVRay_Wear,x,y,z,dx,dy,dz,point,owner);
}
bool wearEdited(float x,float y,float z){
    if(collectingSupport)collectingSupport->region.include(x,y,x,y,8.f);
    return SV_Edited(x,y,z)!=0;
}
template<class Validate>
bool cachedSupport(Support &cache,int sector,int other,HFPerfCounter category,Validate validate) {
    const auto &s=sectors[sector];
    const auto &adjacent=sectors[other];
    const auto* world=SV_SpatialRayDependencies()?SV_MapWorld():nullptr;
    const bool spatial=world!=nullptr;
    bool same=cache.spatial==spatial&&cache.floor==s.floorheight&&cache.ceiling==s.ceilingheight&&
        cache.otherFloor==adjacent.floorheight&&cache.otherCeiling==adjacent.ceilingheight;
    if(same&&spatial)same=cache.dependencies.metadataCurrent();
    if(same&&cache.revision!=supportRevision)
        same=spatial&&lab::dependencyValid(world->validateDependency(cache.revision,cache.dependencies.region));
    if(!same) {
        SupportDependencies dependencies;
        SupportCapture capture(spatial?&dependencies:nullptr);
        const bool valid=validate();
        cache={supportRevision,s.floorheight,s.ceilingheight,adjacent.floorheight,
               adjacent.ceilingheight,valid,dependencies,spatial};
        if(hf_perf_hooks&&hf_perf_hooks->detailed){HFPerf_Count(HFCount_WearValidate);HFPerf_Count(category); }
    }else{
        cache.revision=supportRevision;
        if(hf_perf_hooks&&hf_perf_hooks->detailed)HFPerf_Count(HFCount_WearReuse);
    }
    return cache.valid;
}

bool floorAllowed(int sector,bool allowWater=false,bool requireOpen=true) {
    if(!validSector(sector))return false;
    const auto &s=sectors[sector];
    if(s.floorpic<0||s.floorpic>=numflats||s.floorpic==skyflatnum||(requireOpen&&s.ceilingheight<=s.floorheight)||
       firstflat<0||firstflat>=numlumps||s.floorpic>=numlumps-firstflat)return false;
#ifdef DOOM_BOOM_SECTORS
    if(s.heightsec>=0)return false;
#endif
    const int kind=liquidLook(s.floorpic);
    if(allowWater&&kind==LIQUID_LOOK_WATER)return true;
    if(kind!=LIQUID_LOOK_NONE||(size_t(sector)<sectorMist.size()&&sectorMist[sector].liquid))return false;
    char name[9];std::memcpy(name,lumpinfo[firstflat+s.floorpic].name,8);name[8]=0;
    for(char &c:name)if(c>='a'&&c<='z')c=char(c-'a'+'A');
    const auto material=footprint::doomFlatMaterial(name);
    if(allowWater&&material==footprint::Material::Water)return true;
    return name[0]&&!Game_HotFlat(name)&&material==footprint::Material::None&&
        Game_FlatSurface(name)!=GAME_SURFACE_LIQUID;
}

bool ownsFloor(int sector,float x,float y) {
    if(std::abs(x)>=32767.f||std::abs(y)>=32767.f)return false;
    const auto *sub=R_PointInSubsector(fixed_t(x*FRACUNIT),fixed_t(y*FRACUNIT));
    if(!sub||sub->sector!=&sectors[sector])return false;
    const size_t leaf=sub-subsectors;
    if(leaf>=floors.size()||floors[leaf].size()<3||
       !doom_material_light::insideConvex(floors[leaf],x,y))return false;
    return true;
}

bool solidFloorPoint(int sector,float x,float y) {
    if(!ownsFloor(sector,x,y))return false;
    const float z=units(sectors[sector].floorheight);
    return !SV_Active()||(!wearEdited(x,y,z)&&!wearEdited(x,y,z-2.f)&&
        wearTrace(x,y,z+2.f,0,0,-4.f,nullptr,nullptr)<1.f);
}

bool supportedDisk(int sector,float x,float y,float radius) {
    if(!solidFloorPoint(sector,x,y))return false;
    for(int i=0;i<8;++i) {
        const float a=i*float(doomPi*.25);
        if(!solidFloorPoint(sector,x+radius*std::cos(a),y+radius*std::sin(a)))return false;
    }
    return true;
}

bool metalWall(int texture) {
    if(texture<=0)return false;
    char name[9];R_TextureName(texture,name);
    return Game_WallSurface(name)==GAME_SURFACE_METAL;
}
// The side of a line facing a sector (-1: none).
int sideFacing(const line_t &line,int sector) {
    for(int side=0;side<2;++side)
        if(line.sidenum[side]>=0&&sides[line.sidenum[side]].sector==&sectors[sector])return side;
    return -1;
}

// The windows: outside, the wall below each pane under the sky, its run
// from the sill down; inside, what rain coming through will wet.
void buildStreaks() {
    streaks.clear();insides.clear();
    insideBySector.assign(numsectors,{});
    for(int i=0;i<windowPaneCount();++i) {
        PaneView p;
        if(!windowPane(i,p)||!p.sky)continue;
        const line_t &line=lines[p.line];
        int side=sideFacing(line,p.outer);
        if(side<0)continue;
        float sill=units(sectors[p.frame].floorheight);
        float ax=units((side?line.v2:line.v1)->x),ay=units((side?line.v2:line.v1)->y),bx=units((side?line.v1:line.v2)->x),by=units((side?line.v1:line.v2)->y);
        bool metal=metalWall(sides[line.sidenum[side]].bottomtexture);
        Record r={p.outer,{(float)WEAR_STREAK,(float)(p.line*2+side),sill,metal?-1.0f:1.0f},{ax,ay,bx,by}};
        streaks.push_back(r);
        // Inside: the frame's lines onto the room in front of it.
        if(!validSector(p.inner)||p.inner==p.frame)continue;
        const sector_t &frame=sectors[p.frame];
        for(int k=0;k<frame.linecount;++k) {
            const line_t &in=*frame.lines[k];
            if(!in.frontsector||!in.backsector)continue;
            int s=sideFacing(in,p.inner);
            if(s<0)continue;
            float ix=units((s?in.v2:in.v1)->x),iy=units((s?in.v2:in.v1)->y),jx=units((s?in.v1:in.v2)->x),jy=units((s?in.v1:in.v2)->y);
            const float length=std::hypot(jx-ix,jy-iy);
            if(length<1.f)continue;
            const float tx=(jx-ix)/length,ty=(jy-iy)/length;
            const bool facesInside=ty*p.inX-tx*p.inY>=.5f;
            insideBySector[p.frame].push_back(int(insides.size()));
            insideBySector[p.inner].push_back(int(insides.size()));
            insides.push_back({i,p.frame,p.inner,int(&in-lines)*2+s,ix,iy,jx,jy,
                               tx,ty,length,metalWall(sides[in.sidenum[s]].bottomtexture),facesInside});
        }
    }
    if(windowPaneCount())fprintf(stderr,"3D wear: %zu window streaks, %zu window insides.\n",streaks.size(),insides.size());
}

// The leaks: in rooms of the level's first state that stay put (no tag,
// no door), tall enough, dry underfoot, under a ceiling that does not glow,
// in a room bordering the sky. Each such room's crack goes where its floor lies
// furthest from the walls, at least 24 units off; then up to four of them,
// picked by the level's own hash and 384 units apart.
void findLeaks() {
    leaks.clear();
    if(contactCells.size()<(size_t)mapWidth*mapHeight*4||seamCells.size()<(size_t)mapWidth*mapHeight)return;
    leaksFound=true;
    std::vector<char> fit(numsectors,0);
    for(int i=0;i<numsectors;++i) {
        const sector_t &s=sectors[i];
        if(s.tag||s.ceilingpic<0||s.ceilingpic>=numflats||s.ceilingpic==skyflatnum||
           !floorAllowed(i)||units(s.ceilingheight)-units(s.floorheight)<72)continue;
        if(lumpImage(firstflat+flattranslation[s.ceilingpic],true).emissionWeight>0)continue;
        fit[i]=1;
    }
    // Beside the sky: the room next to a sky sector, or one sector away
    // (through a window's frame, a door, a step). Sectors under one
    // ceiling height are one room (a walkway and the pools beside it), so
    // stepping between them costs nothing.
    std::vector<int> fromSky(numsectors,99),donor(numsectors,-1);
    std::deque<int> nearby;
    for(int i=0;i<numsectors;++i)if(sectors[i].ceilingpic==skyflatnum) {
        fromSky[i]=0;donor[i]=i;nearby.push_back(i);
    }
    for(int i=0;i<numlines;++i)if(lines[i].special&&lines[i].backsector)fit[lines[i].backsector-sectors]=0;
    while(!nearby.empty()) {
        const int current=nearby.front();nearby.pop_front();
        const auto &s=sectors[current];
        for(int k=0;k<s.linecount;++k) {
            const auto &line=*s.lines[k];
            if(!line.frontsector||!line.backsector||line.frontsector==line.backsector||
               (line.flags&ML_BLOCKING))continue;
            const auto *adjacent=line.frontsector==&s?line.backsector:line.frontsector;
            if(std::min(s.ceilingheight,adjacent->ceilingheight)<=std::max(s.floorheight,adjacent->floorheight))continue;
            const int next=int(adjacent-sectors);
            const bool sameRoom=s.ceilingpic!=skyflatnum&&adjacent->ceilingpic!=skyflatnum&&
                s.ceilingheight==adjacent->ceilingheight;
            const int distance=fromSky[current]+(sameRoom?0:1);
            if(distance>2||distance>=fromSky[next])continue;
            fromSky[next]=distance;donor[next]=donor[current];
            if(sameRoom)nearby.push_front(next);else nearby.push_back(next);
        }
    }
    for(int i=0;i<windowPaneCount();++i) {PaneView p;if(windowPane(i,p))fit[p.frame]=0;}
    uint32_t seed=hash32((uint32_t)gameepisode*7919u+(uint32_t)gamemap*104729u+0x6c8e9cf5u);
    std::vector<int> best(numsectors,-1);
    std::vector<float> bestScore(numsectors,-1);
    for(size_t i=0;i<size_t(mapWidth)*mapHeight;++i) {
        int own=seamCells[i].own;
        if(!validSector(own)||!fit[own]||fromSky[own]>2)continue;
        float room=contactCells[4*i]/255.0f*48;
        if(room<24)continue;
        float score=room+8*hashUnit((int)(i%mapWidth),(int)(i/mapWidth),seed);
        if(score>bestScore[own]) {bestScore[own]=score;best[own]=(int)i;}
    }
    std::vector<int> order;
    for(int i=0;i<numsectors;++i)if(best[i]>=0)order.push_back(i);
    std::sort(order.begin(),order.end(),[&](int a,int b){return hash32((uint32_t)a^seed)<hash32((uint32_t)b^seed);});
    for(int sector:order) {
        if(leaks.size()>=rainfx::maxLeaks)break;
        int cell=best[sector];
        float x=mapOrigin[0]+(cell%mapWidth+0.5f)*mapCell,y=mapOrigin[1]+(cell/mapWidth+0.5f)*mapCell;
        x=std::floor(x)+0.5f;y=std::floor(y)+0.5f;
        bool apart=true;
        for(const CeilingLeak &l:leaks)apart=apart&&std::hypot(l.x-x,l.y-y)>=384;
        if(apart&&solidFloorPoint(sector,x,y))leaks.push_back({sector,x,y,hash32(uint32_t(sector)*2654435761u^seed),donor[sector]});
    }
    if(!leaks.empty()) {
        fprintf(stderr,"3D wear: %zu ceiling leaks (sectors",leaks.size());
        for(const CeilingLeak &l:leaks)fprintf(stderr," %d",l.sector);
        fprintf(stderr,").\n");
    }
}

// The inside edge points into the receiving sector. The frame is on its other side.
float insideCoverage(const Inside &in,int sector,float x,float y,float depth) {
    if(!in.facesInside)return 0;
    const float dx=x-in.ax,dy=y-in.ay;
    const float along=dx*in.tx+dy*in.ty,across=dx*in.ty-dy*in.tx;
    if(along< -2.f||along>in.length+2.f||(sector==in.inner?across< -1.f:across>1.f))return 0;
    return rainfx::unit(1.f-std::abs(across)/depth);
}

bool windowOpening(const Inside &in) {
    const auto &inner=sectors[in.inner],&frame=sectors[in.frame];
    return units(std::min(frame.ceilingheight,inner.ceilingheight))>
        units(std::max(frame.floorheight,inner.floorheight))+4.f;
}

bool bloodRainActive() {
    return episodeAtmosphereNow==int(doom_episode::Profile::BloodHell);
}

// Validate the actual wall, not only the adjacent open column. A destroyed
// lower/upper wall must not retain a floating wet streak.
bool runoffWall(int index,int sector,int part,float x,float y,float nx,float ny,float bottom,float top) {
    if(collectingSupport)collectingSupport->line(lines[index]);
    const int side=sideFacing(lines[index],sector);
    WallSpan span;
    if(side<0||!wallSpan(lines[index],side,part,span,true)||span.texture<=0||top<=bottom)return false;
    if(!SV_Active())return true;
    for(float u:{.2f,.5f,.8f}) {
        const float z=bottom+(top-bottom)*u;
        if(wearEdited(x,y,z)||wearTrace(x+nx,y+ny,z,-nx*2.f,-ny*2.f,0,nullptr,nullptr)>=1.f)return false;
    }
    return wearTrace(x+nx*rainfx::surfaceOffset,y+ny*rainfx::surfaceOffset,top-.25f,0,0,
                    bottom+.25f-top+.25f,nullptr,nullptr)>=1.f;
}

bool roofOpen(const RoofRunoffSite &e) {
    const auto &sky=sectors[e.sky],&covered=sectors[e.covered];
    if(sky.ceilingpic!=skyflatnum||covered.ceilingpic==skyflatnum||
       !weatherLineClear(e.line,false)||windowPaneForLine(e.line)>=0)return false;
#ifdef DOOM_BOOM_SECTORS
    if(sky.heightsec>=0||covered.heightsec>=0)return false;
#endif
    return rainfx::roofOpening(units(sky.floorheight),units(sky.ceilingheight),
                              units(covered.floorheight),units(covered.ceilingheight));
}

void buildRoofRunoff() {
    roofRunoff.clear();roofSupport={};roofRunoff.reserve(rainfx::maxRoofRunoff);
    std::vector<int> order;
    for(int i=0;i<numlines;++i) {
        if(!weatherLineClear(i,false)||windowPaneForLine(i)>=0)continue;
        const auto &l=lines[i];
        if((l.frontsector->ceilingpic==skyflatnum)!=(l.backsector->ceilingpic==skyflatnum))order.push_back(i);
    }
    std::sort(order.begin(),order.end(),[](int a,int b){return hash32(uint32_t(a))<hash32(uint32_t(b));});
    for(int i:order) {
        if(roofRunoff.size()>=rainfx::maxRoofRunoff)break;
        const auto &l=lines[i];
        const bool front=l.frontsector->ceilingpic==skyflatnum;
        const int sky=int((front?l.frontsector:l.backsector)-sectors);
        const int covered=int((front?l.backsector:l.frontsector)-sectors);
        const auto *a=front?l.v1:l.v2,*b=front?l.v2:l.v1;
        const float dx=units(b->x)-units(a->x),dy=units(b->y)-units(a->y),len=std::hypot(dx,dy);
        if(len<12.f)continue;
        const uint32_t seed=hash32(uint32_t(i)^0x6ae3421bu);
        const float u=.25f+.5f*hashUnit(i,0,seed);
        RoofRunoffSite e{i,sky,covered,units(a->x)+dx*u,units(a->y)+dy*u,dx/len,dy/len,seed};
        // Admit currently closed/moving edges too; their support is evaluated each tic.
        if(!ownsFloor(sky,e.x+e.ty*rainfx::roofDropOffset,e.y-e.tx*rainfx::roofDropOffset)||
           !ownsFloor(covered,e.x-e.ty,e.y+e.tx))continue;
        roofRunoff.push_back(e);
    }
    roofSitesBuilt=true;
}

void advanceRoofRunoff() {
    constexpr float dt=1.f/TICRATE;
    const bool blood=bloodRainActive();
    for(size_t i=0;i<roofRunoff.size();++i) {
        auto &e=roofRunoff[i];
        const auto &sky=sectors[e.sky],&covered=sectors[e.covered];
        const float top=units(covered.ceilingheight),floor=units(sky.floorheight);
        const float nx=e.ty,ny=-e.tx;
        e.supported=roofOpen(e)&&cachedSupport(roofSupport[i],e.sky,e.covered,HFCount_WearRoof,[&] {
            e.wallSupported=false;
            const float x=e.x+nx*rainfx::roofDropOffset,y=e.y+ny*rainfx::roofDropOffset;
            if(!solidFloorPoint(e.sky,x,y))return false;
            if(SV_Active()) {
                const float rx=e.x-nx,ry=e.y-ny;
                if(wearEdited(rx,ry,top)||wearTrace(rx,ry,top-1.f,0,0,2.f,nullptr,nullptr)>=1.f||
                   wearTrace(x,y,top-.25f,0,0,floor+.5f-top+.25f,nullptr,nullptr)<1.f)return false;
            }
            const float wallTop=std::min(units(sky.ceilingheight),top+18.f);
            e.wallSupported=runoffWall(e.line,e.sky,1,e.x,e.y,nx,ny,top,wallTop);
            return true;
        });
        if(!e.supported) {e.water=e.blood=0;continue;}
        const float exposure=outdoorWetFactor(e.sky,e.x+nx*2.f,e.y+ny*2.f);
        const bool enabled=settings.weatherPenetration&&(settings.rainRunoff||settings.rainDripping);
        e.water=rainfx::approach(e.water,enabled&&settings.weather?rainNow*exposure:0.f,dt,rainfx::roofSoak,rainfx::roofDry);
        e.blood=blood?rainfx::approach(e.blood,enabled?bloodHellMistNow*exposure:0.f,dt,rainfx::roofSoak,rainfx::bloodDrain):0.f;
    }
}

bool runoffOpening(const RainRunoffEdge &edge) {
    const auto &upper=sectors[edge.upper],&lower=sectors[edge.lower];
    const float step=units(upper.floorheight)-units(lower.floorheight);
    return weatherLineClear(edge.line,false)&&step>=4.f&&step<=40.f&&
        units(std::min(upper.ceilingheight,lower.ceilingheight))>units(upper.floorheight)+4.f;
}

bool crossesRainBarrier(int sector,int opening,float x,float y,float dx,float dy) {
    const auto &s=sectors[sector];
    for(int k=0;k<s.linecount;++k) {
        const auto &line=*s.lines[k];
        if(int(&line-lines)==opening)continue;
        const float ax=units(line.v1->x),ay=units(line.v1->y);
        const float ex=units(line.v2->x)-ax,ey=units(line.v2->y)-ay;
        const float det=dx*ey-dy*ex;
        if(std::abs(det)<.001f)continue;
        const float ox=ax-x,oy=ay-y;
        const float t=(ox*ey-oy*ex)/det,u=(ox*dy-oy*dx)/det;
        if(t>0.f&&t<1.f&&u>=0.f&&u<=1.f){
            // Nonintersecting lines cannot affect this query. Record every
            // intersecting one, including currently transparent self-lines.
            if(collectingSupport)collectingSupport->line(line);
            if(line.frontsector==line.backsector&&!(line.flags&ML_BLOCKING)&&
               line.sidenum[0]>=0&&sides[line.sidenum[0]].midtexture<=0&&
               (line.sidenum[1]<0||sides[line.sidenum[1]].midtexture<=0))continue;
            return true;
        }
    }
    return false;
}

bool runoffPath(const RainRunoffEdge &e) {
    if(!solidFloorPoint(e.upper,e.upperX,e.upperY)||!solidFloorPoint(e.lower,e.lowerX,e.lowerY))return false;
    const float dx=e.lowerX-e.upperX,dy=e.lowerY-e.upperY;
    for(int sector:{e.upper,e.lower})
        if(crossesRainBarrier(sector,e.line,e.upperX,e.upperY,dx,dy))return false;
    if(!SV_Active())return true;
    const float top=units(sectors[e.upper].floorheight);
    const float floor=units(sectors[e.lower].floorheight);
    const float drift=e.landingDepth-1.f;
    const float column=e.landingDepth-1.4f;
    return wearTrace(e.upperX,e.upperY,top+1.f,dx,dy,0,nullptr,nullptr)>=1.f&&
        wearTrace(e.lowerX+column*e.ty,e.lowerY-column*e.tx,top,0,0,floor+.5f-top,
                 nullptr,nullptr)>=1.f&&
        wearTrace(e.lowerX+drift*e.ty,e.lowerY-drift*e.tx,top,-drift*e.ty,drift*e.tx,
                 floor+.5f-top,nullptr,nullptr)>=1.f;
}

float portalCoverage(const RainPortal &p,float x,float y) {
    const float dx=x-p.ax,dy=y-p.ay;
    const float u=dx*p.tx+dy*p.ty,d=dx*p.ty-dy*p.tx;
    if(u<0.f||u>p.length||d<0.f||d>=p.reach)return 0.f;
    const float q=1.f-d/p.reach;
    return q*q;
}

// Clip the receiving strip against the sector's authored boundaries. This
// excludes disconnected components even when the mapper reused a sector ID.
float portalReach(const RainPortal &p,float reach) {
    for(int k=0;k<sectors[p.sector].linecount;++k) {
        const auto &line=*sectors[p.sector].lines[k];
        if(int(&line-lines)==p.line)continue;
        if(line.frontsector==line.backsector&&!(line.flags&ML_BLOCKING)&&
           line.sidenum[0]>=0&&sides[line.sidenum[0]].midtexture<=0&&
           (line.sidenum[1]<0||sides[line.sidenum[1]].midtexture<=0))continue;
        const float ax=units(line.v1->x)-p.ax,ay=units(line.v1->y)-p.ay;
        const float bx=units(line.v2->x)-p.ax,by=units(line.v2->y)-p.ay;
        const float u=ax*p.tx+ay*p.ty,v=bx*p.tx+by*p.ty;
        const float d=ax*p.ty-ay*p.tx,e=bx*p.ty-by*p.tx;
        if(std::max(u,v)<0.f||std::min(u,v)>p.length||std::max(d,e)<=0.f)continue;
        // Clip to the sides of the strip before finding the nearest wall.
        const float delta=v-u;
        float t0=0.f,t1=1.f;
        if(std::abs(delta)>.001f) {
            const float lo=(0.f-u)/delta,hi=(p.length-u)/delta;
            t0=std::max(0.f,std::min(lo,hi));t1=std::min(1.f,std::max(lo,hi));
        }
        if(t1<t0)continue;
        const float near=std::min(d+(e-d)*t0,d+(e-d)*t1);
        const float far=std::max(d+(e-d)*t0,d+(e-d)*t1);
        if(far>.01f)reach=std::min(reach,std::max(0.f,near-1.5f));
    }
    return reach;
}

bool addPortal(int index,int source,int sector,int pane,int upstream) {
    if(portals.size()>=rainfx::maxPortals||!weatherLineClear(index,pane>=0)||
       !floorAllowed(source,true,false)||!floorAllowed(sector,false,false)||
       portalsIntoSector[sector].size()>=4)return false;
    const auto &line=lines[index];
    const bool front=line.frontsector==&sectors[sector];
    const auto *a=front?line.v1:line.v2,*b=front?line.v2:line.v1;
    const float ex=units(b->x)-units(a->x),ey=units(b->y)-units(a->y),width=std::hypot(ex,ey);
    if(width<12.f)return false;
    const float tx=ex/width,ty=ey/width,length=std::min(width-6.f,72.f);
    const float x=units(a->x)+ex*.5f,y=units(a->y)+ey*.5f;
    RainPortal p{index,source,sector,pane,upstream,x-tx*length*.5f,y-ty*length*.5f,tx,ty,length,0.f,x,y,
                 hash32(uint32_t(index)^0x0b936a7fu)};
    if(pane>=0) {
        PaneView view;
        if(!windowPane(pane,view)||p.ty*view.inX-p.tx*view.inY<.8f)return false;
        p.sourceDepth=(p.x-view.ax)*view.inX+(p.y-view.ay)*view.inY;
        if(p.sourceDepth<.5f||p.sourceDepth>96.f)return false;
        const float paneWidth=std::hypot(view.bx-view.ax,view.by-view.ay);
        p.length=std::min(p.length,paneWidth-4.f);
        if(p.length<6.f)return false;
        p.ax=p.x-p.tx*p.length*.5f;p.ay=p.y-p.ty*p.length*.5f;
        // Use only the section of the inner sill that projects onto its pane.
        for(float u:{0.f,p.length*.5f,p.length}) {
            const float px=p.ax+p.tx*u,py=p.ay+p.ty*u;
            const float backX=px-p.ty*p.sourceDepth,backY=py+p.tx*p.sourceDepth;
            const float fromCenter=-(backX-(view.ax+view.bx)*.5f)*view.inY+
                (backY-(view.ay+view.by)*.5f)*view.inX;
            if(!ownsFloor(source,backX,backY)||std::abs(fromCenter)>paneWidth*.5f||
               crossesRainBarrier(source,index,backX,backY,px-backX,py-backY))return false;
        }
    }
    if(upstream>=0) {
        const auto &from=portals[upstream];
        if(!portalCoverage(from,x-ty*4.f,y+tx*4.f))return false;
        // Use only the part of a second opening near the upstream strip.
        p.length=std::min(p.length,16.f);
        p.ax=x-tx*p.length*.5f;p.ay=y-ty*p.length*.5f;
        for(float u:{0.f,p.length})
            if(!portalCoverage(from,p.ax+u*tx-ty*4.f,p.ay+u*ty+tx*4.f))return false;
    }
    p.reach=portalReach(p,pane>=0?std::clamp(width*.8f,40.f,72.f):
        upstream>=0?40.f:std::clamp(width,48.f,112.f));
    if(p.reach<6.f)return false;
    for(float u:{0.f,p.length*.5f,p.length}) {
        const float px=p.ax+tx*u,py=p.ay+ty*u;
        if(!ownsFloor(source,px-ty,py+tx)||!ownsFloor(sector,px+ty,py-tx)||
           !ownsFloor(sector,px+ty*p.reach,py-tx*p.reach))return false;
    }
    portalsIntoSector[sector].push_back(int(portals.size()));
    portals.push_back(p);
    return true;
}

void buildPortals() {
    portals.clear();portals.reserve(rainfx::maxPortals);
    portalSupport={};
    portalsIntoSector.assign(numsectors,{});
    std::vector<bool> windowFrame(numsectors);
    for(int i=0;i<windowPaneCount();++i) {
        PaneView p;
        if(windowPane(i,p))windowFrame[p.frame]=true;
    }
    for(const auto &in:insides)
        if(portals.size()<64&&in.facesInside)addPortal(in.key/2,in.frame,in.inner,in.pane,-1);
    std::vector<int> entranceOrder;
    for(int i=0;i<numlines;++i) {
        if(!weatherLineClear(i,false))continue;
        const auto &line=lines[i];
        if(windowFrame[line.frontsector-sectors]||windowFrame[line.backsector-sectors])continue;
        if((line.frontsector->ceilingpic==skyflatnum)!=(line.backsector->ceilingpic==skyflatnum))
            entranceOrder.push_back(i);
    }
    std::sort(entranceOrder.begin(),entranceOrder.end(),[](int a,int b) {
        return hash32(uint32_t(a))<hash32(uint32_t(b));
    });
    for(int i:entranceOrder) {
        if(portals.size()>=96)break;
        const auto &line=lines[i];
        const bool front=line.frontsector->ceilingpic==skyflatnum;
        addPortal(i,int((front?line.frontsector:line.backsector)-sectors),
                    int((front?line.backsector:line.frontsector)-sectors),-1,-1);
    }
    const size_t direct=portals.size();
    for(size_t i=0;i<direct&&portals.size()<rainfx::maxPortals;++i) {
        const int source=portals[i].sector,origin=portals[i].source,opening=portals[i].line;
        const auto &s=sectors[source];
        for(int k=0;k<s.linecount;++k) {
            const auto &line=*s.lines[k];
            const int index=int(&line-lines);
            if(index==opening||!weatherLineClear(index,false))continue;
            const int sector=int((line.frontsector==&s?line.backsector:line.frontsector)-sectors);
            if(sector==origin||windowFrame[sector]||sectors[sector].ceilingpic==skyflatnum)continue;
            if(!portalsIntoSector[sector].empty())continue;
            if(addPortal(index,source,sector,-1,int(i)))break;
        }
    }
    portalsBuilt=true;
}

void advancePortals() {
    const bool soaking=leveltime%rainfx::runoffInterval==0;
    constexpr float dt=float(rainfx::runoffInterval)/TICRATE;
    for(size_t i=0;i<portals.size();++i) {
        auto &p=portals[i];
        p.fresh=0.f;
        const auto &from=sectors[p.source],&room=sectors[p.sector];
        p.bottom=units(std::max(from.floorheight,room.floorheight));
        p.top=units(std::min(from.ceilingheight,room.ceilingheight));
        p.supported=floorAllowed(p.sector)&&cachedSupport(portalSupport[i],p.sector,p.source,HFCount_WearPortal,[&] {
            if(!SV_Active())return true;
            for(float u:{0.f,p.length*.5f,p.length})for(float d:{1.f,p.reach*.5f,p.reach}) {
                if(!solidFloorPoint(p.sector,p.ax+p.tx*u+p.ty*d,p.ay+p.ty*u-p.tx*d))return false;
            }
            return true;
        });
        p.open=settings.weatherPenetration&&p.supported&&p.top-p.bottom>=4.f&&weatherLineClear(p.line,p.pane>=0)&&
            (p.pane<0||paneAtmosphereOpen(p.pane))&&(p.upstream<0||portals[p.upstream].open);
        if(p.open&&SV_Active()) {
            const float z=(p.bottom+p.top)*.5f;
            p.open=rainPortalPath(p,p.length*.5f,std::min(6.f,p.reach),z,z);
        }
        if(p.open&&p.upstream>=0) {
            const auto &up=portals[p.upstream];
            const float z=std::max(up.bottom,p.bottom)+1.f;
            if(z>=std::min(up.top,p.top)||
               (SV_Active()&&wearTrace(up.x+up.ty,up.y-up.tx,z,p.x-up.x-up.ty,p.y-up.y+up.tx,0,
                                      nullptr,nullptr)<1.f))p.open=false;
        }
        if(p.open&&settings.weather&&rainNow>.02f) {
            const float wind=rainfx::alignment(rainWind[0],rainWind[1],p.ty,-p.tx);
            if(p.pane>=0)p.fresh=paneRainInput(p.pane);
            else if(p.upstream>=0)p.fresh=portals[p.upstream].fresh*rainfx::portalTransfer;
            else p.fresh=rainNow*(.25f+.75f*wind);
        }
        if(soaking)p.moisture=rainfx::approach(p.moisture,p.fresh,dt,rainfx::portalSoak,rainfx::portalDry);
    }
}

float portalWetness(int sector,float x,float y,bool fresh) {
    float result=0;
    if(!portalsBuilt||(fresh&&!settings.weatherPenetration))return result;
    for(int index:portalsIntoSector[sector]) {
        const auto &p=portals[index];
        if(!p.supported||(fresh&&(!p.open||(p.pane>=0&&!paneAtmosphereOpen(p.pane)))))continue;
        const float supply=fresh?p.fresh:p.moisture;
        if(supply>0)result=std::max(result,supply*portalCoverage(p,x,y));
    }
    return result;
}

void addPuddle(int sector,float x,float y,float radius,uint32_t seed,RainPuddleSite::Origin origin,int source=-1) {
    if(puddles.size()>=rainfx::maxPuddles||!floorAllowed(sector))return;
    const auto &nearby=puddlesBySector[sector];
    if(nearby.size()>=rainfx::maxRecordsPerSector-1)return;
    for(int index:nearby) {
        const auto &other=puddles[index];
        if(std::hypot(x-other.x,y-other.y)<std::max(radius,other.maxRadius))return;
    }
    radius=std::min(radius,40.f);
    while(radius>=8.f&&!supportedDisk(sector,x,y,1.25f*radius+3.f))radius-=2.f;
    if(radius<8.f)return;
    puddlesBySector[sector].push_back(int(puddles.size()));
    puddles.push_back({sector,x,y,radius,seed,origin,source});
}

void buildRainSites() {
    using Origin=RainPuddleSite::Origin;
    puddles.clear();windowDrips.clear();runoff.clear();
    puddles.reserve(rainfx::maxPuddles);
    windowDrips.reserve(rainfx::maxWindowDrips);
    runoff.reserve(rainfx::maxRunoff);
    puddlesBySector.assign(numsectors,{});
    runoffIntoSector.assign(numsectors,{});
    puddleSupport={};windowSupport={};runoffSupport={};leakSupport={};

    // Spread admission across panes before adding lanes to broader sills.
    std::vector<int> insideOrder(insides.size());
    for(size_t i=0;i<insides.size();++i)insideOrder[i]=int(i);
    std::sort(insideOrder.begin(),insideOrder.end(),[](int a,int b) {
        return hash32(uint32_t(insides[a].key))<hash32(uint32_t(insides[b].key));
    });
    std::vector<int> preferredInside(windowPaneCount(),-1);
    for(int i:insideOrder) {
        const auto &in=insides[i];
        if(!in.facesInside||!windowOpening(in)||!weatherLineClear(in.key/2,true)||preferredInside[in.pane]>=0)continue;
        const auto &incoming=portalsIntoSector[in.inner];
        if(std::any_of(incoming.begin(),incoming.end(),[&](int index) {
            return portals[index].pane==in.pane&&portals[index].line==in.key/2;
        }))preferredInside[in.pane]=i;
    }
    for(int pass=0;pass<3;++pass)for(int i:insideOrder) {
        if(windowDrips.size()>=rainfx::maxWindowDrips)break;
        const auto &in=insides[i];
        if(preferredInside[in.pane]!=i)continue;
        if(in.length<12.f||(pass==1&&in.length<40.f)||(pass==2&&in.length<80.f))continue;
        const uint32_t seed=hash32(uint32_t(in.key)^0x9de09cf3u^uint32_t(pass));
        const float along=in.length*(pass==0?(in.length>=40.f?.33f:.5f):pass==1?.67f:.5f);
        const float sx=in.ax+in.tx*along,sy=in.ay+in.ty*along;
        if(!floorAllowed(in.inner,true)||!solidFloorPoint(in.inner,sx+in.ty*1.5f,sy-in.tx*1.5f))continue;
        // Move the collection point far enough from the sill to support a
        // coherent puddle when the room is broad. Retain short drips in alcoves.
        for(float depth:{in.length>=80.f?24.f:20.f,14.f,8.f,4.f}) {
            const float x=sx+in.ty*depth,y=sy-in.tx*depth;
            const float drift=depth-1.5f;
            if(!solidFloorPoint(in.inner,x,y)||
               crossesRainBarrier(in.inner,-1,sx+in.ty*1.5f,sy-in.tx*1.5f,in.ty*drift,-in.tx*drift))continue;
            const int source=int(windowDrips.size());
            windowDrips.push_back({in.pane,in.frame,in.inner,x,y,in.ty*drift,-in.tx*drift,seed});
            if(puddles.size()<48)addPuddle(in.inner,x,y,in.length>=80.f?26.f:18.f,seed,Origin::Window,source);
            break;
        }
    }
    for(size_t i=0;i<leaks.size();++i) {
        const auto &l=leaks[i];
        addPuddle(l.sector,l.x,l.y,20.f,l.seed,Origin::Leak,int(i));
    }
    for(size_t i=0;i<portals.size()&&puddles.size()<68;++i) {
        const auto &p=portals[i];
        if(p.pane>=0||p.reach<17.f)continue;
        const float depth=std::min(20.f,p.reach*.48f);
        addPuddle(p.sector,p.x+p.ty*depth,p.y-p.tx*depth,18.f,p.seed,Origin::Portal,int(i));
    }

    // Walk only short descending chains rooted at an outdoor, window or leak sector.
    std::vector<int> frontier,depth(numsectors,-1);
    for(int sector=0;sector<numsectors;++sector) {
        if(!floorAllowed(sector))continue;
        if(sectors[sector].ceilingpic!=skyflatnum&&portalsIntoSector[sector].empty()&&
           std::none_of(leaks.begin(),leaks.end(),[&](const CeilingLeak &l){return l.sector==sector;}))continue;
        frontier.push_back(sector);depth[sector]=0;
    }
    std::sort(frontier.begin(),frontier.end(),[](int a,int b){return hash32(uint32_t(a))<hash32(uint32_t(b));});
    for(size_t i=0;i<frontier.size()&&runoff.size()<rainfx::maxRunoff;++i) {
        const int upper=frontier[i];
        if(depth[upper]>=rainfx::runoffHops||!floorAllowed(upper))continue;
        const auto &s=sectors[upper];
        for(int k=0;k<s.linecount&&runoff.size()<rainfx::maxRunoff;++k) {
            const auto &line=*s.lines[k];
            if(!line.frontsector||!line.backsector||line.frontsector==line.backsector||
               !(line.flags&ML_TWOSIDED))continue;
            const bool front=line.frontsector==&s;
            const int lower=int((front?line.backsector:line.frontsector)-sectors);
            if(!floorAllowed(lower,true))continue;
            const auto *a=front?line.v1:line.v2,*b=front?line.v2:line.v1;
            const float ex=units(b->x)-units(a->x),ey=units(b->y)-units(a->y),len=std::hypot(ex,ey);
            if(len<12.f)continue;
            const int index=int(&line-lines);
            const uint32_t seed=hash32(uint32_t(index)^0x0c380925u);
            const float along=.30f+.40f*hashUnit(index,0,seed);
            const float x=units(a->x)+ex*along,y=units(a->y)+ey*along,tx=ex/len,ty=ey/len;
            RainRunoffEdge edge{index,upper,lower,x+ty*3.f,y-tx*3.f,0,0,tx,ty,seed};
            if(!runoffOpening(edge)||!solidFloorPoint(lower,x-ty*1.5f,y+tx*1.5f))continue;
            bool valid=false;
            for(float depth:{14.f,9.f,5.f,2.f}) {
                edge.landingDepth=depth;
                edge.lowerX=x-ty*depth;edge.lowerY=y+tx*depth;
                if(runoffPath(edge)) {valid=true;break;}
            }
            if(!valid)continue;
            runoffIntoSector[lower].push_back(int(runoff.size()));
            if(puddles.size()<88)addPuddle(lower,edge.lowerX,edge.lowerY,18.f,seed,Origin::Runoff,int(runoff.size()));
            runoff.push_back(edge);
            if(depth[lower]<0) {depth[lower]=depth[upper]+1;frontier.push_back(lower);}
        }
    }

    // Resolve neighboring streams once. The four strongest links are enough
    // to feed a short descending chain, and keep transfer work bounded.
    runoffLinks.clear();
    runoffLinks.resize(runoff.size());
    for(size_t i=0;i<runoff.size();++i) {
        const auto &e=runoff[i];
        auto &links=runoffLinks[i];
        for(int index:runoffIntoSector[e.upper]) {
            const auto &up=runoff[index];
            const float dx=e.upperX-up.lowerX,dy=e.upperY-up.lowerY;
            const float proximity=rainfx::unit(1.f-std::hypot(dx,dy)/96.f);
            if(proximity<=0.f||crossesRainBarrier(e.upper,-1,up.lowerX,up.lowerY,dx,dy))continue;
            for(size_t k=0;k<links.size();++k) {
                if(proximity<=links[k].proximity)continue;
                for(size_t h=links.size()-1;h>k;--h)links[h]=links[h-1];
                links[k]={index,proximity};
                break;
            }
        }
    }

    // Choose the best exposed cell in each sector before filling spare capacity.
    struct Candidate { size_t cell=0; float score=0; };
    std::vector<std::array<Candidate,2>> candidates(numsectors);
    const size_t cells=size_t(mapWidth)*mapHeight;
    for(size_t cell=0;cell<cells;++cell) {
        const int sector=seamCells[cell].own;
        const float clearance=contactCells[cell*4]*(48.f/255.f);
        if(!validSector(sector)||depth[sector]<0||sectors[sector].ceilingpic!=skyflatnum||clearance<12.f)continue;
        const float x=mapOrigin[0]+(float(cell%mapWidth)+.5f)*mapCell;
        const float y=mapOrigin[1]+(float(cell/mapWidth)+.5f)*mapCell;
        const float wet=outdoorWetFactor(sector,x,y);
        const float lowArea=std::clamp(-units(sectors[sector].floorheight)*.035f,-5.f,5.f);
        const float wallBase=6.f-std::min(6.f,std::abs(clearance-22.f)*.35f);
        const float score=23.f*wet+clearance+wallBase+lowArea+10.f*hashUnit(int(cell%mapWidth),int(cell/mapWidth),0x3bdeffabu);
        auto &best=candidates[sector];
        if(score>best[0].score) {best[1]=best[0];best[0]={cell,score};}
        else if(score>best[1].score)best[1]={cell,score};
    }
    // Distribute the first pass across sectors with the best support.
    std::sort(frontier.begin(),frontier.end(),[&](int a,int b) {
        if(candidates[a][0].score==candidates[b][0].score)return hash32(uint32_t(a))<hash32(uint32_t(b));
        return candidates[a][0].score>candidates[b][0].score;
    });
    for(int pass=0;pass<2;++pass)for(int sector:frontier) {
        if(puddles.size()>=rainfx::maxPuddles)break;
        const Candidate best=candidates[sector][pass];
        if(best.score==0)continue;
        const float x=mapOrigin[0]+(float(best.cell%mapWidth)+.5f)*mapCell;
        const float y=mapOrigin[1]+(float(best.cell/mapWidth)+.5f)*mapCell;
        const float clearance=contactCells[best.cell*4]*(48.f/255.f);
        const float radius=std::clamp((clearance-3.f)/1.25f,12.f,clearance>=41.f?40.f:28.f);
        addPuddle(sector,x,y,radius,hash32(uint32_t(best.cell)^0x173da59bu),Origin::Outdoor);
    }
}

float baseWetness(int sector,float x,float y) {
    const float outdoor=outdoorWetFactor(sector,x,y);
    float result=outdoor>0.f?wetNow*(.30f+.70f*outdoor):0.f;
    result=std::max(result,portalWetness(sector,x,y,false));
    for(const auto &l:leaks)if(l.supported&&l.sector==sector) {
        const float influence=rainfx::unit(1.f-std::hypot(x-l.x,y-l.y)/16.f);
        result=std::max(result,l.moisture*influence);
    }
    return result;
}

void advanceSources() {
    constexpr float dt=1.f/TICRATE;
    const float supply=settings.weather?rainNow:0.f;
    for(size_t i=0;i<leaks.size();++i) {
        auto &l=leaks[i];
        const auto &s=sectors[l.sector];
        l.supported=validSector(l.skySource)&&sectors[l.skySource].ceilingpic==skyflatnum&&
            floorAllowed(l.sector)&&s.ceilingpic!=skyflatnum&&
            units(s.ceilingheight)-units(s.floorheight)>=72.f&&
            cachedSupport(leakSupport[i],l.sector,l.sector,HFCount_WearLeak,[&] {
                const float top=units(s.ceilingheight);
                return solidFloorPoint(l.sector,l.x,l.y)&&
                    (!SV_Active()||(!wearEdited(l.x,l.y,top)&&!wearEdited(l.x,l.y,top+1.f)));
            });
        l.moisture=rainfx::approach(l.moisture,l.supported?supply:0.f,dt,rainfx::leakSoak,rainfx::drySeconds);
        l.dripReserve=rainfx::approach(l.dripReserve,l.supported?supply:0.f,dt,rainfx::leakSoak,rainfx::leakDrain);
    }
    for(size_t i=0;i<windowDrips.size();++i) {
        auto &d=windowDrips[i];
        const auto &room=sectors[d.sector],&frame=sectors[d.frame];
        d.supported=floorAllowed(d.sector,true)&&
            units(frame.floorheight)>units(room.floorheight)+2.f&&
            units(std::min(room.ceilingheight,frame.ceilingheight))>units(frame.floorheight)+4.f&&
            cachedSupport(windowSupport[i],d.sector,d.frame,HFCount_WearWindow,[&] {
                const float x=d.x-d.dx,y=d.y-d.dy;
                if(!solidFloorPoint(d.sector,d.x,d.y)||!solidFloorPoint(d.sector,x,y)||
                   crossesRainBarrier(d.sector,-1,x,y,d.dx,d.dy))return false;
                const float top=units(frame.floorheight);
                if(!SV_Active())return true;
                const float floor=units(room.floorheight);
                return !wearEdited(x,y,top)&&wearTrace(x,y,top,0,0,floor+.5f-top,nullptr,nullptr)>=1.f&&
                    wearTrace(x,y,top,d.dx,d.dy,floor+.5f-top,nullptr,nullptr)>=1.f;
            });
    }
    for(size_t i=0;i<runoff.size();++i) {
        auto &e=runoff[i];
        e.supported=runoffOpening(e)&&floorAllowed(e.upper)&&floorAllowed(e.lower,true)&&
            cachedSupport(runoffSupport[i],e.upper,e.lower,HFCount_WearRunoff,[&] {
                e.approach=0.f;e.wallSupported=false;
                if(!runoffPath(e))return false;
                const float x=e.upperX-e.ty*3.f,y=e.upperY+e.tx*3.f;
                e.wallSupported=runoffWall(e.line,e.lower,2,x,y,-e.ty,e.tx,
                    units(sectors[e.lower].floorheight),units(sectors[e.upper].floorheight));
                // Bound the full damp channel on the upper side of the lip.
                const float lipX=e.upperX-e.ty*2.f,lipY=e.upperY+e.tx*2.f;
                for(float depth:{14.f,8.f,4.f}) {
                    bool clear=true;
                    for(float u:{-3.f,0.f,3.f}) {
                        const float x=lipX+e.tx*u,y=lipY+e.ty*u;
                        clear=clear&&solidFloorPoint(e.upper,x,y)&&
                            solidFloorPoint(e.upper,x+e.ty*depth,y-e.tx*depth)&&
                            !crossesRainBarrier(e.upper,e.line,x,y,e.ty*depth,-e.tx*depth);
                    }
                    if(clear) {e.approach=depth;break;}
                }
                return true;
            });
    }
    if(leveltime%rainfx::runoffInterval==0) {
        std::array<std::array<float,rainfx::runoffHops>,rainfx::maxRunoff> previous{};
        std::array<std::array<float,rainfx::runoffHops>,rainfx::maxRunoff> previousBlood{};
        for(size_t i=0;i<runoff.size();++i)if(runoff[i].supported) {
            previous[i]=runoff[i].moisture;previousBlood[i]=runoff[i].bloodMoisture;
        }
        for(size_t i=0;i<runoff.size();++i) {
            auto &e=runoff[i];
            std::array<float,rainfx::runoffHops> input{};
            if(e.supported&&settings.weather) {
                input[0]=rainfx::unit((baseWetness(e.upper,e.upperX,e.upperY)-.25f)/.55f);
                for(const auto &link:runoffLinks[i]) {
                    if(link.index<0)break;
                    const auto &up=runoff[link.index];
                    const auto &stored=previous[link.index];
                    if(*std::max_element(stored.begin(),stored.end())<=rainfx::rainThreshold)continue;
                    const float z=units(sectors[e.upper].floorheight)+.5f;
                    if(SV_Active()&&wearTrace(up.lowerX,up.lowerY,z,e.upperX-up.lowerX,e.upperY-up.lowerY,0,
                                            nullptr,nullptr)<1.f)continue;
                    for(size_t hop=1;hop<input.size();++hop)
                        input[hop]=std::max(input[hop],stored[hop-1]*rainfx::runoffTransfer*link.proximity);
                }
            }
            for(size_t hop=0;hop<input.size();++hop)
                e.moisture[hop]=rainfx::approach(e.moisture[hop],input[hop],
                    dt*rainfx::runoffInterval,rainfx::runoffSoak,rainfx::runoffDry);
            e.amount=*std::max_element(e.moisture.begin(),e.moisture.end());
            // Independent atmospheric blood reserve: never feeds water puddles,
            // surface wetness, blood washout or the native combat blood system.
            std::array<float,rainfx::runoffHops> bloodInput{};
            if(bloodRainActive()&&e.supported&&settings.rainRunoff) {
                bloodInput[0]=bloodHellMistNow*outdoorWetFactor(e.upper,e.upperX,e.upperY);
                for(const auto &link:runoffLinks[i]) {
                    if(link.index<0)break;
                    const auto &up=runoff[link.index];
                    const auto &stored=previousBlood[link.index];
                    if(*std::max_element(stored.begin(),stored.end())<=rainfx::rainThreshold)continue;
                    const float z=units(sectors[e.upper].floorheight)+.5f;
                    if(SV_Active()&&wearTrace(up.lowerX,up.lowerY,z,e.upperX-up.lowerX,e.upperY-up.lowerY,0,nullptr,nullptr)<1.f)continue;
                    for(size_t hop=1;hop<bloodInput.size();++hop)
                        bloodInput[hop]=std::max(bloodInput[hop],stored[hop-1]*rainfx::runoffTransfer*link.proximity);
                }
            }
            for(size_t hop=0;hop<bloodInput.size();++hop)
                e.bloodMoisture[hop]=bloodRainActive()?rainfx::approach(e.bloodMoisture[hop],bloodInput[hop],
                    dt*rainfx::runoffInterval,rainfx::roofSoak,rainfx::bloodDrain):0.f;
            e.bloodAmount=*std::max_element(e.bloodMoisture.begin(),e.bloodMoisture.end());
        }
    }
    using Origin=RainPuddleSite::Origin;
    for(size_t i=0;i<puddles.size();++i) {
        auto &p=puddles[i];
        float moisture=0;
        if(floorAllowed(p.sector)&&cachedSupport(puddleSupport[i],p.sector,p.sector,HFCount_WearPuddle,[&] {
            return supportedDisk(p.sector,p.x,p.y,p.maxRadius*1.25f+3.f);
        })) {
            switch(p.origin) {
            case Origin::Outdoor: {
                const float exposure=outdoorWetFactor(p.sector,p.x,p.y);
                if(exposure>0.f)moisture=wetNow*(.30f+.70f*exposure);
                break;
            }
            case Origin::Window: {
                const auto &d=windowDrips[p.source];
                if(d.supported)moisture=paneSoak(d.pane);
                break;
            }
            case Origin::Leak:
                if(leaks[p.source].supported)moisture=leaks[p.source].moisture;
                break;
            case Origin::Runoff:
                if(runoff[p.source].supported)moisture=runoff[p.source].amount;
                break;
            case Origin::Portal: {
                const auto &portal=portals[p.source];
                if(portal.supported)moisture=portal.moisture*(.55f+.45f*portalCoverage(portal,p.x,p.y));
                break;
            }
            }
        }
        p.amount=rainfx::puddleAmount(moisture);
        p.radius=rainfx::puddleRadius(p.maxRadius,p.amount);
    }
}

bool wearOn() {
    return worldPending&&wearReady()&&(settings.windowStreaks||settings.weather);
}

void packWear(int options) {
    dynamicRecords.clear();
    wearCounts.assign(numsectors,0);
    newCounts.assign(numsectors,0);
    writeOffsets.resize(numsectors);
    const auto addRain=[](const Record &r) {
        if(newCounts[r.sector]>=rainfx::maxRecordsPerSector)return;
        ++newCounts[r.sector];
        dynamicRecords.push_back(r);
    };
    for(const Inside &in:insides) {
        const float soak=paneSoak(in.pane);
        if(soak<.01f)continue;
        if(settings.windowStreaks)dynamicRecords.push_back({in.inner,
            {float(WEAR_STREAK),float(in.key),floorZ(&sectors[in.frame]),(in.metal?-1.f:1.f)*soak},
            {in.ax,in.ay,in.bx,in.by}});
    }
    if(settings.weather&&supportRevision==geometryRevision()) {
        for(const auto &l:leaks)if(l.supported&&l.moisture>rainfx::moistureThreshold)
            addRain({l.sector,{float(WEAR_CRACK),l.x,l.y,14.f+6.f*hashUnit(1,0,l.seed)},
                     {float(l.seed&0xffffu),0,0,0}});
        if(settings.rainPuddles)for(const auto &p:puddles)
            if(p.amount>rainfx::moistureThreshold&&floorAllowed(p.sector))
                addRain({p.sector,{float(WEAR_PUDDLE),p.x,p.y,p.radius},{float(p.seed&0xffffu),0,0,p.amount}});
        for(const auto &p:portals)if(p.supported&&p.moisture>rainfx::moistureThreshold)
            addRain({p.sector,{float(WEAR_WET),p.reach,1.f,p.moisture},
                     {p.ax,p.ay,p.ax+p.tx*p.length,p.ay+p.ty*p.length}});
        if(settings.rainRunoff)for(const auto &e:runoff) {
            if(!e.supported||e.amount<.05f||e.approach<=0.f||!runoffOpening(e))continue;
            const float x=e.upperX-e.ty*2.f,y=e.upperY+e.tx*2.f;
            addRain({e.upper,{float(WEAR_WET),e.approach,1.f,e.amount},
                     {x-3.f*e.tx,y-3.f*e.ty,x+3.f*e.tx,y+3.f*e.ty}});
        }
    }

    if(settings.windowStreaks)for(const auto &r:streaks)++wearCounts[r.sector];
    for(const auto &r:dynamicRecords)++wearCounts[r.sector];
    packedWear.resize(numsectors);
    size_t first=numsectors;
    for(int sector=0;sector<numsectors;++sector) {
        packedWear[sector]={float(numsectors+first),float(wearCounts[sector]),0,
                            float(hash32(uint32_t(sector)*2654435761u)&0xffffu)};
        writeOffsets[sector]=first;
        first+=2*wearCounts[sector];
    }
    packedWear.resize(first);
    const auto store=[](const Record &r) {
        packedWear[writeOffsets[r.sector]++]=r.a;
        packedWear[writeOffsets[r.sector]++]=r.b;
    };
    if(settings.windowStreaks)for(const auto &r:streaks)store(r);
    for(const auto &r:dynamicRecords)store(r);
    packedTic=wearTic;
    packedOptions=options;
}
} // namespace

void watchWear() {
    if(gamestate!=GS_LEVEL||levelSerial!=r_levelserial)return;
    if(wearLevelSerial!=r_levelserial) {
        wearShutdown();
        wearLevelSerial=r_levelserial;
    }
    if(wearTic==leveltime)return;
    if(!built||wearPaneSerial!=windowPaneSerial()) {
        wearPaneSerial=windowPaneSerial();
        built=true;
        buildStreaks();
        leaksFound=sitesBuilt=portalsBuilt=roofSitesBuilt=false;
        packedTic=-1;
        dynamicRecords.reserve(insides.size()*3+rainfx::maxPuddles+rainfx::maxRunoff+rainfx::maxLeaks);
    }
    wearTic=leveltime;
    if(!portalsBuilt)buildPortals();
    supportRevision=geometryRevision();
    advancePortals();
    const size_t cells=size_t(mapWidth)*mapHeight;
    if((settings.weather||bloodRainActive())&&cells&&seamCells.size()>=cells&&contactCells.size()>=cells*4) {
        if(!leaksFound)findLeaks();
        if(!sitesBuilt) {buildRainSites();sitesBuilt=true;}
        if(!roofSitesBuilt)buildRoofRunoff();
    }
    advanceSources();
    advanceRoofRunoff();
}

float rainExposureAt(int sector,float x,float y) {
    if(!settings.weather||rainNow<=rainfx::rainThreshold||!validSector(sector))return 0;
    float result=outdoorRainExposureAt(sector,x,y);
    if(!wearReady()||result>=.999f)return result;
    result=std::max(result,portalWetness(sector,x,y,true));
    for(const auto &l:leaks)if(l.supported&&l.sector==sector)
        result=std::max(result,.35f*std::min(rainNow,l.dripReserve)*
            rainfx::unit(1.f-std::hypot(x-l.x,y-l.y)/5.f));
    return result;
}

float wallRainExposureAt(int sector,int wallKey,float x,float y,float z) {
    if(!validSector(sector))return 0;
    if(sectors[sector].ceilingpic==skyflatnum)return outdoorRainExposureAt(sector,x,y);
    if(!wearReady()||!settings.weatherPenetration)return 0;
    float result=0;
    const float floor=units(sectors[sector].floorheight);
    for(int index:insideBySector[sector]) {
        const auto &in=insides[index];
        const float input=paneRainInput(in.pane);
        if(input<=0||!windowOpening(in)||!weatherLineClear(in.key/2,true))continue;
        const float sill=units(sectors[in.frame].floorheight);
        const float top=std::min(units(sectors[in.frame].ceilingheight),units(sectors[in.inner].ceilingheight));
        const float lower=wallKey==in.key?floor:std::max(floor,sill-12.f);
        if(z>=lower&&z<=top) {
            if(wallKey==in.key)result=std::max(result,input*insideCoverage(in,sector,x,y,8.f));
            else result=std::max(result,portalWetness(sector,x,y,true));
        }
    }
    return result;
}

float surfaceWetnessAt(int sector,float x,float y) {
    if(!settings.weather||!validSector(sector)||levelSerial!=r_levelserial)return 0;
    if(!wearReady())return wetNow*outdoorWetFactor(sector,x,y);
    float result=baseWetness(sector,x,y);
    if(!sitesBuilt)return result;
    for(int i:puddlesBySector[sector]) {
        const auto &p=puddles[i];
        if(p.radius>0&&std::hypot(x-p.x,y-p.y)<p.radius)result=std::max(result,p.amount);
    }
    for(int i:runoffIntoSector[sector]) {
        const auto &e=runoff[i];
        if(e.supported)result=std::max(result,e.amount*rainfx::unit(1.f-std::hypot(x-e.lowerX,y-e.lowerY)/12.f));
    }
    return result;
}

bool rainSoaked(int sector,float x,float y) {
    return wearReady()&&validSector(sector)&&portalWetness(sector,x,y,false)>=.3f;
}

const std::vector<RainPortal> &rainPortals() {
    static const std::vector<RainPortal> none;
    return settings.weatherPenetration&&wearReady()&&supportRevision==geometryRevision()?portals:none;
}

bool rainPortalPath(const RainPortal &p,float along,float reach,float z0,float z1) {
    if(along<0.f||along>p.length||reach<0.f||reach>p.reach||z0<p.bottom||z0>=p.top)return false;
    const float x=p.ax+p.tx*along,y=p.ay+p.ty*along;
    const auto &room=sectors[p.sector];
    if(z1<floorZ(&room)||z1>=ceilZ(&room)||!ownsFloor(p.sector,x+p.ty*reach,y-p.tx*reach))return false;
    if(!SV_Active())return true;
    const float back=p.sourceDepth;
    return wearTrace(x-p.ty*back,y+p.tx*back,z0,p.ty*back,-p.tx*back,0,nullptr,nullptr)>=1.f&&
        wearTrace(x,y,z0,p.ty*reach,-p.tx*reach,z1-z0,nullptr,nullptr)>=1.f;
}

bool rainPuddleContains(int sector,float x,float y,int *site) {
    if(!settings.weather||!settings.rainPuddles||!wearReady()||!sitesBuilt||!validSector(sector)||
       puddlesBySector[sector].empty())return false;
    for(int i:puddlesBySector[sector]) {
        const auto &p=puddles[i];
        if(p.amount<=rainfx::moistureThreshold)continue;
        const float dx=x-p.x,dy=y-p.y;
        if(dx*dx+dy*dy<=p.radius*p.radius*.75f*.75f&&floorAllowed(sector)) {
            if(site)*site=i;
            return true;
        }
    }
    return false;
}

const std::vector<CeilingLeak> &ceilingLeaks() {
    static const std::vector<CeilingLeak> none;
    return settings.weather&&wearReady()&&supportRevision==geometryRevision()?leaks:none;
}
const std::vector<RainPuddleSite> &rainPuddles() {
    static const std::vector<RainPuddleSite> none;
    return settings.weather&&wearReady()&&supportRevision==geometryRevision()?puddles:none;
}
const std::vector<WindowDripSite> &windowDripSites() {
    static const std::vector<WindowDripSite> none;
    return settings.weather&&wearReady()&&supportRevision==geometryRevision()?windowDrips:none;
}
const std::vector<RainRunoffEdge> &rainRunoffEdges() {
    static const std::vector<RainRunoffEdge> none;
    return (settings.weather||bloodRainActive())&&wearReady()&&supportRevision==geometryRevision()?runoff:none;
}
const std::vector<RoofRunoffSite> &roofRunoffSites() {
    static const std::vector<RoofRunoffSite> none;
    return settings.weatherPenetration&&(settings.weather||bloodRainActive())&&wearReady()&&
        supportRevision==geometryRevision()?roofRunoff:none;
}

float wearBase() {return wearOn()?float(numsectors):0.f;}

void appendWear(std::vector<std::array<float,4>> &info) {
    if(!wearOn()||info.size()!=size_t(numsectors))return;
    const int options=(settings.weather?1:0)|(settings.windowStreaks?2:0)|
        (settings.rainPuddles?4:0)|(settings.rainRunoff?8:0)|(supportRevision==geometryRevision()?16:0);
    if(packedTic!=wearTic||packedOptions!=options)packWear(options);
    info.insert(info.end(),packedWear.begin(),packedWear.end());
}

void wearShutdown() {
    streaks.clear();insides.clear();leaks.clear();puddles.clear();windowDrips.clear();runoff.clear();roofRunoff.clear();roofSitesBuilt=false;
    insideBySector.clear();puddlesBySector.clear();runoffIntoSector.clear();runoffLinks.clear();
    portals.clear();portalsIntoSector.clear();portalsBuilt=false;
    dynamicRecords.clear();wearCounts.clear();newCounts.clear();writeOffsets.clear();packedWear.clear();
    built=leaksFound=sitesBuilt=false;
    supportRevision=0;
    wearTic=packedTic=packedOptions=-1;
    wearLevelSerial=wearPaneSerial=~0u;
}
} // namespace doom3d
