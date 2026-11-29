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
#include "rain_rules.h"
#include "footprint_rules.h"
#include "../material_light_coverage.h"
#include <deque>
#include "../../../map_world.h"
extern "C" {
#include "p_solid.h"
}
extern const lab::MapWorld *SV_MapWorld();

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
    float ax,ay,bx,by,tx,ty,length,depth;
    bool metal,facesInside;
};
std::vector<Inside> insides;
std::vector<CeilingLeak> leaks;
bool leaksFound=false,sitesBuilt=false;
std::vector<std::vector<int>> insideBySector,puddlesBySector,runoffIntoSector;
std::vector<RainPuddleSite> puddles;
std::vector<WindowDripSite> windowDrips;
std::vector<RainRunoffEdge> runoff;
struct RunoffLink { int index=-1; float proximity=0; };
std::vector<std::array<RunoffLink,4>> runoffLinks;
std::vector<Record> dynamicRecords;
std::vector<int> wearCounts,newCounts;
std::vector<size_t> writeOffsets;
std::vector<std::array<float,4>> packedWear;
int wearTic=-1,packedTic=-1,packedOptions=-1;
unsigned supportRevision=0;

struct Support {
    unsigned revision=~0u;
    fixed_t floor=0,ceiling=0,otherFloor=0,otherCeiling=0;
    bool valid=false;
};
std::array<Support,rainfx::maxPuddles> puddleSupport;
std::array<Support,rainfx::maxWindowDrips> windowSupport;
std::array<Support,rainfx::maxRunoff> runoffSupport;
std::array<Support,rainfx::maxLeaks> leakSupport;

bool validSector(int sector) {return sector>=0&&sector<numsectors;}
bool wearReady() {
    return gamestate==GS_LEVEL&&levelSerial==r_levelserial&&wearLevelSerial==r_levelserial&&
        wearPaneSerial==windowPaneSerial()&&built;
}
unsigned geometryRevision() {
    const auto *world=SV_MapWorld();
    return world?world->revision():0;
}

template<class Validate>
bool cachedSupport(Support &cache,int sector,int other,Validate validate) {
    const auto &s=sectors[sector];
    const auto &adjacent=sectors[other];
    if(cache.revision!=supportRevision||cache.floor!=s.floorheight||cache.ceiling!=s.ceilingheight||
       cache.otherFloor!=adjacent.floorheight||cache.otherCeiling!=adjacent.ceilingheight) {
        cache={supportRevision,s.floorheight,s.ceilingheight,adjacent.floorheight,
               adjacent.ceilingheight,validate()};
    }
    return cache.valid;
}

