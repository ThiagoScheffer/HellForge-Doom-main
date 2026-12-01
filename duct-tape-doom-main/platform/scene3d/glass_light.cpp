/* Solar light through stained glass: a leaded pane projects its colors into
   the room only when the back side has an unobstructed path to a sky ceiling
   along the canonical sun direction. The source-side visibility is sampled
   once per pane at bake time; receiver rays then test the exact pane, frame,
   intervening walls and decorations. Daylight comes from a finite disc, so
   the farther the light travels from the glass the softer it falls: a point
   averages the panes over a disc growing with that distance (glassSpread per
   unit), sharp pane shapes right below the window and a soft wash farther out.
   Bake source-neutral transmission separately; source tint and energy are
   applied live. Diffuse Window Light remains separate. */
#include "internal.h"

namespace doom3d {
// One wall piece in leaded glass: its line, side and traceRay part (0
// middle, 1 upper, 2 lower), the room's sector, its start and direction
// along the side, the normal into the room, its height range and texture
// placement (u at the start, v = anchor - z), as geometry.cpp draws it. The
// image is held, not looked up: the relight bakes on a worker thread while
// the main thread may add images.
struct GlassWindow {
    int line,side,part,sector,sourceSector;
    const Image *image;
    float ax,ay,ux,uy,nx,ny,length,bottom,top,u,anchor;
    float sunExposure=0;
};
static std::vector<GlassWindow> glassWindows;
constexpr float glassReach=512,glassStrength=1.8f,glassSpread=0.2f;

void findGlassWindows() {
    glassWindows.clear();
    if(!settings.emissive)return;
    for(int i=0;i<numlines;++i) {
        const line_t &line=lines[i];
        for(int side=0;side<2;++side) {
            if(line.sidenum[side]<0)continue;
            const side_t &s=sides[line.sidenum[side]];
            const sector_t *front=s.sector,*back=side?line.frontsector:line.backsector;
            const vertex_t *v1=side?line.v2:line.v1,*v2=side?line.v1:line.v2;
            float ax=units(v1->x),ay=units(v1->y),bx=units(v2->x),by=units(v2->y),length=std::hypot(bx-ax,by-ay);
            if(length<1)continue;
            float floor=floorZ(front),ceil=ceilZ(front),row=units(s.rowoffset);
            auto add=[&](int part,int texture,float bottom,float top,float anchor) {
                if(texture<=0||top<=bottom)return;
                const Image &image=wallImage(texturetranslation[texture]);
                if(!image.leaded)return;
                glassWindows.push_back({i,side,part,(int)(front-sectors),back?(int)(back-sectors):-1,&image,
                                        ax,ay,(bx-ax)/length,(by-ay)/length,
                                        (by-ay)/length,-(bx-ax)/length,length,bottom,top,
                                        units(s.textureoffset),anchor+row,0.0f});
            };
            if(!back) {
                float anchor=s.midtexture&&(line.flags&ML_DONTPEGBOTTOM)?floor+units(textureheight[s.midtexture]):ceil;
                add(0,s.midtexture,floor,ceil,anchor);
                continue;
            }
            float bf=floorZ(back),bc=ceilZ(back);
            if(bc<ceil&&!(front->ceilingpic==skyflatnum&&back->ceilingpic==skyflatnum))
                add(1,s.toptexture,std::max(bc,floor),ceil,
                    (line.flags&ML_DONTPEGTOP)?ceil:bc+(s.toptexture?units(textureheight[s.toptexture]):0));
            if(bf>floor)add(2,s.bottomtexture,floor,std::min(bf,ceil),(line.flags&ML_DONTPEGBOTTOM)?ceil:bf);
            if(s.midtexture) {
                float low=std::max(floor,bf),high=std::min(ceil,bc),height=units(textureheight[s.midtexture]);
                float anchor=(line.flags&ML_DONTPEGBOTTOM)?low+height:high;
                add(0,s.midtexture,std::max(low,anchor+row-height),std::min(high,anchor+row),anchor);
            }
        }
    }

    // A pane receives direct solar energy only if a ray from its back side
    // can actually reach a sky ceiling. Four pane samples allow a column,
    // lintel or nearby building to partially shade a large window. This is
    // load-time work (16 short visibility rays per pane), not per-frame work.
    if(!settings.sun||sunLevel<=0)return;
    for(GlassWindow &w:glassWindows) {
        if(w.sourceSector<0)continue; // A one-sided wall has no source-side sector.
        const float outward=-(sunDirection[0]*w.nx+sunDirection[1]*w.ny);
        if(outward<=0.001f)continue; // Sun is on the room side of this pane.
        float visible=0.0f;
        for(float along:{0.25f,0.75f})for(float height:{0.25f,0.75f}) {
            const float epsilon=0.05f;
            const float x=w.ax+w.ux*w.length*along+sunDirection[0]*epsilon;
            const float y=w.ay+w.uy*w.length*along+sunDirection[1]*epsilon;
            const float z=w.bottom+(w.top-w.bottom)*height+sunDirection[2]*epsilon;
            visible+=sunVisibility(bakeMap,w.sourceSector,x,y,z,sunDirection);
        }
        w.sunExposure=visible*0.25f;
    }
}

bool hasSolarGlassWindows() {
    return settings.sun&&sunLevel>0&&std::any_of(glassWindows.begin(),glassWindows.end(),[](const GlassWindow &w){return w.sunExposure>0;});
}

void hashGlassBakeInputs(BakeKeyHash &hash) {
    // Version the separated transmission layout and source-side exposure.
    // Retain the source identity for the existing dependent bake contract;
    // live weather and cloud transmission are deliberately absent.
    hash.text("stained-glass-neutral-transmission-v3");
    hash.value(settings.sun);
    hash.value(sunLevel);
    hash.fields(sunDirection[0],sunDirection[1],sunDirection[2],
                sunTint[0],sunTint[1],sunTint[2]);
    hash.length(glassWindows.size());
    if(glassWindows.empty())return;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    hash.blob(palette,256*3);
    std::map<const Image *,uint64_t> materials;
    for(const auto &window:glassWindows) {
        hash.fields(window.line,window.part,window.sector,window.sourceSector,
                    window.ax,window.ay,window.ux,window.uy,window.nx,window.ny,
                    window.length,window.bottom,window.top,window.u,window.anchor,window.sunExposure);
        const auto &image=*window.image;
        auto [it,inserted]=materials.try_emplace(&image);
        if(inserted) {
            BakeKeyHash material;
            material.fields(image.width,image.height);
            material.blob(image.pixels.data(),image.pixels.size());
            material.blob(image.emission.data(),image.emission.size());
            it->second=material.result();
        }
        hash.component(it->second);
    }
}

void addGlassLight(const BakeMap &map,int sector,float x,float y,float z,const float normal[3],float out[3]) {
    if(!settings.sun||sunLevel<=0||glassWindows.empty())return;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    const float *sun=sunDirection; // From the receiver toward the global sun.
    for(const GlassWindow &w:glassWindows) {
        if(w.sunExposure<=0.0f)continue;
        float depth=(x-w.ax)*w.nx+(y-w.ay)*w.ny;
        if(depth<=1||depth>glassReach)continue;
        // w.n points into the room. The sun must lie on the opposite side of
        // the pane, and the ray from this sample toward the sun must hit this
        // exact window. Oblique sunlight shifts the pane intersection along it.
        float outward=-(sun[0]*w.nx+sun[1]*w.ny);
        if(outward<=0.001f)continue;
        float distance=depth/outward;
        if(distance>glassReach)continue;
        float along=(x-w.ax)*w.ux+(y-w.ay)*w.uy+
                    distance*(sun[0]*w.ux+sun[1]*w.uy);
        float height=z+distance*sun[2];
        float facing=normal[0]*sun[0]+normal[1]*sun[1]+normal[2]*sun[2];
        if(facing<=0||along<=0||along>=w.length||height<=w.bottom||height>=w.top)continue;
        BakeHit hit;
        if(traceRay(map,sector,x,y,z,sun,distance+2,SkyCeiling::open,&hit))continue;
        if(hit.kind!=BakeHit::wall||hit.line!=w.line||hit.part!=w.part||hit.sector!=w.sector)continue;
        // The panes over a disc on the glass (a golden-angle spiral); off the
        // window the disc sees wall, which lets no light through.
        const Image &image=*w.image;
        float radius=distance*glassSpread,seen[3]={};
        int samples=radius<0.75f?1:16;
        for(int k=0;k<samples;++k) {
            float r=samples>1?radius*std::sqrt((k+0.5f)/samples):0,a=k*2.39996323f;
            float u=along+r*std::cos(a),h=height+r*std::sin(a);
            if(u<=0||u>=w.length||h<=w.bottom||h>=w.top)continue;
            int tx=((int)std::floor(w.u+u)%image.width+image.width)%image.width;
            int ty=((int)std::floor(w.anchor-h)%image.height+image.height)%image.height;
            size_t texel=(size_t)ty*image.width+tx;
            if(texel>=image.emission.size()||!image.emission[texel])continue;
            const byte *rgb=palette+image.pixels[2*texel]*3;
            for(int c=0;c<3;++c)seen[c]+=rgb[c]/255.0f*image.emission[texel]/255.0f;
        }
        float fade=1-distance/glassReach;
        float amount=glassStrength*facing*fade*w.sunExposure/samples;
        for(int c=0;c<3;++c)out[c]+=seen[c]*amount;
    }
}
void glassLightShutdown() {glassWindows.clear();}
} // namespace doom3d
