/* Effects in the air: mist, sunbeams, heat haze and dust motes. */
#include "internal.h"
#include "../sprite_frustum.h"

namespace doom3d {
// Dust scatters sunlight mostly onward: a Henyey-Greenstein lobe (g 0.35,
// averaging 1 over all directions) brightens beams seen toward the sun, about
// 1.7x, and dims them from behind, about 0.55x. x, y, z: eye to the point.
static float sunScatter(float x,float y,float z) {
    if(!settings.sunScatter)return 1;
    constexpr float g=0.35f;
    float distance=std::sqrt(x*x+y*y+z*z);
    if(distance<1e-3f)return 1;
    float toward=(x*sunDirection[0]+y*sunDirection[1]+z*sunDirection[2])/distance;
    return (1-g*g)/std::pow(1+g*g-2*g*toward,1.5f);
}
// Project a conservative screen rectangle for each bounded prism. The
// fragment shader intersects the real volume, not this proxy rectangle.
static void buildSolarVolumes(const Uniforms &camera) {
    const float *d=sunDirection,*eye=camera.eye;
    const float transmission=std::clamp(camera.sun[3],0.f,1.5f)*std::clamp(settings.solarShaftDensity,0.f,100.f)/40.f;
    if(transmission<=0.f)return;
    for(const auto &source:solarApertures) {
        if(source.dirty)continue; // Never display a stale shaft through changed geometry.
        for(const SolarVolume &s:source.volumes) {
        const bool horizontal=(s.flags&16u)!=0;
        // Live aperture limits guard against the worker's quantized snapshot.
        if(horizontal) {if(std::abs(ceilZ(&sectors[s.sector])-s.z)>1.f)continue;}
        else {
            const auto &line=lines[s.portal];
            const float low=std::max(floorZ(line.frontsector),floorZ(line.backsector));
            const float high=std::min(ceilZ(line.frontsector),ceilZ(line.backsector));
            if(s.z<low-.1f||s.z+s.height>high+.1f)continue;
        }
        const float vx=horizontal?-s.uy:0.f,vy=horizontal?s.ux:0.f,vz=horizontal?0.f:1.f;
        const float center[3]={s.x+(s.ux*s.width+vx*s.height-d[0]*s.length)*.5f,
            s.y+(s.uy*s.width+vy*s.height-d[1]*s.length)*.5f,s.z+(vz*s.height-d[2]*s.length)*.5f};
        const float distance=std::sqrt((center[0]-eye[0])*(center[0]-eye[0])+(center[1]-eye[1])*(center[1]-eye[1])+(center[2]-eye[2])*(center[2]-eye[2]));
        const float radius=(s.width+s.height+s.length)*.5f;
        if(distance>1600.f+radius)continue;
        const float far=std::clamp((1600.f+radius-distance)/500.f,0.f,1.f);
        const float strength=s.strength*far*transmission*sunCloudTransmissionAt(center[0],center[1],center[2]);
        if(strength<.002f)continue;
        float lo[2]={INFINITY,INFINITY},hi[2]={-INFINITY,-INFINITY};
        float points[8][3];
        auto project=[&](const float *q) {
            if(q[2]<camera.projection[2])return;
            for(int i=0;i<2;++i) {float v=q[i]*camera.projection[i]/q[2];lo[i]=std::min(lo[i],v);hi[i]=std::max(hi[i],v);}
        };
        for(int i=0;i<8;++i) {
            float u=(i&1)?s.width:0.f,v=(i&2)?s.height:0.f,t=(i&4)?s.length:0.f;
            float q[3]={s.x+s.ux*u+vx*v-d[0]*t-eye[0],s.y+s.uy*u+vy*v-d[1]*t-eye[1],s.z+vz*v-d[2]*t-eye[2]};
            for(int k=0;k<3;++k) {const float *axis=k==0?camera.right:k==1?camera.up:camera.forward;points[i][k]=q[0]*axis[0]+q[1]*axis[1]+q[2]*axis[2];}
            project(points[i]);
        }
        // Clip the 12 prism edges against the near plane before projection.
        for(int i=0;i<8;++i)for(int bit:{1,2,4})if(!(i&bit)) {
            const float *a=points[i],*b=points[i|bit];const float nearZ=camera.projection[2];
            if((a[2]<nearZ)==(b[2]<nearZ))continue;
            const float t=(nearZ-a[2])/(b[2]-a[2]);float q[3]={a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t,nearZ};project(q);
        }
        for(int i=0;i<2;++i){lo[i]=std::max(-1.f,lo[i]);hi[i]=std::min(1.f,hi[i]);}
        if(lo[0]>=hi[0]||lo[1]>=hi[1])continue;
        auto vertex=[&](float x,float y) {
            Vertex v={x,y,0,s.ux,s.uy,strength,MODE_SCREEN|MODE_SUNBEAM};
            v.red=s.x;v.green=s.y;v.blue=s.z;v.sunU=s.width;v.sunV=s.height;
            std::memcpy(&v.statics,&s.endBase,sizeof(float));
            std::memcpy(&v.lightMask[0],&s.endU,sizeof(float));std::memcpy(&v.lightMask[1],&s.endV,sizeof(float));
            v.lampTint=s.flags|(settings.sunScatter?32u:0u);
            return v;
        };
        quad(shaftVertices,vertex(lo[0],lo[1]),vertex(hi[0],lo[1]),vertex(hi[0],hi[1]),vertex(lo[0],hi[1]));
        }
    }
}
// Sunbeam ribbons: each baked shaft as a quad turned about its axis to face
// the eye, drawn additively after the world without writing depth; mist.frag
// softens its edges, ends and contact with geometry. Shafts over a floor that
// has since moved are skipped.
void buildShafts(const Uniforms &camera) {
    shaftVertices.clear();
    if(!settings.sunShafts||!settings.sun||camera.sun[3]<=0||camera.effects[2]!=0)return;
    if(activeCelestial==CelestialSource::Sun){buildSolarVolumes(camera);return;}
    const float *d=sunDirection,*eye=camera.eye;
    for(const SunShaft &s:sunShafts) {
        if(std::fabs(floorZ(&sectors[s.sector])-s.z)>1)continue;
        float half=s.length*0.5f,mid[3]={s.x+d[0]*half-eye[0],s.y+d[1]*half-eye[1],s.z+d[2]*half-eye[2]};
        float distance=std::sqrt(mid[0]*mid[0]+mid[1]*mid[1]+mid[2]*mid[2]);
        if(distance>1600||mid[0]*camera.forward[0]+mid[1]*camera.forward[1]+mid[2]*camera.forward[2]<-half)continue;
        float side[3]={d[1]*mid[2]-d[2]*mid[1],d[2]*mid[0]-d[0]*mid[2],d[0]*mid[1]-d[1]*mid[0]};
        float across=std::sqrt(side[0]*side[0]+side[1]*side[1]+side[2]*side[2]);
        if(across<1e-3f)continue;
        // Seen down the axis a ribbon turns edge-on, so it fades out.
        float facing=std::min(1.0f,across/distance*2.5f),far=std::clamp((1600-distance)/500,0.0f,1.0f);
        const float cloud=sunCloudTransmissionAt(s.x+d[0]*half,s.y+d[1]*half,s.z+d[2]*half);
        float alpha=s.strength*facing*far*liveCelestialTransmission()*cloud*celestialProfile(activeCelestial,settings.eclipsePresentation,settings.eclipseWorldIntensity).energy*celestialDaylightScale;
        if(alpha<0.02f)continue;
        for(float &c:side)c*=14/across;
        auto vertex=[&](float u,float v) {
            float t=v*s.length,x=s.x+d[0]*t+side[0]*u,y=s.y+d[1]*t+side[1]*u,z=s.z+d[2]*t+side[2]*u;
            Vertex out={x,y,z,u,v,alpha*sunScatter(x-eye[0],y-eye[1],z-eye[2]),MODE_SUNBEAM};
            out.red=camera.sun[0];out.green=camera.sun[1];out.blue=camera.sun[2];
            return out;
        };
        quad(shaftVertices,vertex(-1,0),vertex(1,0),vertex(1,1),vertex(-1,1));
    }
}
namespace {
struct MistSubsector {
    size_t index, sector, firstTriangle, endTriangle;
};
// The fan always starts at point zero; edge identifies the other two points.
struct MistTriangle {
    size_t subsector, edge;
};
struct MistLayer {
    size_t sector;
    float z,u,v,alpha;
};
struct MistOrder {
    float depth;
    size_t triangle, layer;
};
std::vector<MistSubsector> mistSubsectors;
std::vector<MistTriangle> mistTriangles;
std::vector<MistLayer> mistLayers;
std::vector<MistOrder> mistOrder;
bool mistTopologyReady=false;
}

void clearMistTopology() {
    decltype(mistSubsectors){}.swap(mistSubsectors);
    decltype(mistTriangles){}.swap(mistTriangles);
    decltype(mistLayers){}.swap(mistLayers);
    decltype(mistOrder){}.swap(mistOrder);
    mistTopologyReady=false;
}

void buildMistTopology() {
    if(mistTopologyReady||floors.size()!=(size_t)numsubsectors||
       floorBounds.size()!=floors.size()||sectorFloors.size()!=(size_t)numsectors||
       sectorMist.size()!=sectorFloors.size())return;
    for(size_t sector=0;sector<sectorMist.size();++sector) {
        const auto &mist=sectorMist[sector];
        if(!mist.makesMist())continue;
        for(size_t leaf:sectorFloors[sector]) {
            if(leaf>=floors.size()||floors[leaf].size()<3)continue;
            const size_t first=mistTriangles.size();
            for(size_t edge=1;edge+1<floors[leaf].size();++edge)
                mistTriangles.push_back({leaf,edge});
            mistSubsectors.push_back({leaf,sector,first,mistTriangles.size()});
        }
    }
    // Keep the legacy subsector/layer/fan order for equal-depth triangles.
    std::sort(mistSubsectors.begin(),mistSubsectors.end(),
        [](const auto &a,const auto &b){return a.index<b.index;});
    mistTopologyReady=true;
}

void buildMist(const Uniforms &camera) {
    mistVertices.clear();
    if(!settings.fog||camera.effects[2]!=0)return;
    const uint64_t start=profileStart();
    const bool profiled=profile.enabled;
    if(!mistTopologyReady) {
        buildMistTopology();
        if(!mistTopologyReady)return; // Map polygons and sector classifications are not ready.
    }
    mistOrder.clear();
    mistLayers.clear();
    const doom_sprite_frustum::Camera frustum{
        {camera.eye[0],camera.eye[1],camera.eye[2]},
        {camera.right[0],camera.right[1],camera.right[2]},
        {camera.up[0],camera.up[1],camera.up[2]},
        {camera.forward[0],camera.forward[1],camera.forward[2]},
        camera.projection[0],camera.projection[1],camera.projection[2]};
    if(profiled)profile.frame.mistCandidateSubsectors=(int)mistSubsectors.size();
    for(const auto &entry:mistSubsectors) {
        const auto &sector=sectors[entry.sector];
        const auto &mist=sectorMist[entry.sector];
        if(sector.floorpic==skyflatnum)continue;
        // Blood and mud are not sources of floor mist, even in pits or
        // sectors with a damaging-floor special.
        char flatName[9];
        memcpy(flatName,lumpinfo[firstflat+sector.floorpic].name,8);flatName[8]=0;
        if(!strncmp(flatName,"BLOOD",5)||!strncmp(flatName,"MUD",3))continue;
        const auto &bounds=floorBounds[entry.index];
        if(camera.eye[0]<bounds[0]-2000||camera.eye[0]>bounds[2]+2000||
           camera.eye[1]<bounds[1]-2000||camera.eye[1]>bounds[3]+2000) {
            if(profiled)++profile.frame.mistCulledSubsectors;
            continue;
        }
        const float bottom=floorZ(&sector),top=ceilZ(&sector);
        const float extent=std::min(mist.pit?24.0f:16.0f,std::max(0.0f,top-bottom-2));
        if(extent<4)continue;
        // The full current layer range stays inside these bounds. The shared
        // clip-space test keeps edge and near-plane crossings conservatively.
        if(doom_sprite_frustum::outside(
            {{bounds[0],bounds[1],bottom},{bounds[2],bounds[3],bottom+extent}},frustum)) {
            if(profiled)++profile.frame.mistCulledSubsectors;
            continue;
        }
        if(profiled)++profile.frame.mistVisibleSubsectors;
        const auto &poly=floors[entry.index];
        const int layers=mist.pit?4:3;
        for(int layer=0;layer<layers;++layer) {
            const float z=bottom+extent*(layer+1)/(layers+1);
            float alpha=(mist.toxic?0.09f:mist.liquid?0.075f:0.06f)*(mist.outdoor?0.65f:1.0f);
            alpha*=1.0f-layer*0.15f;
            const size_t layerIndex=mistLayers.size();
            mistLayers.push_back({entry.sector,z,layer*0.31f,layer*0.17f,alpha});
            for(size_t i=entry.firstTriangle;i<entry.endTriangle;++i) {
                const size_t edge=mistTriangles[i].edge;
                float depth=0;
                for(Point p:{poly[0],poly[edge],poly[edge+1]})
                    depth+=(p.x-camera.eye[0])*camera.forward[0]+(p.y-camera.eye[1])*camera.forward[1]+(z-camera.eye[2])*camera.forward[2];
                mistOrder.push_back({depth,i,layerIndex});
            }
        }
    }
    const uint64_t sortStart=profileStart();
    std::stable_sort(mistOrder.begin(),mistOrder.end(),[](const auto &a,const auto &b){return a.depth>b.depth;});
    profileAdd(profile.frame.mistSortMs,sortStart);

    mistVertices.reserve(mistOrder.size()*3);
    for(const auto &item:mistOrder) {
        const auto &triangle=mistTriangles[item.triangle];
        const auto &layer=mistLayers[item.layer];
        const auto &poly=floors[triangle.subsector];
        const auto &color=sectorMist[layer.sector].color;
        for(Point p:{poly[0],poly[triangle.edge],poly[triangle.edge+1]})
            mistVertices.push_back({p.x,p.y,layer.z,layer.u,layer.v,layer.alpha,0,color[0],color[1],color[2]});
    }
    if(profiled) {
        profileAdd(profile.frame.mistBuildMs,start);
        profile.frame.mistBuildMs-=profile.frame.mistSortMs;
        profile.frame.mistTriangles=(int)mistOrder.size();
        profile.frame.mistVertices=(int)mistVertices.size();
    }
}

// Heat haze: hot-air volumes over lava and hot damaging floors (40 units
// high, side walls along the sector's edges to cooler neighbors) and small
// boxes over warm flames. Heat per vertex: full at the source, a third at
// the top; present.frag turns it into a raster shimmer.
void buildHeat(const Uniforms &camera) {
    heatVertices.clear();
    if(!settings.heatHaze||camera.effects[2]!=0||sectorMist.size()!=(size_t)numsectors)return;
    auto vertex=[&](float x,float y,float z,float heat) {
        float fade=std::clamp((2400-std::hypot(x-camera.eye[0],y-camera.eye[1]))/600,0.0f,1.0f);
        return Vertex{x,y,z,0,0,heat*fade,0};
    };
    constexpr float rise=40;
    for(int i=0;i<numsubsectors;++i) {
        const auto &poly=floors[i];if(poly.size()<3)continue;
        const sector_t &sector=*subsectors[i].sector;
        if(!sectorMist[&sector-sectors].makesHeatHaze()||sector.floorpic==skyflatnum)continue;
        char flatName[9];memcpy(flatName,lumpinfo[firstflat+sector.floorpic].name,8);flatName[8]=0;
        if(!strncmp(flatName,"BLOOD",5)||!strncmp(flatName,"MUD",3))continue;
        const auto &b=floorBounds[i];
        if(camera.eye[0]<b[0]-2400||camera.eye[0]>b[2]+2400||camera.eye[1]<b[1]-2400||camera.eye[1]>b[3]+2400)continue;
        float top=std::min(ceilZ(&sector),floorZ(&sector)+rise);
        if(top<=floorZ(&sector)+2)continue;
        for(size_t n=1;n+1<poly.size();++n)for(Point p:{poly[0],poly[n],poly[n+1]})heatVertices.push_back(vertex(p.x,p.y,top,0.35f));
    }
    for(int i=0;i<numlines;++i) {
        const line_t &line=lines[i];
        for(int side=0;side<2;++side) {
            const sector_t *own=side?line.backsector:line.frontsector,*other=side?line.frontsector:line.backsector;
            if(!own||!sectorMist[own-sectors].makesHeatHaze()||own->floorpic==skyflatnum||
               (other&&sectorMist[other-sectors].makesHeatHaze()))continue;
            char flatName[9];memcpy(flatName,lumpinfo[firstflat+own->floorpic].name,8);flatName[8]=0;
            if(!strncmp(flatName,"BLOOD",5)||!strncmp(flatName,"MUD",3))continue;
            float ax=units(line.v1->x),ay=units(line.v1->y),bx=units(line.v2->x),by=units(line.v2->y);
            if(std::hypot((ax+bx)/2-camera.eye[0],(ay+by)/2-camera.eye[1])>2400)continue;
            float floor=floorZ(own),top=std::min(ceilZ(own),floor+rise);
            if(top<=floor+2)continue;
            quad(heatVertices,vertex(ax,ay,floor,1),vertex(bx,by,floor,1),vertex(bx,by,top,0.35f),vertex(ax,ay,top,0.35f));
        }
    }
    for(int i=0;i<numsectors;++i)for(mobj_t *thing=sectors[i].thinglist;thing;thing=thing->snext) {
        if(thing->sprite==SPR_CAND||thing->sprite==SPR_CBRA||
           thing->sprite==SPR_POB1||thing->sprite==SPR_POB2||!decorationLight(*thing))continue;
        BakeLight flame=decorationSource(*thing);
        if(std::hypot(flame.x-camera.eye[0],flame.y-camera.eye[1])>1200)continue;
        if(!(flame.color[0]>flame.color[1]*1.15f&&flame.color[0]>flame.color[2]*1.5f))continue;
        float h=10,z0=flame.z-12,z1=flame.z+36;
        Point c[4]={{flame.x-h,flame.y-h},{flame.x+h,flame.y-h},{flame.x+h,flame.y+h},{flame.x-h,flame.y+h}};
        for(int n=0;n<4;++n) {
            Point a=c[n],b=c[(n+1)%4];
            quad(heatVertices,vertex(a.x,a.y,z0,0.8f),vertex(b.x,b.y,z0,0.8f),vertex(b.x,b.y,z1,0),vertex(a.x,a.y,z1,0));
        }
        quad(heatVertices,vertex(c[0].x,c[0].y,z1,0),vertex(c[1].x,c[1].y,z1,0),vertex(c[2].x,c[2].y,z1,0),vertex(c[3].x,c[3].y,z1,0));
    }
    if(settings.infernalFX&&settings.infernalStyle!=0){buildInfernalFXHeat(camera);}
    else if(p_hellfire_visuals){
        struct Hot {const Uniforms *camera;const mobj_t *a[4]={};int ticks[4]={};int count=0;} hot{&camera};
        P_HellfireVisit(+[](const mobj_t *a,int t,void *data){auto &r=*static_cast<Hot*>(data);if(r.count>=4||!a->subsector||std::hypot(units(a->x)-r.camera->eye[0],units(a->y)-r.camera->eye[1])>640.f)return;r.a[r.count]=a;r.ticks[r.count++]=t;},&hot);
        for(int i=0;i<hot.count;++i){const auto *a=hot.a[i];const float x=units(a->x),y=units(a->y),z=units(a->z),r=std::clamp(units(a->radius),12.f,32.f),top=std::min(units(a->ceilingz),z+units(a->height)+24.f),strength=.45f*std::clamp(hot.ticks[i]/35.f,0.f,1.f);if(top<=z+2)continue;
            const Point c[4]={{x-r,y-r},{x+r,y-r},{x+r,y+r},{x-r,y+r}};for(int n=0;n<4;++n){auto p=c[n],q=c[(n+1)%4];quad(heatVertices,vertex(p.x,p.y,z,strength),vertex(q.x,q.y,z,strength),vertex(q.x,q.y,top,0),vertex(p.x,p.y,top,0));}
        }
    }
}
// Dust motes: one speck in about half of the 48-unit cells around the eye,
// world-anchored with a slow tic-stepped drift, shown only where the
// flashlight beam or a sunbeam (in beamAir) catches it: a point is sunlit when the
// floor point its sun ray leaves from is (the floor sun map, baked at
// sunElevation). Each is one Doom pixel across at its distance.
void buildDust(const Uniforms &camera) {
    if(!settings.dust||camera.effects[2]!=0||seamCells.empty())return;
    const Flash *beam=flashlightOn&&flashes.count&&doom_flash_handheld(&flashes.lights[0])?&flashes.lights[0]:nullptr;
    bool sun=settings.sun&&sunLevel>0&&liveCelestialTransmission()>0&&!contactCells.empty();
    if(!beam&&!sun)return;
    constexpr float cell=48;
    float t=leveltime/(float)TICRATE;
    int gx0=(int)std::floor(camera.eye[0]/cell),gy0=(int)std::floor(camera.eye[1]/cell),gz0=(int)std::floor(camera.eye[2]/cell);
    for(int gz=gz0-2;gz<=gz0+2;++gz)for(int gy=gy0-6;gy<=gy0+6;++gy)for(int gx=gx0-6;gx<=gx0+6;++gx) {
        uint32_t seed=(uint32_t)gz*83492791u;
        if(hashUnit(gx,gy,seed)<0.5f)continue;
        float phase=hashUnit(gx,gy,seed^7u)*2*doomPi;
        float p[3]={(gx+hashUnit(gx,gy,seed^1u))*cell+6*std::sin(t*0.31f+phase),(gy+hashUnit(gx,gy,seed^2u))*cell+6*std::cos(t*0.27f+phase),
                    (gz+hashUnit(gx,gy,seed^3u))*cell+4*std::sin(t*0.19f+phase*1.7f)};
        float dx=p[0]-camera.eye[0],dy=p[1]-camera.eye[1],dz=p[2]-camera.eye[2],distance=std::sqrt(dx*dx+dy*dy+dz*dz);
        if(distance<24||distance>320)continue;
        int cx=(int)std::floor((p[0]-mapOrigin[0])/mapCell),cy=(int)std::floor((p[1]-mapOrigin[1])/mapCell);
        if(cx<0||cy<0||cx>=mapWidth||cy>=mapHeight)continue;
        int own=seamCells[(size_t)cy*mapWidth+cx].own;
        if(own==noSector)continue;
        const sector_t &sector=sectors[own];
        // Rain washes the air under the sky clear of dust (weather.cpp).
        if(rainNow>0.01f&&sector.ceilingpic==skyflatnum)continue;
        float floor=floorZ(&sector);
        if(p[2]<floor+2||p[2]>ceilZ(&sector)-2)continue;
        float bright=0,color[3]={};
        if(beam) {
            float amount=flashAt(p[0],p[1],p[2],*beam)/beam->strength;
            bright+=amount;for(int c=0;c<3;++c)color[c]+=beam->color[c]*amount;
        }
        if(sun&&(size_t)own<beamAir.size()&&beamAir[own]) {
            float lift=(p[2]-floor)/std::tan(sunElevation);
            int fx=std::clamp((int)std::floor((p[0]-sunAzimuth[0]*lift-mapOrigin[0])/mapCell),0,mapWidth-1);
            int fy=std::clamp((int)std::floor((p[1]-sunAzimuth[1]*lift-mapOrigin[1])/mapCell),0,mapHeight-1);
            float visible=contactCells[4*((size_t)fy*mapWidth+fx)+2]/255.0f*0.6f*liveCelestialTransmission()*sunCloudTransmissionAt(p[0],p[1],p[2])*celestialProfile(activeCelestial,settings.eclipsePresentation,settings.eclipseWorldIntensity).energy*celestialDaylightScale;
            bright+=visible;for(int c=0;c<3;++c)color[c]+=camera.sun[c]*visible;
        }
        if(bright<0.05f)continue;
        float glint=std::min(1.0f,0.55f+0.5f*bright),h=std::max(0.25f,distance/(100*camera.projection[1]))*0.5f,alpha=std::min(0.75f,bright*0.9f);
        auto vertex=[&](float sx,float sz) {
            Vertex v={p[0]+camera.right[0]*sx+camera.up[0]*sz,p[1]+camera.right[1]*sx+camera.up[1]*sz,p[2]+camera.right[2]*sx+camera.up[2]*sz,0,0,alpha,0};
            v.red=std::min(1.0f,color[0]/bright*glint);v.green=std::min(1.0f,color[1]/bright*glint);v.blue=std::min(1.0f,color[2]/bright*glint);
            return v;
        };
        quad(particleVertices,vertex(-h,h),vertex(h,h),vertex(h,-h),vertex(-h,-h));
    }
}
} // namespace doom3d
