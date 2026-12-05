/* Sunlight baked from the sky texture: sun visibility, sky openings and
   the sunbeams through them. */
#include "internal.h"
#include "../sky_cycle_rules.h"

namespace doom3d {
bool sunBaked=false;
CelestialSource activeCelestial=CelestialSource::Sun;
float sunLevel=0; // Typical sky-sector light; indoor sun patches rise toward it.
float celestialDaylightScale=1.f,celestialCloudProjectionScale=1.f;
static int activeSolarVariant=0;
float liveCelestialTransmission() {
    const bool solarGate=activeCelestial==CelestialSource::Sun&&(activeSolarVariant!=0||dynamicWeatherAllowed()||(cycleFrame.active&&doom_cycle::automaticClouds(cycleEnvironment)));
    return celestialBeamTransmission(sunWeatherFactor,solarGate,liveStormCoverage())*cycleFrame.energy;
}
std::array<float,3> sunTint={1,1,1};
float sunAzimuth[2]={1,0}; // Horizontal direction toward the baked sun (sunElevation high).
float sunDirection[3]={0,0,1};

float sunYaw=0,sunGlow=0;
// One canonical elevation drives the bake, world shading, sky disc and glass.
float sunElevation=40*doomPi/180,sunDiscElevation=40*doomPi/180,sunShade=0.3f,sunGain=0;
// Sky sectors joined by sky-to-sky lines form one opening (a hole may be
// several sectors, nested or side by side). Its outer edge decides how
// enclosed it is: indoor lines lead into non-sky sectors.
struct SkyOpening { float edge=0; std::vector<std::pair<const sector_t*,float>> indoor; };
static std::vector<int> skyOpeningOf;static std::vector<SkyOpening> skyOpenings;
std::vector<SunShaft> sunShafts;
std::vector<SolarApertureState> solarApertures;

std::vector<char> beamAir;
// Sun shadows, baked once per level into the contact map's blue channel and
// the wall atlas alpha. The sky texture's brightest columns face the sun
// (sky.frag maps column x to yaw -x*2pi/(4*width)) and also give its tint;
// the elevation is fixed at 40 degrees, or (Game_Sun fromSky) is derived
// from the painted height and constrained to 35..60 degrees. This keeps the
// existing courtyard-lighting baseline while the visible disc is aligned to
// the same canonical direction.
// Rays see the sector heights in bakeMap.
static float enclosure(const sector_t *sector,float *light=nullptr);
static void bakeShafts();
static size_t solarVolumeCount() {
    size_t count=0;for(const auto &a:solarApertures)count+=a.volumes.size();return count;
}
void markSolarAperturesDirty(int sector) {
    if(activeCelestial!=CelestialSource::Sun||solarApertures.empty())return;
    float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
    for(int i:bakeMap.sectors[sector].lines) {
        const auto &l=bakeMap.lines[i];x0=std::min({x0,l.ax,l.bx});y0=std::min({y0,l.ay,l.by});
        x1=std::max({x1,l.ax,l.bx});y1=std::max({y1,l.ay,l.by});
    }
    if(x0>x1)return;
    for(auto &state:solarApertures)if(solarApertureAffected(bakeMap,state.aperture,sunAzimuth,x0,y0,x1,y1)) {
        ++state.revision;state.dirty=true;
    }
}
void captureSolarApertureJobs(std::vector<SolarApertureJob> &jobs) {
    jobs.clear();
    for(size_t i=0;i<solarApertures.size();++i)if(solarApertures[i].dirty)
        jobs.push_back({i,solarApertures[i].revision,solarApertures[i].aperture,{}});
}
void applySolarApertureJobs(std::vector<SolarApertureJob> &jobs) {
    for(auto &job:jobs)if(job.index<solarApertures.size())applySolarAperture(solarApertures[job.index],job);
    jobs.clear();
}
static void findSkyOpenings();
// A floor cell's sun visibility (0-255), or -1 for void and sky floors.
int sunCell(const BakeMap &map,size_t i,const float direction[3]) {
    int sector=seamCells[i].own;
    if(sector==noSector||sectors[sector].floorpic==skyflatnum)return -1;
    float px=mapOrigin[0]+(i%mapWidth+0.5f)*mapCell,py=mapOrigin[1]+(i/mapWidth+0.5f)*mapCell;
    return (int)std::lround(sunVisibility(map,sector,px,py,map.sectors[sector].floor+1,direction)*255);
}
// A wall strip's atlas alpha stores visibility, not the continuous facing
// factor. Back-facing strips are still rejected early to avoid needless rays;
// the shader evaluates the actual Lambert cosine from each fragment normal.
void sunStrip(const BakeMap &map,const BakeStrip &strip,const float direction[3]) {
    float horizontal=std::hypot(direction[0],direction[1]);
    float facing=horizontal>1e-5f
        ?(strip.dy*direction[0]/horizontal-strip.dx*direction[1]/horizontal)
        :0.0f;
    forStripTexels(strip,[&](size_t i,float x,float y,float z) {
        float visible=facing>0?sunVisibility(map,strip.sector,x,y,z,direction):0.0f;
        wallBakeCells[4*i+3]=(uint8_t)std::lround(visible*255);
    });
}
void bakeSun() {
    loadingStage(LoadStage::Sun);
    finishRelight();
    invalidateSunActorVisibility();
    sunBaked=true;sunLevel=0;celestialDaylightScale=1.f;activeSolarVariant=0;
    sunShafts.clear();solarApertures.clear();beamAir.clear();
    activeCelestial=CelestialSource::Sun;
    if(contactCells.empty())return;
    std::vector<float> skyLights;
    for(int i=0;i<numsectors;++i)if(sectors[i].ceilingpic==skyflatnum)skyLights.push_back(lighting(&sectors[i],false,false));
    if(skyLights.empty()) {fprintf(stderr,"3D sun: no sky sectors.\n");return;}
    std::nth_element(skyLights.begin(),skyLights.begin()+skyLights.size()/2,skyLights.end());
    float level=skyLights[skyLights.size()/2];
    uint64_t start=SDL_GetTicksNS();
    const Image &sky=wallImage(skytexture);
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    // Fourth-power luminance favors highlights over large mid-tone areas.
    std::vector<double> columns(sky.width);
    auto weight=[&](int x,int y,const byte *&rgb) {
        size_t i=(size_t)y*sky.width+x;rgb=palette+sky.pixels[2*i]*3;
        if(!sky.pixels[2*i+1])return 0.0;
        double luma=(0.299*rgb[0]+0.587*rgb[1]+0.114*rgb[2])/255.0;
        return luma*luma*luma*luma;
    };
    for(int x=0;x<sky.width;++x)for(int y=0;y<sky.height;++y) {const byte *rgb;columns[x]+=weight(x,y,rgb);}
    int best=0;double bestScore=-1;
    for(int x=0;x<sky.width;++x) {
        double score=0;
        for(int d=-4;d<=4;++d)score+=columns[(x+d+sky.width)%sky.width];
        if(score>bestScore) {bestScore=score;best=x;}
    }
    double tint[3]={},total=0;
    for(int d=-4;d<=4;++d)for(int y=0;y<sky.height;++y) {
        const byte *rgb;double w=weight((best+d+sky.width)%sky.width,y,rgb);
        for(int c=0;c<3;++c)tint[c]+=rgb[c]/255.0*w;
        total+=w;
    }
    double peak=std::max({tint[0],tint[1],tint[2],1e-9});
    for(int c=0;c<3;++c)sunTint[c]=total>0?(float)(0.5+0.5*tint[c]/peak):1.0f;
    game_sun game;Game_Sun(&game);sunShade=game.shade;sunGain=game.gain;
    float elevation=40*doomPi/180,daylight=1;sunDiscElevation=elevation;
    if(game.fromSky) {
        // How bright the sky is on average: a grey day sky about 0.34, a
        // dim red one 0.14, night blue under 0.1. Dark skies shine weaker,
        // with softer shadows, in their own (paled) colour: moonlight.
        double sum=0,color[3]={};
        for(int y=0;y<sky.height;++y)for(int x=0;x<sky.width;++x) {
            size_t i=(size_t)y*sky.width+x;if(!sky.pixels[2*i+1])continue;
            const byte *rgb=palette+sky.pixels[2*i]*3;
            sum+=(0.299*rgb[0]+0.587*rgb[1]+0.114*rgb[2])/255.0;
            for(int c=0;c<3;++c)color[c]+=rgb[c];
        }
        daylight=std::clamp((float)(sum/std::max(1,sky.width*sky.height))-0.06f,0.0f,0.24f)/0.24f;
        sunShade*=0.6f+0.4f*daylight;sunGain*=0.35f+0.65f*daylight;
        double top=std::max({color[0],color[1],color[2],1e-9});
        for(int c=0;c<3;++c)sunTint[c]=sunTint[c]*daylight+(float)(0.6+0.4*color[c]/top)*(1-daylight);
    }
    if(game.fromSky&&total>0) {
        // sky.frag: texture row fraction v shows at rise (0.70-v)/0.68.
        double rows=0;
        for(int d=-4;d<=4;++d)for(int y=0;y<sky.height;++y) {const byte *rgb;rows+=weight((best+d+sky.width)%sky.width,y,rgb)*(y+0.5);}
        float painted=std::atan((0.70f-(float)(rows/total/sky.height))/0.68f);
        elevation=(35+25*std::clamp(painted/(45*doomPi/180),0.0f,1.0f))*doomPi/180;
    }
    const float radians=doomPi/180.0f;
    const int skyMode=resolvedSkyMode(settings.immersiveSky,gamemode==commercial,gameepisode,gamemap);
    activeCelestial=selectCelestial(settings.moonlight!=0&&!cycleReference,settings.hellBloodEclipse!=0||(cycleReference&&doom_cycle::hell(cycleEnvironment)),skyMode,
        sky.skyArtwork==SkyArtwork::Inferno,sky.skyArtwork==SkyArtwork::BloodHell);
    const auto profile=celestialProfile(activeCelestial,settings.eclipsePresentation,settings.eclipseWorldIntensity);
    float yaw=-(best+0.5f)*2*doomPi/(4.0f*sky.width);
    if(isEclipse(activeCelestial)) {
        const auto angles=eclipseAngles(activeCelestial);
        yaw=angles[0]*radians;elevation=angles[1]*radians;
    }
    // Moon uses the sky-derived heading, with a stable, elevated disc.
    if(activeCelestial==CelestialSource::Moon)elevation=45.f*radians;
    if(activeCelestial!=CelestialSource::Sun) {
        sunTint=profile.tint;
        sunShade=game.shade*profile.shade;sunGain=game.gain*profile.gain;
    }
    if(activeCelestial==CelestialSource::Sun) {
        const int variant=brownSkyVariantFor(sky);
        activeSolarVariant=variant;
        celestialDaylightScale=daylightProfileScale(cloudPresetArtwork(sky)&&
            (sky.skyArtwork!=SkyArtwork::BurningCity||variant!=0),variant);
        sunShade*=celestialDaylightScale;sunGain*=celestialDaylightScale;
        if(variant==2) {
            elevation=duskElevationDegrees*radians;
            if(sky.skyArtwork==SkyArtwork::ColdMountains) {
                const auto &terrain=skyDepthScene(sky);
                if(terrain.atlas&&terrain.duskAngles[1]>0.f) {
                    yaw=terrain.duskAngles[0];elevation=terrain.duskAngles[1];
                } else elevation=24.f*radians; // painted fallback, no fabricated terrain
            }
            sunTint=mixSkyTint(sunTint,{1.f,.42f,.12f},.85f);
        } else if(variant==1) sunTint=mixSkyTint(sunTint,{1.f,.93f,.80f},.45f);
    }
    sunElevation=elevation;
    // The sky disc, glass highlights and world surfaces must share the
    // direction used by the CPU visibility bake. Dusk uses the low horizon
    // angle; the eclipse uses its authored disc position.
    sunDiscElevation=sunElevation;
    float bright=(float)std::pow(total/(9.0*sky.height),0.25),glow=std::clamp((bright-0.2f)/0.4f,0.0f,1.0f);
    sunYaw=yaw;sunGlow=glow*glow*(3-2*glow)*daylight; // no sun in a night sky
    if(activeCelestial==CelestialSource::Moon)sunGlow=0.95f;
    else if(isEclipse(activeCelestial))sunGlow=0; // The existing corona is the visible source.
    else if(!levelMood().sun&&!activeSolarVariant&&!cycleReference)sunGlow=0;
    // A selected Phobos Clear/Dusk profile is an explicit daylight override.
    // The selector retains the authored sun flag for all other skies.
    const bool celestialEnabled=activeCelestial!=CelestialSource::Sun||levelMood().sun||activeSolarVariant!=0||cycleReference;
    sunGlow*=std::sqrt(celestialDaylightScale);
    // Apparent sunset radiance is not the same as incident world energy.
    if(celestialEnabled&&activeSolarVariant==2)sunGlow=1.f;
    if(celestialEnabled&&activeSolarVariant==1&&gamemode!=commercial&&gameepisode==1&&
       sky.skyArtwork==SkyArtwork::ColdMountains)sunGlow=std::max(sunGlow,.80f);
    if(devparm&&gamemode!=commercial&&gameepisode==1)
        fprintf(stderr,"Phobos sky: artwork=%d fingerprint=%016llx requested=%d effective=%d authoredSun=%d deep=%d mode=%d moon=%d rain=%.2f curtain=%.2f\n",
            int(sky.skyArtwork),(unsigned long long)sky.skyFingerprint,settings.doom2SkyVariant,
            activeSolarVariant,levelMood().sun,settings.doom2DeepSky,skyMode,settings.moonlight,rainNow,stormCurtainNow);
    const float eclipsePeak=cycleReference&&isEclipse(activeCelestial)?doom_cycle::hellPeakBoost:1.f;
    const float celestialLevel=celestialEnabled?level*profile.energy*celestialDaylightScale*eclipsePeak:0.f;
    const float direction[3]={std::cos(yaw)*std::cos(elevation),std::sin(yaw)*std::cos(elevation),std::sin(elevation)};
    float sunLength=std::hypot(direction[0],direction[1]),sunX=direction[0]/sunLength,sunY=direction[1]/sunLength;
    sunAzimuth[0]=sunX;sunAzimuth[1]=sunY;
    for(int c=0;c<3;++c)sunDirection[c]=direction[c];
    sunLevel=celestialLevel;
    BakeCache cache("sun",{cacheChannel(contactCells,2,(size_t)mapWidth*mapHeight),
        cacheWallChannel(wallBakeCells,atlasHeight,3,1)},[](BakeKeyHash &hash) {
        // Version the visibility-only wall alpha and tighter aperture penumbra.
        hash.text("sun-aperture-penumbra-v4-cloud-presets");
        hash.value(sunLevel>0.f);
    });
    if(!cache.restore()) {

    cache.dispatch(mapHeight);
    parallelFor(mapHeight,[&](int y) {
        for(int x=0;x<mapWidth;++x) {
            size_t i=(size_t)y*mapWidth+x;
            int visible=sunLevel>0.f?sunCell(bakeMap,i,direction):0;
            if(visible<0)continue;
            contactCells[4*i+2]=(uint8_t)visible;
        }
    });
    cache.dispatch((int)bakeOrder.size());
    // In overcast mode clear the visibility channels without tracing rays.
    const float noDirection[3]={0.f,0.f,0.f};
    const float *bakeDirection=sunLevel>0.f?direction:noDirection;
    parallelFor((int)bakeOrder.size(),[&](int n) {sunStrip(bakeMap,bakeStrips[bakeOrder[n]],bakeDirection);});
    cache.store();
    }
    cache.beginUpload();
    contactTexture=gpuCreateTexture(GpuFormat::RGBA8,mapWidth,mapHeight,contactCells.data(),mapWidth*4);
    if(!contactTexture)I_Error((char*)"Could not allocate surface maps");
    uploadWallBake();
    cache.endUpload();
    for(int c=0;c<3;++c)sunDirection[c]=direction[c];
    // An authored hidden ordinary sun has no shafts. Explicit lunar and
    // eclipse sources use their own radiance and direction.
    if(sunLevel>0)bakeShafts();else {sunShafts.clear();solarApertures.clear();}
    fprintf(stderr,"3D sun: source %d, yaw %.0f degrees, %.0f up, %zu sunbeams, %zu wall strips in %dx%d, %s; stage %.0f ms.\n",
        int(activeCelestial),yaw*180/doomPi,elevation*180/doomPi,sunShafts.size()+solarVolumeCount(),bakeOrder.size(),atlasWidth,atlasHeight,cache.outputSource(),(SDL_GetTicksNS()-start)/1e6);
}
// Sunbeams: about one per 24 units of sunlit floor in beam air (beamAir),
// jittered within its block so the beams never line up in rows. Each runs
// from the floor back toward the sun, sampled on the map grid, while it stays
// in beam air; it ends a little past the point where it leaves through a sky
// ceiling or a window into open sky.
// Beams belong to dusty air lit through a narrow gap, so a beam fades where
// the light floods in instead: where the opening onto open ground it leaves
// through (a window, or the edge of a cave mouth or overhang) is wider than
// 128 units, gone at 320.
static void bakeShafts() {
    sunShafts.clear();solarApertures.clear();
    if(skyOpeningOf.size()!=(size_t)numsectors)findSkyOpenings();
    std::vector<double> openingArea(skyOpenings.size());
    for(size_t i=0;i<seamCells.size();++i) {
        int at=seamCells[i].own;
        if(at!=noSector&&skyOpeningOf[at]>=0)openingArea[skyOpeningOf[at]]+=mapCell*mapCell;
    }
    std::vector<char> &indoor=beamAir;
    indoor.assign(numsectors,0);
    for(int i=0;i<numsectors;++i)
        indoor[i]=sectors[i].ceilingpic!=skyflatnum||(enclosure(&sectors[i])>0.5f&&openingArea[skyOpeningOf[i]]<=400*400);
    // Openings onto open ground: lines with beam air on one side and open sky
    // on the other, through a gap at least 24 high, joined into chains where
    // they share a vertex. A chain's length is how wide the opening is.
    auto topologyOut=[&](const line_t &line) {
        if(!line.frontsector||!line.backsector)return false;
        int f=(int)(line.frontsector-sectors),k=(int)(line.backsector-sectors);
        if(indoor[f]==indoor[k]||!bakeMap.sectors[indoor[f]?k:f].sky)return false;
        return true;
    };
    auto opensOut=[&](const line_t &line) {
        if(!topologyOut(line))return false;
        const int f=(int)(line.frontsector-sectors),k=(int)(line.backsector-sectors);
        return std::min(bakeMap.sectors[f].ceiling,bakeMap.sectors[k].ceiling)-std::max(bakeMap.sectors[f].floor,bakeMap.sectors[k].floor)>=(activeCelestial==CelestialSource::Sun?4.f:24.f);
    };
    std::vector<int> root(numvertexes);
    for(int v=0;v<numvertexes;++v)root[v]=v;
    auto chainOf=[&](int v) {while(root[v]!=v)v=root[v]=root[root[v]];return v;};
    for(int i=0;i<numlines;++i)if(opensOut(lines[i]))root[chainOf((int)(lines[i].v1-vertexes))]=chainOf((int)(lines[i].v2-vertexes));
    std::vector<float> chainLength(numvertexes);
    for(int i=0;i<numlines;++i)if(opensOut(lines[i]))chainLength[chainOf((int)(lines[i].v1-vertexes))]+=std::hypot(units(lines[i].dx),units(lines[i].dy));
    if(activeCelestial==CelestialSource::Sun) {
        std::vector<int> portals;
        for(int i=0;i<numlines;++i)if(topologyOut(lines[i]))portals.push_back(i);
        // Reserve half the budget for ceiling holes when present. No new
        // visibility texture or persistent cache; regenerate on level bake.
        const bool holes=std::any_of(bakeMap.sectors.begin(),bakeMap.sectors.end(),[&](const BakeSector &s){
            return s.sky&&indoor[&s-bakeMap.sectors.data()];});
        const size_t portalBudget=holes?solarVolumeBudget/2:solarVolumeBudget;
        const size_t share=std::max<size_t>(1,std::min<size_t>(128,portalBudget/std::max<size_t>(1,portals.size())));
        size_t allocated=0;
        for(int i:portals) {
            if(allocated+share>portalBudget)break;
            allocated+=share;
            const auto &line=lines[i];const int f=(int)(line.frontsector-sectors),b=(int)(line.backsector-sectors);
            const float width=opensOut(line)?chainLength[chainOf((int)(line.v1-vertexes))]:std::hypot(units(line.dx),units(line.dy));
            const float t=std::clamp((width-128.f)/192.f,0.f,1.f),contrast=1.f-t*t*(3.f-2.f*t);
            if(contrast>.05f)solarApertures.push_back({{indoor[f]?f:b,i,0,0,0,contrast,share},{},1,false});
        }
        // Ceiling apertures: tiled in world space, accepted only when all
        // four corners lie in the actual sky sector (not merely its AABB).
        if(holes) {
            const int step=std::max(1,(int)std::lround(16.f/mapCell));
            const float w=step*mapCell;
            for(int y=0;y+step<=mapHeight&&allocated<solarVolumeBudget;y+=step)
                for(int x=0;x+step<=mapWidth&&allocated<solarVolumeBudget;x+=step) {
                    const int sector=seamCells[(size_t)(y+step/2)*mapWidth+x+step/2].own;
                    if(sector==noSector||!indoor[sector]||!bakeMap.sectors[sector].sky)continue;
                    const float px=mapOrigin[0]+x*mapCell,py=mapOrigin[1]+y*mapCell;
                    bool inside=true;
                    for(float dy:{.125f,w-.125f})for(float dx:{.125f,w-.125f})
                        if(R_PointInSubsector((fixed_t)((px+dx)*FRACUNIT),(fixed_t)((py+dy)*FRACUNIT))->sector!=&sectors[sector])inside=false;
                    if(!inside)continue;
                    ++allocated;
                    solarApertures.push_back({{sector,-1,px,py,w,1,1},{},1,false});
                }
        }
        parallelFor((int)solarApertures.size(),[&](int i) {
            auto &state=solarApertures[i];SolarApertureJob job={(size_t)i,state.revision,state.aperture,{}};
            rebuildSolarAperture(bakeMap,sunDirection,job);applySolarAperture(state,job);
        });
        return;
    }
    // The width of the opening a beam leaves through from sector last into
    // open sector out near (x,y): the chain of the nearest line between them.
    auto openingWidth=[&](int last,int out,float x,float y) {
        float best=INFINITY,width=0;
        const sector_t &from=sectors[last];
        for(int i=0;i<from.linecount;++i) {
            const line_t &line=*from.lines[i];
            if(!opensOut(line)||(line.frontsector-sectors!=out&&line.backsector-sectors!=out))continue;
            float ax=units(line.v1->x),ay=units(line.v1->y),dx=units(line.dx),dy=units(line.dy);
            float u=std::clamp(((x-ax)*dx+(y-ay)*dy)/std::max(dx*dx+dy*dy,1e-6f),0.0f,1.0f);
            float distance=std::hypot(ax+dx*u-x,ay+dy*u-y);
            if(distance<best) {best=distance;width=chainLength[chainOf((int)(line.v1-vertexes))];}
        }
        return width;
    };
    int block=std::max(1,(int)std::lround(24/mapCell));
    for(int by=0;by<mapHeight;by+=block)for(int bx=0;bx<mapWidth;bx+=block) {
        int x=std::min(mapWidth-1,bx+(int)(hashUnit(bx,by,0x5a17u)*block)),y=std::min(mapHeight-1,by+(int)(hashUnit(bx,by,0x5a18u)*block));
        size_t i=(size_t)y*mapWidth+x;int sector=seamCells[i].own;
        if(sector==noSector||!indoor[sector]||sectors[sector].floorpic==skyflatnum)continue;
        float visible=contactCells[4*i+2]/255.0f;
        if(visible<0.5f)continue;
        float px=mapOrigin[0]+(x+0.5f)*mapCell,py=mapOrigin[1]+(y+0.5f)*mapCell,pz=bakeMap.sectors[sector].floor;
        float length=0,width=0;bool left=false;int last=sector;
        for(float t=4;t<1024;t+=4) {
            float qx=px+sunDirection[0]*t,qy=py+sunDirection[1]*t,qz=pz+sunDirection[2]*t;
            int cx=(int)std::floor((qx-mapOrigin[0])/mapCell),cy=(int)std::floor((qy-mapOrigin[1])/mapCell);
            if(cx<0||cy<0||cx>=mapWidth||cy>=mapHeight)break;
            int at=seamCells[(size_t)cy*mapWidth+cx].own;
            if(at==noSector||qz<bakeMap.sectors[at].floor)break;
            if(!indoor[at]||qz>bakeMap.sectors[at].ceiling) {
                left=bakeMap.sectors[at].sky;
                if(!indoor[at])width=openingWidth(last,at,qx,qy);
                break;
            }
            length=t;last=at;
        }
        if(!left||length<24)continue;
        float wide=std::clamp((width-128)/192,0.0f,1.0f),contrast=1-wide*wide*(3-2*wide);
        if(contrast<0.05f)continue;
        sunShafts.push_back({px,py,pz,length+24,visible*contrast,sector});
    }
}
static void findSkyOpenings() {
    skyOpeningOf.assign(numsectors,-1);skyOpenings.clear();
    for(int first=0;first<numsectors;++first) {
        if(sectors[first].ceilingpic!=skyflatnum||skyOpeningOf[first]>=0)continue;
        int id=(int)skyOpenings.size();skyOpenings.emplace_back();
        std::vector<int> stack={first};skyOpeningOf[first]=id;
        while(!stack.empty()) {
            const sector_t *sector=&sectors[stack.back()];stack.pop_back();
            for(int i=0;i<sector->linecount;++i) {
                const line_t *line=sector->lines[i];
                const sector_t *other=line->frontsector==sector?line->backsector:line->frontsector;
                if(other==sector)continue;
                if(other&&other->ceilingpic==skyflatnum) {
                    int n=(int)(other-sectors);
                    if(skyOpeningOf[n]<0) {skyOpeningOf[n]=id;stack.push_back(n);}
                    continue;
                }
                float length=std::hypot(units(line->dx),units(line->dy));
                skyOpenings[id].edge+=length;
                // Only a real gap counts (closed doors and ledges stay walls), and
                // only under a short rim: a ceiling hole sits just above the room's
                // ceiling, while cliffs around a canyon rise far above theirs.
                if(!other||std::min(ceilZ(sector),ceilZ(other))-std::max(floorZ(sector),floorZ(other))<24)continue;
                float rim=std::clamp((128-(ceilZ(sector)-ceilZ(other)))/64,0.0f,1.0f);
                if(rim>0)skyOpenings[id].indoor.push_back({other,length*rim});
            }
        }
    }
}
// How enclosed a sky sector's opening is: 0 for open air up to 1 where most
// of its edge opens into indoor sectors, as a hole in a ceiling does. light
// receives those sectors' current light, weighted by edge length.
static float enclosure(const sector_t *sector,float *light) {
    if(skyOpeningOf.size()!=(size_t)numsectors)findSkyOpenings();
    if(light)*light=0;
    int id=skyOpeningOf[sector-sectors];if(id<0)return 0;
    const SkyOpening &opening=skyOpenings[id];
    float open=0,sum=0;
    for(const auto &[other,length]:opening.indoor) {open+=length;sum+=length*lighting(other);}
    if(open<=0||opening.edge<=0)return 0;
    if(light)*light=sum/open;
    float t=std::clamp((open/opening.edge-0.3f)/0.3f,0.0f,1.0f);
    return t*t*(3-2*t);
}
// Sky sectors pass their enclosure and outdoor floor to the shader packed in
// sectorInfo w: 1 + round(enclosure*255) + round(floor*255)/256 (0 indoors).
// The floor is the lowest light sun shadow and sky occlusion may take the
// sector to: the light of the indoor sectors its opening leads into, by its
// enclosure. A hole in a bright room's ceiling then never shades below the
// room, while a courtyard with a door or two keeps its shadows.
float packOutdoor(const sector_t *sector,float *enclosed,float *floor) {
    float light,e=enclosure(sector,&light);
    if(enclosed)*enclosed=e;
    if(floor)*floor=light*e;
    return 1+std::round(e*255)+std::round(light*e*255)/256;
}
// The floor visibility bake remains the inexpensive map-surface sample.
// Actors use a bounded height-aware cache: each 8-unit XY / 16-unit Z bin
// shares one four-ray trace, while bins whose center belongs to another sector fall back
// to an exact sample rather than borrowing visibility across a wall.
static uint64_t actorSunVisibilityRevision=1;
void invalidateSunActorVisibility() {
    if(++actorSunVisibilityRevision==0)++actorSunVisibilityRevision;
}

float sunVisibilityAt(float x,float y) {
    if(!settings.sun||sunLevel<=0||contactCells.empty()||mapWidth<=0||mapHeight<=0)return 0;
    int cx=std::clamp((int)std::floor((x-mapOrigin[0])/mapCell),0,mapWidth-1);
    int cy=std::clamp((int)std::floor((y-mapOrigin[1])/mapCell),0,mapHeight-1);
    return contactCells[4*((size_t)cy*mapWidth+cx)+2]/255.0f;
}
float sunVisibilityAt(float x,float y,float z,const sector_t *sector) {
    if(!settings.sun||sunLevel<=0||bakeMap.sectors.size()!=(size_t)numsectors||
       !sector||mapWidth<=0||mapHeight<=0)return sunVisibilityAt(x,y);
    const int si=(int)(sector-sectors);
    if(si<0||si>=numsectors)return sunVisibilityAt(x,y);
    constexpr float sampleCellXY=8.0f,sampleCellZ=16.0f;
    const int qx=(int)std::floor(x/sampleCellXY),qy=(int)std::floor(y/sampleCellXY),
              qz=(int)std::floor(z/sampleCellZ);
    struct Entry {
        uint64_t revision=0;
        int x=0,y=0,z=0,sector=-1;
        float visibility=0;
    };
    static thread_local std::array<Entry,4096> cache{};
    uint32_t hash=2166136261u;
    auto mix=[&](uint32_t value){hash^=value;hash*=16777619u;};
    mix((uint32_t)qx);mix((uint32_t)qy);mix((uint32_t)qz);mix((uint32_t)si);
    mix((uint32_t)actorSunVisibilityRevision);
    mix((uint32_t)(actorSunVisibilityRevision>>32));
    Entry &entry=cache[hash&(cache.size()-1)];
    if(entry.revision==actorSunVisibilityRevision&&entry.x==qx&&entry.y==qy&&
       entry.z==qz&&entry.sector==si)return entry.visibility;

    const float sx=(qx+0.5f)*sampleCellXY,sy=(qy+0.5f)*sampleCellXY;
    const int cx=(int)std::floor((sx-mapOrigin[0])/mapCell),
              cy=(int)std::floor((sy-mapOrigin[1])/mapCell);
    // Near a linedef or narrow sector, use the actor's exact point. Check the
    // actual BSP sector rather than the coarser seam grid on very large maps.
    if(cx<0||cy<0||cx>=mapWidth||cy>=mapHeight||
       R_PointInSubsector((fixed_t)(sx*FRACUNIT),(fixed_t)(sy*FRACUNIT))->sector!=sector)
        return sunVisibility(bakeMap,si,x,y,z,sunDirection);

    const BakeSector &bounds=bakeMap.sectors[si];
    float sz=(qz+0.5f)*sampleCellZ;
    if(bounds.ceiling>bounds.floor+2.0f)
        sz=std::clamp(sz,bounds.floor+1.0f,bounds.ceiling-1.0f);
    else sz=z;
    const float visibility=sunVisibility(bakeMap,si,sx,sy,sz,sunDirection);
    entry={actorSunVisibilityRevision,qx,qy,qz,si,visibility};
    return visibility;
}

// The sky's 64x64 cloud texture is generated from this equation by
// buildCloudTexture() in images.cpp. The world evaluates its base field
// analytically, so it needs no new sampler or GPU binding.
static float cloudNoiseField(float u,float v) {
    const float x=2.0f*(float)doomPi*u,y=2.0f*(float)doomPi*v;
    return std::clamp(0.5f+0.19f*std::sin(x+std::sin(y))+
        0.16f*std::cos(2.0f*y-x)+0.10f*std::sin(3.0f*x+2.0f*y),0.0f,1.0f);
}
static float cloudSmooth(float low,float high,float value) {
    const float t=std::clamp((value-low)/(high-low),0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}
float sunCloudTransmissionAt(float x,float y,float z) {
    if(!settings.sunCloudShadows||!settings.sun||sunLevel<=0||sunDirection[2]<=0.16f||
       celestialCloudProjectionScale<=0.f||liveCelestialTransmission()<=0.f)return 1.0f;
    float wx=rainWind[0],wy=rainWind[1],wind=std::hypot(wx,wy);
    if(wind>0.001f){wx/=wind;wy/=wind;}
    else {wx=68.0f/std::hypot(68.0f,22.0f);wy=22.0f/std::hypot(68.0f,22.0f);}
    const float time=std::max(leveltime,0)/(float)TICRATE;
    const float traveledX=wx*(110.0f*time),traveledY=wy*(110.0f*time);
    const float slopeX=sunDirection[0]/sunDirection[2],slopeY=sunDirection[1]/sunDirection[2];
    // World-space equivalents of the sky deck's .31/14000 and .46/5700 planes.
    const float upperX=x+slopeX*(4340.0f-z)-traveledX*0.25f;
    const float upperY=y+slopeY*(4340.0f-z)-traveledY*0.25f;
    const float lowerX=x+slopeX*(2622.0f-z)-traveledX*0.90f;
    const float lowerY=y+slopeY*(2622.0f-z)-traveledY*0.90f;
    const float highField=cloudNoiseField(upperX/14000.0f,upperY/14000.0f);
    const float lowField=cloudNoiseField(lowerX/5700.0f+0.19f,lowerY/5700.0f+0.63f);
    // Thresholds compensate for the base field's 0.59 weight in the sky's
    // multi-scale blend; this aligns broad shadow banks without extra samples.
    const float high=cloudSmooth(0.424f,0.805f,highField)*cloudSmooth(0.025f,0.21f,sunDirection[2])*0.59f;
    const float low=cloudSmooth(0.483f,0.822f,lowField)*cloudSmooth(0.085f,0.31f,sunDirection[2])*0.74f;
    const float cover=1.0f-(1.0f-high)*(1.0f-low);
    return 1.f-celestialCloudProjectionScale*(1.f-std::clamp(1.0f-0.65f*cover,0.35f,1.0f));
}
std::array<float,3> liveCelestialTint() {
    const float cold=episodeAtmosphereNow==2&&!isEclipse(activeCelestial)
        ?0.30f*std::clamp(deimosBlizzardNow,0.f,1.f):0.f;
    std::array<float,3> tint{};
    for(int c=0;c<3;++c)tint[c]=weatherCelestialTint(sunTint[c],c,cold)*cycleFrame.tint[c];
    return tint;
}
static float sunLightAtSample(float x,float y,float z,const sector_t *sector,float light,float visible) {
    if(!sector||!settings.sun||sunLevel<=0||contactCells.empty())return light;
    const float weather=liveCelestialTransmission();
    if(weather<=0.f)return light; // Match the shader when the direct beam is fully obscured.
    const float direct=weather*sunCloudTransmissionAt(x,y,z);
    const float effectiveSunLevel=sunLevel*direct;
    float lifted=light+std::round(std::max(0.0f,effectiveSunLevel-light)*visible*16)/16;
    if(sector->ceilingpic!=skyflatnum)return lifted;
    float enclosed,floor;packOutdoor(sector,&enclosed,&floor);
    float shaded=light-std::round(light*(sunShade*direct)*(1-visible)*16)/16
                     +std::round(light*(sunGain*direct)*visible*16)/16;
    return std::max(std::round((shaded+(lifted-shaded)*enclosed)*16)/16,std::min(light,floor));
}
// CPU twins of the shader sunLight: legacy callers retain the floor sample;
// actor, weapon and eye callers may request their actual world-space height.
float sunLightAt(float x,float y,const sector_t *sector,float light) {
    const float z=sector?units(sector->floorheight)+1.0f:0.0f;
    return sunLightAtSample(x,y,z,sector,light,sunVisibilityAt(x,y));
}
float sunLightAt(float x,float y,float z,const sector_t *sector,float light) {
    return sunLightAtSample(x,y,z,sector,light,sunVisibilityAt(x,y,z,sector));
}
// CPU twin of seamLight at the nearest cell, for sprites and the weapon.
float seamLightAt(float x,float y,const sector_t *sector,float fallback) {
    if(!settings.softLight||seamCells.empty())return fallback;
    int cx=(int)std::floor((x-mapOrigin[0])/mapCell),cy=(int)std::floor((y-mapOrigin[1])/mapCell);
    if(cx<0||cy<0||cx>=mapWidth||cy>=mapHeight)return fallback;
    const auto &cell=seamCells[(size_t)cy*mapWidth+cx];
    uint16_t own=(uint16_t)(sector-sectors);
    if(cell.own!=own||cell.neighbor==noSector)return fallback;
    return fallback+(lighting(&sectors[cell.neighbor])-fallback)*(cell.weight&255)/510.0f;
}
void sunNewLevel() {activeSolarVariant=0;invalidateSunActorVisibility();activeCelestial=CelestialSource::Sun;sunLevel=0;celestialDaylightScale=1.f;sunBaked=false;skyOpeningOf.clear();skyOpenings.clear();sunShafts.clear();solarApertures.clear();beamAir.clear();}
void sunShutdown() {sunNewLevel();sunLevel=0;}
} // namespace doom3d
