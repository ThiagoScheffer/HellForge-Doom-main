/* Background re-bake of lamp light and sun around moving sectors
   (doors, lifts, lowering walls) and shot-out lights. */
#include "internal.h"
#include "frame_workers.h"
#include "../relight_regions.h"
#include "../sky_access.h"

namespace doom3d {
// Moving sectors re-light (settings.movingRelight): bakeMap follows doors,
// lifts and lowering walls, at their exact heights at rest and on an 8-unit
// grid while they move, so things lit by traceStatic see through an open
// door at once. Each change re-bakes, on a background thread, the static
// light within reach of every baked light whose radius touches the sector,
// and the sun on floors and walls up to the distance the sector's opening
// can throw it. Local sky access and occlusion also refresh; bounce, flow
// keeps the level's start; solar aperture volumes refresh in the same worker.
// One re-bake runs at a time; changes meanwhile wait for the next.
struct Relight {
    bool diagnostic=false;
    uint64_t markNs=0,markCalls=0,stripTests=0,sourceTests=0;
    double setupMs=0,workerMs=0;
    std::thread worker;
    std::exception_ptr error;
    std::unique_ptr<FrameWorkers> pool;
    std::atomic<bool> done{false};
    std::atomic<bool> cancelled{false};
    bool running=false,lights=false,only=false,grid=false,sun=false,ambient=false,hasSky=false;
    BakeMap map; // bakeMap as it was when the re-bake started.
    float sunDirection[3]={};
    // Per map cell and wall strip: 1 re-light, 2 re-sun, 4 ambient.
    std::vector<uint8_t> cells,strips,gridCells;
    std::vector<uint8_t> markedSources,markedAreas;
    std::vector<uint8_t> verifyStrips;
    int lightBounds[4],sunBounds[4],ambientBounds[4]; // Marked cells: x0, y0, x1, y1 inclusive.
    std::vector<uint8_t> ambientSkyFlats; // Geometry/material flags captured before launching.
    std::vector<uint8_t> ambientCells; // Two packed bytes per flat cell.
    std::vector<std::vector<uint8_t>> ambientStrips; // Staged alpha only; CPU readers see committed values.
    std::vector<SolarApertureJob> solarApertureJobs; // Staged aperture geometry, revision checked on publication.
    std::vector<int16_t> sunCells; // Floor sun over sunBounds; -1 unchanged.
    std::vector<size_t> gridList;
    std::vector<StaticCell> gridResults;
    // Merged lights that lost shot-out tiles in this re-bake, as they shone
    // and as they shine now (strength 0 when all went), and per sector the
    // floor light they lost and the floor light left after (every other
    // cell each way).
    std::vector<BakeLight> gone,kept;
    std::vector<double> lost,left;
    bool cancelling() const {return cancelled.load(std::memory_order_relaxed);}
} relight;
static std::vector<int> relightPending;
static std::vector<SurfaceLightKey> brokenPending;
static RelightRegions stripRegions;
static unsigned stripRegionsLevel=~0u;
static void prepareStripRegions() {
    if(stripRegionsLevel==r_levelserial)return;
    std::vector<RelightRegions::Entry> entries;entries.reserve(bakeOrder.size());
    for(int index:bakeOrder) {
        const BakeStrip &s=bakeStrips[index];float bx=s.ax+s.dx*s.length,by=s.ay+s.dy*s.length;
        entries.push_back({{std::min(s.ax,bx),std::min(s.ay,by),std::max(s.ax,bx),std::max(s.ay,by)},index});
    }
    stripRegions.reset(std::move(entries));stripRegionsLevel=r_levelserial;
}
void relightBrokenLight(const SurfaceLightKey &cell) {brokenPending.push_back(cell);}
// The height a sector's floor or ceiling takes in bakeMap.
static float bakeHeight(int sector,bool ceiling) {
    float now=units(ceiling?sectors[sector].ceilingheight:sectors[sector].floorheight);
    if((size_t)sector>=oldHeights.size()||oldHeights[sector][ceiling]==now)return now;
    return std::round(now/8)*8;
}
static void markRelight(float x0,float y0,float x1,float y1,uint8_t bit) {
    static const bool legacy=M_CheckParm((char*)"-linearrelightmarks")!=0;
    static const bool verify=M_CheckParm((char*)"-verifyrelightmarks")!=0;
    uint64_t begin=relight.diagnostic?SDL_GetTicksNS():0;
    if(relight.diagnostic)++relight.markCalls;
    int cx0=std::clamp((int)std::floor((x0-mapOrigin[0])/mapCell),0,mapWidth-1),cx1=std::clamp((int)std::floor((x1-mapOrigin[0])/mapCell),0,mapWidth-1);
    int cy0=std::clamp((int)std::floor((y0-mapOrigin[1])/mapCell),0,mapHeight-1),cy1=std::clamp((int)std::floor((y1-mapOrigin[1])/mapCell),0,mapHeight-1);
    for(int y=cy0;y<=cy1;++y)for(int x=cx0;x<=cx1;++x)relight.cells[(size_t)y*mapWidth+x]|=bit;
    int *b=bit==1?relight.lightBounds:bit==2?relight.sunBounds:relight.ambientBounds;
    b[0]=std::min(b[0],cx0);b[1]=std::min(b[1],cy0);b[2]=std::max(b[2],cx1);b[3]=std::max(b[3],cy1);
    auto linear=[&](std::vector<uint8_t> &marked) {for(int index:bakeOrder) {
        const BakeStrip &strip=bakeStrips[index];
        float bx=strip.ax+strip.dx*strip.length,by=strip.ay+strip.dy*strip.length;
        if(std::max(strip.ax,bx)<x0||std::min(strip.ax,bx)>x1||std::max(strip.ay,by)<y0||std::min(strip.ay,by)>y1)continue;
        marked[index]|=bit;
    }};
    if(legacy) {
        if(relight.diagnostic)relight.stripTests+=bakeOrder.size();
        linear(relight.strips);
    } else {
        stripRegions.each({x0,y0,x1,y1},[&](int index){relight.strips[index]|=bit;if(relight.diagnostic)++relight.stripTests;});
    }
    if(verify)linear(relight.verifyStrips);
    if(bit==1&&relight.grid) {
        int gx0=std::clamp((int)std::floor((x0-mapOrigin[0])/staticCell),0,staticWidth-1),gx1=std::clamp((int)std::floor((x1-mapOrigin[0])/staticCell),0,staticWidth-1);
        int gy0=std::clamp((int)std::floor((y0-mapOrigin[1])/staticCell),0,staticHeight-1),gy1=std::clamp((int)std::floor((y1-mapOrigin[1])/staticCell),0,staticHeight-1);
        for(int y=gy0;y<=gy1;++y)for(int x=gx0;x<=gx1;++x)relight.gridCells[(size_t)y*staticWidth+x]=1;
    }
    if(relight.diagnostic)relight.markNs+=SDL_GetTicksNS()-begin;
}
// How much of each sector's floor light the shot-out tiles gave (their
// merged lights before, less what is left of them), against what the
// re-bake left it (every other cell each way, both).
static void measureLoss(Relight &job) {
    static const float up[3]={0,0,1};
    job.lost.assign(numsectors,0);job.left.assign(numsectors,0);
    const int *b=job.lightBounds;
    for(int y=b[1];y<=b[3];y+=2)for(int x=b[0];x<=b[2];x+=2) {
        if(job.cancelling())return;
        size_t i=(size_t)y*mapWidth+x;int sector=seamCells[i].own;
        if(!(job.cells[i]&1)||sector==noSector||job.map.sectors[sector].sky)continue;
        float px=mapOrigin[0]+(x+0.5f)*mapCell,py=mapOrigin[1]+(y+0.5f)*mapCell,before[3]={},after[3]={};
        for(const BakeLight &light:job.gone)addBakedLight(job.map,light,sector,px,py,job.map.sectors[sector].floor+1,up,before);
        for(const BakeLight &light:job.kept)
            if(light.strength>0)addBakedLight(job.map,light,sector,px,py,job.map.sectors[sector].floor+1,up,after);
        job.lost[sector]+=luminance(before)-luminance(after);
    }
    for(double &lost:job.lost)lost=std::max(lost,0.0);
    for(int y=0;y<mapHeight;y+=2)for(int x=0;x<mapWidth;x+=2) {
        if(job.cancelling())return;
        size_t i=(size_t)y*mapWidth+x;int sector=seamCells[i].own;
        if(sector==noSector||job.lost[sector]<=0)continue;
        const uint8_t *cell=flatCell(floorLight,i);
        float rgb[3]={cell[0]/255.0f*2,cell[1]/255.0f*2,cell[2]/255.0f*2};
        job.left[sector]+=luminance(rgb);
    }
}
static bool canRelightLights() {
    return settings.bakedLights&&lightBakeKey>=0&&lightBakeKey==lightBakeInputs()&&
        !bakeGrid.empty()&&wallBakeTexture&&flatLightTexture;
}
static void startRelight() {
    Relight &job=relight;
    job.diagnostic=M_CheckParm((char*)"-profilelighting")!=0;
    uint64_t setupBegin=job.diagnostic?SDL_GetTicksNS():0;
    job.markNs=job.markCalls=job.stripTests=job.sourceTests=0;
    job.lights=canRelightLights();
    job.only=job.lights&&wallDirectionTexture&&flatDirectionTexture; // Directions, as bakeLights made them.
    job.grid=job.lights&&staticSerial==lightBakeSerial&&!staticGrid.empty();
    job.sun=sunBaked&&sunLevel>0&&contactTexture&&wallBakeTexture;
    std::vector<int> pending;pending.swap(relightPending);
    job.ambient=!pending.empty()&&ambientKey>=0&&ambientKey==bakeThingsKey&&
        flatLightTexture&&wallBakeTexture&&!flatLightCells.empty()&&!wallBakeCells.empty();
    job.hasSky=job.ambient&&std::any_of(bakeMap.sectors.begin(),bakeMap.sectors.end(),[](const BakeSector &s){return s.sky;});
    // Shot-out fixtures (shot_lights.cpp) leave the bake. The merged lights
    // they were part of take the tiles left of them (remergeBakeSource), or
    // go dark, at once, as things read them live, and here, with no re-bake
    // reading them; the light they baked changes with this re-bake, where
    // they reached before and where they reach now. Bounce, like the rest
    // the re-bake keeps, stays as the level started.
    std::set<SurfaceLightKey> broken(brokenPending.begin(),brokenPending.end());brokenPending.clear();
    job.gone.clear();job.kept.clear();job.lost.clear();job.left.clear();
    for(size_t n=0;n<bakeSourceKeys.size()&&n<bakeSources.size();++n) {
        if(!broken.count(bakeSourceKeys[n])||bakeSources[n].strength<=0)continue;
        job.gone.push_back(bakeSources[n]);
        remergeBakeSource((int)n);
        job.kept.push_back(bakeSources[n]);
    }
    if(job.lights&&reactiveLampRemovalPending()) {
        applyReactiveLampRemovals(job.gone,job.kept);
        invalidateStaticSamples();
    }
    if(!job.lights&&!job.sun&&!job.ambient)return;
    const bool legacy=M_CheckParm((char*)"-linearrelightmarks")!=0;
    if(!legacy)prepareStripRegions();
    // Several moving sectors often reach the same source. Mark its unchanged
    // rectangle once per job; all marks are ORs, including sun and broken lights.
    job.markedSources.assign(bakeSources.size(),0);job.markedAreas.assign(bakeAreas.size(),0);
    job.cells.assign((size_t)mapWidth*mapHeight,0);job.strips.assign(bakeStrips.size(),0);
    if(M_CheckParm((char*)"-verifyrelightmarks"))job.verifyStrips.assign(bakeStrips.size(),0);
    job.gridCells.assign(job.grid?staticGrid.size():0,0);
    for(int *b:{job.lightBounds,job.sunBounds,job.ambientBounds}) {b[0]=b[1]=INT_MAX;b[2]=b[3]=-1;}
    if(job.lights)for(const auto *changed:{&job.gone,&job.kept})for(const BakeLight &light:*changed)
        if(light.strength>0)markRelight(light.x-light.radius,light.y-light.radius,light.x+light.radius,light.y+light.radius,1);
    const float elevation=sunElevation;
    for(int sector:pending) {
        const BakeSector &s=bakeMap.sectors[sector];
        float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f,low=s.floor,high=s.ceiling;
        for(int index:s.lines) {
            const BakeLine &line=bakeMap.lines[index];
            x0=std::min({x0,line.ax,line.bx});y0=std::min({y0,line.ay,line.by});
            x1=std::max({x1,line.ax,line.bx});y1=std::max({y1,line.ay,line.by});
            int other=line.front==sector?line.back:line.front;
            if(other>=0) {low=std::min(low,bakeMap.sectors[other].floor);high=std::max(high,bakeMap.sectors[other].ceiling);}
        }
        if(x1<x0)continue;
        if(job.lights) {
            if(job.diagnostic)job.sourceTests+=bakeSources.size();
            for(size_t n=0;n<bakeSources.size();++n) {
                const BakeLight &light=bakeSources[n];
                if(!legacy&&job.markedSources[n])continue;
                float dx=std::max({x0-light.x,0.0f,light.x-x1}),dy=std::max({y0-light.y,0.0f,light.y-y1});
                if(dx*dx+dy*dy<light.radius*light.radius) {
                    job.markedSources[n]=1;
                    markRelight(light.x-light.radius,light.y-light.radius,light.x+light.radius,light.y+light.radius,1);
                }
            }
            for(size_t n=0;n<bakeAreas.size();++n) {
                const BakeArea &area=bakeAreas[n];
                if(!legacy&&job.markedAreas[n])continue;
                if(area.high[0]+area.radius<x0||area.low[0]-area.radius>x1||area.high[1]+area.radius<y0||area.low[1]-area.radius>y1)continue;
                job.markedAreas[n]=1;
                markRelight(area.low[0]-area.radius,area.low[1]-area.radius,area.high[0]+area.radius,area.high[1]+area.radius,1);
            }
        }
        if(job.ambient) {
            // Include a coarse interpolation halo; far-away sky paths remain
            // a load-time approximation. AO-only maps need just the near radius.
            const float reach=(job.hasSky?skyRelightRadius:skyOcclusionRadius)+std::max(16.f,2.f*mapCell);
            markRelight(x0-reach,y0-reach,x1+reach,y1+reach,ambientRelightBit);
        }
        if(job.sun) {
            // Sun through the sector reaches floors and walls this far away from the sun.
            float reach=std::min((high-low)/std::tan(elevation)+16,1024.0f);
            float sx=-sunAzimuth[0]*reach,sy=-sunAzimuth[1]*reach;
            markRelight(x0+std::min(sx,0.0f),y0+std::min(sy,0.0f),x1+std::max(sx,0.0f),y1+std::max(sy,0.0f),2);
        }
    }
    if(job.lightBounds[2]<0&&job.sunBounds[2]<0&&job.ambientBounds[2]<0)return;
    if(M_CheckParm((char*)"-verifyrelightmarks")) {
        if(job.strips!=job.verifyStrips)I_Error((char*)"Indexed relight strips differ from linear overlap");
        fprintf(stderr,"Lighting region verification: exact light/sun/ambient strip masks, %zu strips.\n",job.strips.size());
    }
    job.map=bakeMap;
    captureSolarApertureJobs(job.solarApertureJobs);
    for(int c=0;c<3;++c)job.sunDirection[c]=sunDirection[c];
    const int *sb=job.sunBounds;
    job.sunCells.assign(sb[2]>=0?(size_t)(sb[2]-sb[0]+1)*(sb[3]-sb[1]+1):0,-1);
    const int *ab=job.ambientBounds;
    job.ambientCells.assign(ab[2]>=0?2*(size_t)(ab[2]-ab[0]+1)*(ab[3]-ab[1]+1):0,0);
    job.ambientStrips.clear();
    if(ab[2]>=0) {
        job.ambientSkyFlats.resize(numsectors);
        for(int i=0;i<numsectors;++i)job.ambientSkyFlats[i]=(sectors[i].floorpic==skyflatnum?1:0)|(sectors[i].ceilingpic==skyflatnum?2:0);
        job.ambientStrips.resize(bakeStrips.size());
        for(int index:bakeOrder)if(job.strips[index]&ambientRelightBit) {
            const auto &strip=bakeStrips[index];
            job.ambientStrips[index].resize((size_t)strip.width*strip.height);
        }
    }
    job.gridList.clear();
    for(size_t i=0;i<job.gridCells.size();++i)if(job.gridCells[i])job.gridList.push_back(i);
    job.gridResults.assign(job.gridList.size(),{});
    job.cancelled=false;job.done=false;job.running=true;
    // Frame lighting already has its own workers. Reuse a smaller background
    // pool rather than creating half the logical CPUs' worth of threads for
    // every bake phase, competing with rendering while a door moves.
    if(!job.pool)job.pool=std::make_unique<FrameWorkers>(std::clamp(std::thread::hardware_concurrency()/4,1u,4u));
    job.error=nullptr;
    if(job.diagnostic)job.setupMs=(SDL_GetTicksNS()-setupBegin)/1e6;
    job.worker=std::thread([&] {
        uint64_t workerBegin=job.diagnostic?SDL_GetTicksNS():0;
        try {
#ifdef DOOM_TEST_DRIVER
        if(M_CheckParm((char*)"-holdrelight"))SDL_Delay(100);
#endif
        int y0=std::min(job.lightBounds[1],job.sunBounds[1]),y1=std::max(job.lightBounds[3],job.sunBounds[3]);
        const int *sb=job.sunBounds;
        if(y1>=y0)job.pool->each(y1-y0+1,[&](int row) {
            int y=y0+row;
            const auto range=relightRowRange(y,job.lightBounds,job.sunBounds,mapWidth);
            for(int x=range[0];x<=range[1];++x) {
                if(job.cancelling())return;
                size_t i=(size_t)y*mapWidth+x;uint8_t mark=job.cells[i];
                if(mark&1)lightCell(job.map,i,job.only);
                if(mark&2)job.sunCells[(size_t)(y-sb[1])*(sb[2]-sb[0]+1)+(x-sb[0])]=(int16_t)sunCell(job.map,i,job.sunDirection);
            }
        });
        std::vector<int> strips;
        if(!job.cancelling())for(int index:bakeOrder)if(job.strips[index]&3)strips.push_back(index);
        job.pool->each((int)strips.size(),[&](int n) {
            if(job.cancelling())return;
            const BakeStrip &strip=bakeStrips[strips[n]];
            if(job.strips[strips[n]]&1)lightStrip(job.map,strip,job.only);
            if(job.strips[strips[n]]&2)sunStrip(job.map,strip,job.sunDirection);
        });
        if(!job.cancelling()&&job.ambientBounds[2]>=0) {
            const int *ab=job.ambientBounds;const int width=ab[2]-ab[0]+1;
            sampleAmbientRegion(job.map,job.hasSky,job.ambientSkyFlats,{ab[0],ab[1],ab[2],ab[3]},&job.cells,&job.strips,
                [&](int count,const std::function<void(int)> &work) {
                    job.pool->each(count,[&](int n){if(!job.cancelling())work(n);});
                },
                [&](size_t cell,bool ceiling,uint8_t value) {
                    size_t x=cell%mapWidth,y=cell/mapWidth;
                    job.ambientCells[2*((y-ab[1])*width+x-ab[0])+ceiling]=value;
                },
                [&](int index,int column,int row,uint8_t value) {
                    job.ambientStrips[index][(size_t)row*bakeStrips[index].width+column]=value;
                });
        }
        if(!job.cancelling())job.pool->each((int)job.gridList.size(),[&](int n) {
            if(job.cancelling())return;
            size_t i=job.gridList[n];
            job.gridResults[n]=staticCellAt(job.map,(int)(i%staticWidth),(int)(i/staticWidth));
        });
        if(!job.cancelling())job.pool->each((int)job.solarApertureJobs.size(),[&](int n){
            if(!job.cancelling())rebuildSolarAperture(job.map,job.sunDirection,job.solarApertureJobs[n]);
        });
        if(!job.cancelling()&&job.lights&&!job.gone.empty())measureLoss(job);
        } catch(...) {job.error=std::current_exception();}
        if(job.diagnostic)job.workerMs=(SDL_GetTicksNS()-workerBegin)/1e6;
        job.done=true;
    });
}
void finishRelight(bool apply) {
    Relight &job=relight;
    if(!job.running)return;
    job.worker.join();job.running=false;
    if(!apply){job.error=nullptr;job.solarApertureJobs.clear();return;}
    if(job.error)std::rethrow_exception(job.error);
    applySolarApertureJobs(job.solarApertureJobs);
    uint64_t uploadBegin=job.diagnostic?SDL_GetTicksNS():0;
    const int *lb=job.lightBounds,*sb=job.sunBounds;
    if(job.lights&&lb[2]>=0) {
        int w=lb[2]-lb[0]+1,h=lb[3]-lb[1]+1;
        gpuUpdateTexture(flatLightTexture,GpuFormat::RGBA8,{{lb[0],lb[1]+floorLight*mapHeight,w,h},{lb[0],lb[1]+ceilingLight*mapHeight,w,h}},
                         flatLightCells.data(),mapWidth*4);
        if(solarGlassLayerActive)
            gpuUpdateTexture(flatLightTexture,GpuFormat::RGBA8,{{lb[0],lb[1]+floorLight*mapHeight,w,h},{lb[0],lb[1]+ceilingLight*mapHeight,w,h}},flatSolarGlassCells.data(),mapWidth*4,1);
        if(job.only)gpuUpdateTexture(flatDirectionTexture,GpuFormat::RGBA8,{{lb[0],lb[1],w,h},{lb[0],lb[1]+mapHeight,w,h}},flatDirectionCells.data(),mapWidth*4);
        for(size_t n=0;n<job.gridList.size();++n)staticGrid[job.gridList[n]]=job.gridResults[n];
        for(size_t s=0;s<job.lost.size();++s)
            if(job.lost[s]>0)dimShotSector((int)s,(float)(job.lost[s]/(job.lost[s]+job.left[s])));
        job.lost.clear();job.left.clear();
    }
    if(job.sun&&sb[2]>=0) {
        int w=sb[2]-sb[0]+1,h=sb[3]-sb[1]+1;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
            int16_t visible=job.sunCells[(size_t)y*w+x];
            if(visible>=0)contactCells[4*((size_t)(sb[1]+y)*mapWidth+sb[0]+x)+2]=(uint8_t)visible;
        }
        gpuUpdateTexture(contactTexture,GpuFormat::RGBA8,{{sb[0],sb[1],w,h}},contactCells.data(),mapWidth*4);
        invalidateSunActorVisibility();
    }
    const int *ab=job.ambientBounds;
    if(ab[2]>=0) {
        int w=ab[2]-ab[0]+1,h=ab[3]-ab[1]+1;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
            size_t cell=(size_t)(ab[1]+y)*mapWidth+ab[0]+x;
            if(!(job.cells[cell]&ambientRelightBit)||seamCells[cell].own==noSector)continue;
            size_t at=2*((size_t)y*w+x);
            flatCell(floorBounce,cell)[3]=job.ambientCells[at];
            flatCell(ceilingBounce,cell)[3]=job.ambientCells[at+1];
        }
        gpuUpdateTexture(flatLightTexture,GpuFormat::RGBA8,
            {{ab[0],ab[1]+floorBounce*mapHeight,w,h},{ab[0],ab[1]+ceilingBounce*mapHeight,w,h}},flatLightCells.data(),mapWidth*4);
    }
    std::vector<std::array<int,4>> rects,directions,glassRects;
    for(size_t index=0;index<job.strips.size();++index) {
        if(!job.strips[index])continue;
        const BakeStrip &strip=bakeStrips[index];
        const std::array<int,4> rect={strip.x,strip.y,strip.width,strip.height};
        if(job.strips[index]&3)rects.push_back(rect);
        if(job.only&&(job.strips[index]&1))directions.push_back(rect);
        if(solarGlassLayerActive&&(job.strips[index]&1))glassRects.push_back(rect);
        if(job.strips[index]&ambientRelightBit) {
            const auto &values=job.ambientStrips[index];
            for(int row=0;row<strip.height;++row)for(int column=0;column<strip.width;++column)
                wallBakeCells[4*((size_t)(strip.y+row)*atlasStride+strip.x+column+atlasWidth)+3]=
                    values[(size_t)row*strip.width+column];
            rects.push_back({strip.x+atlasWidth,strip.y,strip.width,strip.height});
        }
    }
    gpuUpdateTexture(wallBakeTexture,GpuFormat::RGBA8,rects,wallBakeCells.data(),atlasStride*4);
    if(!glassRects.empty())gpuUpdateTexture(wallBakeTexture,GpuFormat::RGBA8,glassRects,wallSolarGlassCells.data(),atlasStride*4,1);
    gpuUpdateTexture(wallDirectionTexture,GpuFormat::RGBA8,directions,wallDirectionCells.data(),atlasWidth*4);
    if(job.diagnostic&&ab[2]>=0) {
        size_t wallTexels=0;for(const auto &values:job.ambientStrips)wallTexels+=values.size();
        fprintf(stderr,"Lighting ambient relight tic %d: flat bounds %d x %d, wall texels %zu.\n",
            gametic,ab[2]-ab[0]+1,ab[3]-ab[1]+1,wallTexels);
    }
    job.ambientCells.clear();job.ambientStrips.clear();job.ambientSkyFlats.clear();
    if(job.diagnostic)fprintf(stderr,"Lighting relight tic %d: sources %llu marks %llu strip_tests %llu setup %.3f mark %.3f worker %.3f upload_cpu %.3f ms\n",
        gametic,(unsigned long long)job.sourceTests,(unsigned long long)job.markCalls,(unsigned long long)job.stripTests,
        job.setupMs,job.markNs/1e6,job.workerMs,(SDL_GetTicksNS()-uploadBegin)/1e6);
}
// Called each frame before geometry: follows sector heights into bakeMap,
// applies a finished re-bake and starts the next.
bool relightInFlight() {return relight.running;}
void relightMovingSectors() {
    if(relight.running&&relight.done)finishRelight();
    if(bakeMap.sectors.size()!=(size_t)numsectors)return;
    if(settings.movingRelight)for(int i=0;i<numsectors;++i) {
        BakeSector &s=bakeMap.sectors[i];
        float floor=bakeHeight(i,false),ceiling=bakeHeight(i,true);
        if(floor==s.floor&&ceiling==s.ceiling)continue;
        invalidateStaticSamples();s.floor=floor;s.ceiling=ceiling;
        markSolarAperturesDirty(i);
        if(std::find(relightPending.begin(),relightPending.end(),i)==relightPending.end())relightPending.push_back(i);
    }
    const bool reactivePending=reactiveLampRemovalPending()&&canRelightLights();
    if(!relight.running&&(!relightPending.empty()||!brokenPending.empty()||reactivePending))startRelight();
}
// Waits for any re-bake in flight and drops what it would apply.
void stopRelight() {
    if(relight.running){fprintf(stderr,"3D reload: joining active relight worker.\n");fflush(stderr);}
    finishRelight(false);relightPending.clear();brokenPending.clear();
    relight.map={};relight.solarApertureJobs.clear();relight.gridList.clear();relight.gridResults.clear();
    std::vector<uint8_t>().swap(relight.ambientCells);relight.ambientStrips.clear();relight.ambientSkyFlats.clear();
    stripRegions.reset();stripRegionsLevel=~0u;
}
void cancelRelight() {
    relight.cancelled.store(true,std::memory_order_relaxed);
    stopRelight();
}
} // namespace doom3d

#ifdef DOOM_TEST_DRIVER
extern "C" int I_TestRelightRunning() {return doom3d::relight.running&&!doom3d::relight.done;}
#endif