bool floorAllowed(int sector,bool allowWater=false) {
    if(!validSector(sector))return false;
    const auto &s=sectors[sector];
    if(s.floorpic<0||s.floorpic>=numflats||s.floorpic==skyflatnum||s.ceilingheight<=s.floorheight||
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

bool solidFloorPoint(int sector,float x,float y) {
    if(std::abs(x)>=32767.f||std::abs(y)>=32767.f)return false;
    const auto *sub=R_PointInSubsector(fixed_t(x*FRACUNIT),fixed_t(y*FRACUNIT));
    if(!sub||sub->sector!=&sectors[sector])return false;
    const size_t leaf=sub-subsectors;
    if(leaf>=floors.size()||floors[leaf].size()<3||
       !doom_material_light::insideConvex(floors[leaf],x,y))return false;
    const float z=units(sectors[sector].floorheight);
    return !SV_Active()||(!SV_Edited(x,y,z)&&!SV_Edited(x,y,z-2.f)&&
        SV_Trace(x,y,z+2.f,0,0,-4.f,nullptr,nullptr)<1.f);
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
            // Blown in, the rain reaches about a third of the opening's height past the sill.
            float depth=std::clamp((p.top-floorZ(&sectors[p.inner]))*0.45f,16.0f,72.0f);
            const float length=std::hypot(jx-ix,jy-iy);
            if(length<1.f)continue;
            const float tx=(jx-ix)/length,ty=(jy-iy)/length;
            const bool facesInside=ty*p.inX-tx*p.inY>=.5f;
            insideBySector[p.frame].push_back(int(insides.size()));
            insideBySector[p.inner].push_back(int(insides.size()));
            insides.push_back({i,p.frame,p.inner,int(&in-lines)*2+s,ix,iy,jx,jy,
                               tx,ty,length,depth,metalWall(sides[in.sidenum[s]].bottomtexture),facesInside});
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

bool runoffOpening(const RainRunoffEdge &edge) {
    const auto &upper=sectors[edge.upper],&lower=sectors[edge.lower];
    const float step=units(upper.floorheight)-units(lower.floorheight);
    return !(lines[edge.line].flags&ML_BLOCKING)&&step>=4.f&&step<=32.f&&
        units(std::min(upper.ceilingheight,lower.ceilingheight))>units(upper.floorheight)+4.f;
}

bool crossesRainBarrier(int sector,int opening,float x,float y,float dx,float dy) {
    const auto &s=sectors[sector];
    for(int k=0;k<s.linecount;++k) {
        const auto &line=*s.lines[k];
        if(int(&line-lines)==opening)continue;
        if(line.frontsector==line.backsector&&!(line.flags&ML_BLOCKING))continue;
        const float ax=units(line.v1->x),ay=units(line.v1->y);
        const float ex=units(line.v2->x)-ax,ey=units(line.v2->y)-ay;
        const float det=dx*ey-dy*ex;
        if(std::abs(det)<.001f)continue;
        const float ox=ax-x,oy=ay-y;
        const float t=(ox*ey-oy*ex)/det,u=(ox*dy-oy*dx)/det;
        if(t>0.f&&t<1.f&&u>=0.f&&u<=1.f)return true;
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
    return SV_Trace(e.upperX,e.upperY,top+1.f,dx,dy,0,nullptr,nullptr)>=1.f&&
        SV_Trace(e.lowerX+11.f*e.ty,e.lowerY-11.f*e.tx,top,-11.f*e.ty,11.f*e.tx,
                 floor+.5f-top,nullptr,nullptr)>=1.f;
}

void addPuddle(int sector,float x,float y,float radius,uint32_t seed,RainPuddleSite::Origin origin,int source=-1) {
    if(puddles.size()>=rainfx::maxPuddles||!floorAllowed(sector))return;
    const auto &nearby=puddlesBySector[sector];
    if(nearby.size()>=rainfx::maxRecordsPerSector-1)return;
    for(int index:nearby) {
        const auto &other=puddles[index];
        if(std::hypot(x-other.x,y-other.y)<std::max(radius,other.maxRadius))return;
    }
    while(radius>=7.f&&!supportedDisk(sector,x,y,1.25f*radius+2.f))radius-=2.f;
    if(radius<7.f)return;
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

    // Spread admission across panes before assigning a second drip to wide ones.
    std::vector<int> insideOrder(insides.size());
    for(size_t i=0;i<insides.size();++i)insideOrder[i]=int(i);
    std::sort(insideOrder.begin(),insideOrder.end(),[](int a,int b) {
        return hash32(uint32_t(insides[a].key))<hash32(uint32_t(insides[b].key));
    });
    std::vector<int> paneSites(windowPaneCount(),0);
    for(int pass=0;pass<2;++pass)for(int i:insideOrder) {
        if(windowDrips.size()>=rainfx::maxWindowDrips)break;
        const Inside &in=insides[i];
        if(!in.facesInside||paneSites[in.pane]!=pass||!windowOpening(in)||in.length<(pass?56.f:12.f))continue;
        const uint32_t seed=hash32(uint32_t(in.key)^0x9de09cf3u^uint32_t(pass));
        const float along=in.length*(pass?.72f:.36f+.12f*hashUnit(i,0,seed));
        const float x=in.ax+in.tx*along+in.ty*12.f,y=in.ay+in.ty*along-in.tx*12.f;
        if(!floorAllowed(in.inner,true)||!solidFloorPoint(in.inner,x,y))continue;
        ++paneSites[in.pane];
        const int source=int(windowDrips.size());
        windowDrips.push_back({in.pane,in.frame,in.inner,x,y,in.ty*10.f,-in.tx*10.f,seed});
        if(puddles.size()<48)addPuddle(in.inner,x,y,10.f,seed,Origin::Window,source);
    }
    for(size_t i=0;i<leaks.size();++i) {
        const auto &l=leaks[i];
        addPuddle(l.sector,l.x,l.y,11.f,l.seed,Origin::Leak,int(i));
    }

    // Walk only short descending chains rooted at an outdoor, window or leak sector.
    std::vector<int> frontier,depth(numsectors,-1);
    for(int sector=0;sector<numsectors;++sector) {
        if(!floorAllowed(sector))continue;
        if(sectors[sector].ceilingpic!=skyflatnum&&insideBySector[sector].empty()&&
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
            RainRunoffEdge edge{index,upper,lower,x+ty*3.f,y-tx*3.f,x-ty*12.f,y+tx*12.f,tx,ty,seed};
            if(!runoffOpening(edge)||!solidFloorPoint(lower,x-ty*3.f,y+tx*3.f)||!runoffPath(edge))continue;
            runoffIntoSector[lower].push_back(int(runoff.size()));
            if(puddles.size()<84)addPuddle(lower,edge.lowerX,edge.lowerY,10.f,seed,Origin::Runoff,int(runoff.size()));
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
        if(wet<.60f)continue;
        const float score=40.f*wet+clearance+8.f*hashUnit(int(cell%mapWidth),int(cell/mapWidth),0x3bdeffabu);
        auto &best=candidates[sector];
        if(score>best[0].score) {best[1]=best[0];best[0]={cell,score};}
        else if(score>best[1].score)best[1]={cell,score};
    }
    // Keep outdoor capacity even on maps with many potential indoor sources.
    for(int pass=0;pass<2;++pass)for(int sector:frontier) {
        if(puddles.size()>=rainfx::maxPuddles)break;
        const Candidate best=candidates[sector][pass];
        if(best.score==0)continue;
        const float x=mapOrigin[0]+(float(best.cell%mapWidth)+.5f)*mapCell;
        const float y=mapOrigin[1]+(float(best.cell/mapWidth)+.5f)*mapCell;
        const float radius=std::clamp((contactCells[best.cell*4]*(48.f/255.f)-2.f)/1.25f,8.f,20.f);
        addPuddle(sector,x,y,radius,hash32(uint32_t(best.cell)^0x173da59bu),Origin::Outdoor);
    }
}

float indoorWetness(int sector,float x,float y) {
    float result=0;
    for(int index:insideBySector[sector]) {
        const auto &in=insides[index];
        const float soak=paneSoak(in.pane);
        if(soak<=0||!windowOpening(in))continue;
        result=std::max(result,soak*insideCoverage(in,sector,x,y,in.depth*(.25f+.75f*soak)));
    }
    return result;
}

float baseWetness(int sector,float x,float y) {
    float result=wetNow*outdoorWetFactor(sector,x,y);
    result=std::max(result,indoorWetness(sector,x,y));
    for(const auto &l:leaks)if(l.supported&&l.sector==sector) {
        const float influence=rainfx::unit(1.f-std::hypot(x-l.x,y-l.y)/16.f);
        result=std::max(result,l.moisture*influence);
    }
    return result;
}

void advanceSources() {
    constexpr float dt=1.f/TICRATE;
    const float supply=settings.weather?rainNow:0.f;
    supportRevision=geometryRevision();
    for(size_t i=0;i<leaks.size();++i) {
        auto &l=leaks[i];
        const auto &s=sectors[l.sector];
        l.supported=validSector(l.skySource)&&sectors[l.skySource].ceilingpic==skyflatnum&&
            floorAllowed(l.sector)&&s.ceilingpic!=skyflatnum&&
            units(s.ceilingheight)-units(s.floorheight)>=72.f&&
            cachedSupport(leakSupport[i],l.sector,l.sector,[&] {
                const float top=units(s.ceilingheight);
                return solidFloorPoint(l.sector,l.x,l.y)&&
                    (!SV_Active()||(!SV_Edited(l.x,l.y,top)&&!SV_Edited(l.x,l.y,top+1.f)));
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
            cachedSupport(windowSupport[i],d.sector,d.frame,[&] {
                const float x=d.x-d.dx,y=d.y-d.dy;
                if(!solidFloorPoint(d.sector,d.x,d.y)||!solidFloorPoint(d.sector,x,y)||
                   crossesRainBarrier(d.sector,-1,x,y,d.dx,d.dy))return false;
                const float top=units(frame.floorheight);
                if(!SV_Active())return true;
                const float floor=units(room.floorheight);
                return !SV_Edited(x,y,top)&&SV_Trace(x,y,top,d.dx,d.dy,floor+.5f-top,nullptr,nullptr)>=1.f;
            });
    }
    for(size_t i=0;i<runoff.size();++i) {
        auto &e=runoff[i];
        e.supported=runoffOpening(e)&&floorAllowed(e.upper)&&floorAllowed(e.lower,true)&&
            cachedSupport(runoffSupport[i],e.upper,e.lower,[&] {return runoffPath(e);});
    }
    if(leveltime%rainfx::runoffInterval==0) {
        std::array<std::array<float,rainfx::runoffHops>,rainfx::maxRunoff> previous{};
        for(size_t i=0;i<runoff.size();++i)if(runoff[i].supported)previous[i]=runoff[i].moisture;
        for(size_t i=0;i<runoff.size();++i) {
            auto &e=runoff[i];
            std::array<float,rainfx::runoffHops> input{};
            if(e.supported&&settings.weather) {
                input[0]=rainfx::unit((baseWetness(e.upper,e.upperX,e.upperY)-.55f)/.45f);
                for(const auto &link:runoffLinks[i]) {
                    if(link.index<0)break;
                    const auto &up=runoff[link.index];
                    const auto &stored=previous[link.index];
                    if(*std::max_element(stored.begin(),stored.end())<=rainfx::rainThreshold)continue;
                    const float z=units(sectors[e.upper].floorheight)+.5f;
                    if(SV_Active()&&SV_Trace(up.lowerX,up.lowerY,z,e.upperX-up.lowerX,e.upperY-up.lowerY,0,
                                            nullptr,nullptr)<1.f)continue;
                    for(size_t hop=1;hop<input.size();++hop)
                        input[hop]=std::max(input[hop],stored[hop-1]*rainfx::runoffTransfer*link.proximity);
                }
            }
            for(size_t hop=0;hop<input.size();++hop)
                e.moisture[hop]=rainfx::approach(e.moisture[hop],input[hop],
                    dt*rainfx::runoffInterval,rainfx::runoffSoak,rainfx::runoffDry);
            e.amount=*std::max_element(e.moisture.begin(),e.moisture.end());
        }
    }
    using Origin=RainPuddleSite::Origin;
    for(size_t i=0;i<puddles.size();++i) {
        auto &p=puddles[i];
        float moisture=0;
        if(floorAllowed(p.sector)&&cachedSupport(puddleSupport[i],p.sector,p.sector,[&] {
            return supportedDisk(p.sector,p.x,p.y,p.maxRadius*1.25f+2.f);
        })) {
            switch(p.origin) {
            case Origin::Outdoor: moisture=wetNow*outdoorWetFactor(p.sector,p.x,p.y);break;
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
            }
        }
        p.amount=rainfx::puddleAmount(moisture);
        p.radius=p.maxRadius*std::sqrt(p.amount);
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
        for(int sector:{in.frame,in.inner})dynamicRecords.push_back({sector,
            {float(WEAR_WET),in.depth*(.25f+.75f*soak),0,std::min(1.f,.5f+soak)},
            {in.ax,in.ay,in.bx,in.by}});
    }
    if(settings.weather&&supportRevision==geometryRevision()) {
        for(const auto &l:leaks)if(l.supported&&l.moisture>rainfx::moistureThreshold)
            addRain({l.sector,{float(WEAR_CRACK),l.x,l.y,14.f+6.f*hashUnit(1,0,l.seed)},
                     {float(l.seed&0xffffu),0,0,0}});
        if(settings.rainPuddles)for(const auto &p:puddles)
            if(p.amount>rainfx::moistureThreshold&&floorAllowed(p.sector))
                addRain({p.sector,{float(WEAR_PUDDLE),p.x,p.y,p.radius},{float(p.seed&0xffffu),0,0,p.amount}});
        if(settings.rainRunoff)for(const auto &e:runoff) {
            if(!e.supported||e.amount<.05f||!runoffOpening(e))continue;
            addRain({e.upper,{float(WEAR_WET),5.f,0,e.amount},
                     {e.upperX-4.f*e.tx,e.upperY-4.f*e.ty,e.upperX+4.f*e.tx,e.upperY+4.f*e.ty}});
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
    if(!built||wearPaneSerial!=windowPaneSerial()) {
        wearPaneSerial=windowPaneSerial();
        built=true;
        buildStreaks();
        leaksFound=sitesBuilt=false;
        packedTic=-1;
        dynamicRecords.reserve(insides.size()*3+rainfx::maxPuddles+rainfx::maxRunoff+rainfx::maxLeaks);
    }
    if(wearTic==leveltime)return;
    wearTic=leveltime;
    const size_t cells=size_t(mapWidth)*mapHeight;
    if(settings.weather&&cells&&seamCells.size()>=cells&&contactCells.size()>=cells*4) {
        if(!leaksFound)findLeaks();
        if(!sitesBuilt) {buildRainSites();sitesBuilt=true;}
    }
    advanceSources();
}

float rainExposureAt(int sector,float x,float y) {
    if(!settings.weather||rainNow<=rainfx::rainThreshold||!validSector(sector))return 0;
    float result=outdoorRainExposureAt(sector,x,y);
    if(!wearReady()||result>=.999f)return result;
    for(int index:insideBySector[sector]) {
        const auto &in=insides[index];
        const float input=paneRainInput(in.pane);
        if(input>0&&windowOpening(in))
            result=std::max(result,input*insideCoverage(in,sector,x,y,in.depth*(.25f+.75f*input)));
    }
    for(const auto &l:leaks)if(l.supported&&l.sector==sector)
        result=std::max(result,.35f*std::min(rainNow,l.dripReserve)*
            rainfx::unit(1.f-std::hypot(x-l.x,y-l.y)/5.f));
    return result;
}

float wallRainExposureAt(int sector,int wallKey,float x,float y,float z) {
    if(!validSector(sector))return 0;
    if(sectors[sector].ceilingpic==skyflatnum)return outdoorRainExposureAt(sector,x,y);
    if(!wearReady())return 0;
    float result=0;
    const float floor=units(sectors[sector].floorheight);
    for(int index:insideBySector[sector]) {
        const auto &in=insides[index];
        const float input=paneRainInput(in.pane);
        if(input<=0||!windowOpening(in))continue;
        const float sill=units(sectors[in.frame].floorheight);
        const float top=std::min(units(sectors[in.frame].ceilingheight),units(sectors[in.inner].ceilingheight));
        const float lower=wallKey==in.key?floor:std::max(floor,sill-12.f);
        if(z>=lower&&z<=top)
            result=std::max(result,input*insideCoverage(in,sector,x,y,in.depth*(.25f+.75f*input)));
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
    if(!wearReady()||!validSector(sector))return false;
    for(int index:insideBySector[sector]) {
        const auto &in=insides[index];
        const float soak=paneSoak(in.pane);
        if(soak>=.3f&&insideCoverage(in,sector,x,y,in.depth*(.25f+.75f*soak))>=.25f)return true;
    }
    return false;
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
    return settings.weather&&wearReady()&&supportRevision==geometryRevision()?runoff:none;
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
    streaks.clear();insides.clear();leaks.clear();puddles.clear();windowDrips.clear();runoff.clear();
    insideBySector.clear();puddlesBySector.clear();runoffIntoSector.clear();runoffLinks.clear();
    dynamicRecords.clear();wearCounts.clear();newCounts.clear();writeOffsets.clear();packedWear.clear();
    built=leaksFound=sitesBuilt=false;
    supportRevision=0;
    wearTic=packedTic=packedOptions=-1;
    wearLevelSerial=wearPaneSerial=~0u;
}
} // namespace doom3d
