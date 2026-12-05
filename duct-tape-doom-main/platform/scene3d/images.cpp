/* Textures from the WAD: upload with palette mips (sprites with their normals), bump
   relief, emissive masks and monitor glass; average and brightest colors. */
#include "internal.h"
#include "liquid_detail_map.h"
#include "../sky_cycle_rules.h"
#include <cassert>
#include <cstring>
#include <numeric>
#include "sky_atmosphere.h"
#include "sky_effects.h"
#include "../shaders/living_surfaces.h"
#include "../monster_regions.h"
#include "../monster_eye_damage.h"
#include "../monster_skin_damage.h"
#include "../monster_skin_regions.h"
#include "../corpse_decomposition.h"
#include "../wall_immersion_regions.h"
#include "../adaptive_uac_art.h"

namespace doom3d {
// Keep all lazily loaded textures on the same recognition policy until the
// next level reset, including textures first seen after changing F4.
static bool adaptiveEmissiveActive=false;
void latchAdaptiveEmissive() {adaptiveEmissiveActive=settings.adaptiveEmissive!=0;}
std::vector<unsigned> paletteLUTColors(const unsigned *palette) {
    std::vector<unsigned> colors(32*32*32);
    for(int b=0;b<32;++b)for(int g=0;g<32;++g)for(int r=0;r<32;++r) {
        int red=(r*255+15)/31,green=(g*255+15)/31,blue=(b*255+15)/31,best=0,bestDistance=INT_MAX;
        for(int i=0;i<256;++i) {
            int dr=red-int((palette[i]>>16)&255),dg=green-int((palette[i]>>8)&255),db=blue-int(palette[i]&255);
            int distance=dr*dr+dg*dg+db*db;
            if(distance<bestDistance) {bestDistance=distance;best=i;}
        }
        colors[(b*32+g)*32+r]=palette[best];
    }
    return colors;
}
void buildCloudTexture() {
    // Periodic, deterministic low-frequency cloud texture; no downloaded assets.
    std::array<byte,64*64> pixels;
    for(int y=0;y<64;++y)for(int x=0;x<64;++x) {
        float u=x*doomPi/32,v=y*doomPi/32;
        float cloud=0.5f+0.19f*sin(u+sin(v))+0.16f*cos(v*2-u)+0.10f*sin(u*3+v*2);
        pixels[y*64+x]=(byte)(std::clamp(cloud,0.0f,1.0f)*255);
    }
    cloudTexture=gpuCreateTexture(GpuFormat::R8,64,64,pixels.data(),64);
    if(!cloudTexture)I_Error((char*)"Could not allocate cloud texture");
}
// Palette mip levels for walls and flats, as software Quake built them: each
// level texel averages the colors it covers (weighted by coverage) and snaps
// back to the nearest PLAYPAL entry, so the shader keeps applying the live
// palette (damage and pickup flashes). Coverage and the emissive mask
// average; monitor glass takes the middle texel. Returns every level after
// the first, packed at the texture's channel count, and counts all levels.
static std::vector<byte> paletteMips(int w,int h,const byte *base,int channels,int &levels) {
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    // Nearest entries by 5-bit color cell, filled as cells are first used.
    static std::array<byte,768> cachedPalette={};
    static std::vector<short> nearest;
    if(nearest.empty()||memcmp(cachedPalette.data(),palette,768)) {
        memcpy(cachedPalette.data(),palette,768);nearest.assign(32*32*32,-1);
    }
    auto snap=[&](float r,float g,float b) {
        int cell=(std::min(31,(int)(r/8))<<10)|(std::min(31,(int)(g/8))<<5)|std::min(31,(int)(b/8));
        if(nearest[cell]<0) {
            float cr=(cell>>10)*8+4.0f,cg=((cell>>5)&31)*8+4.0f,cb=(cell&31)*8+4.0f,best=1e30f;
            for(int i=0;i<256;++i) {
                float dr=palette[i*3]-cr,dg=palette[i*3+1]-cg,db=palette[i*3+2]-cb;
                float d=2*dr*dr+4*dg*dg+3*db*db;
                if(d<best) {best=d;nearest[cell]=(short)i;}
            }
        }
        return (byte)nearest[cell];
    };
    std::vector<byte> out;levels=1;
    for(int lw=w,lh=h;lw>1||lh>1;++levels) {
        lw=std::max(1,lw/2);lh=std::max(1,lh/2);
        for(int y=0;y<lh;++y) for(int x=0;x<lw;++x) {
            int x0=x*w/lw,x1=std::max(x0+1,(x+1)*w/lw),y0=y*h/lh,y1=std::max(y0+1,(y+1)*h/lh);
            double rgb[3]={},coverage=0,mask=0;int count=0;
            for(int sy=y0;sy<y1;++sy) for(int sx=x0;sx<x1;++sx) {
                const byte *p=base+((size_t)sy*w+sx)*channels;
                for(int c=0;c<3;++c)rgb[c]+=palette[p[0]*3+c]*(double)p[1];
                coverage+=p[1];if(channels==4)mask+=p[2];++count;
            }
            const byte *middle=base+((size_t)((y0+y1)/2)*w+(x0+x1)/2)*channels;
            out.push_back(coverage>0?snap(float(rgb[0]/coverage),float(rgb[1]/coverage),float(rgb[2]/coverage)):middle[0]);
            out.push_back((byte)std::lround(coverage/count));
            if(channels==4) {out.push_back((byte)std::lround(mask/count));out.push_back(middle[3]);}
        }
    }
    return out;
}
// Channels: palette index, coverage, then the emissive mask (or sprite
// normal x) and, on walls and flats, monitor glass height (or sprite normal y).
// mipmaps: walls and flats also get palette mip levels.
Image upload(int w,int h,const byte *pixels,int left,int top,const byte *mask,const byte *normals,const byte *glass,bool mipmaps,bool required) {
    Image image; image.pixels.assign(pixels,pixels+(size_t)w*h*2); image.width=w; image.height=h; image.left=left; image.top=top;
    for(size_t i=0;i<(size_t)w*h;++i)if(pixels[2*i+1]!=255) {image.opaque=false;break;}
    std::vector<byte> packed;
    bool wide=mask||normals||glass;
    if(wide) {
        packed.resize((size_t)w*h*4);
        for(size_t i=0;i<(size_t)w*h;++i) {
            packed[4*i]=pixels[2*i];packed[4*i+1]=pixels[2*i+1];
            packed[4*i+2]=normals?normals[2*i]:mask?mask[i]:0;
            packed[4*i+3]=normals?normals[2*i+1]:glass?glass[i]:DOOM_GLASS_NONE;
        }
    }
    if(glass)image.screens.assign(glass,glass+(size_t)w*h); // Monitor glass, for shots (shot_lights.cpp).
    if(mask) {
        int lump=W_GetNumForName((char*)"PLAYPAL");
        if(W_LumpLength(lump)<768) I_Error((char*)"Invalid emissive palette");
        const byte *palette=(const byte*)W_CacheLumpNum(lump,PU_CACHE);
        double weight=0;
        for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
            size_t i=(size_t)y*w+x;float e=mask[i]/255.0f;
            weight+=e;image.emissionU+=(x+0.5f)*e;image.emissionV+=(y+0.5f)*e;
            for(int c=0;c<3;++c) image.emissionColor[c]+=palette[pixels[2*i]*3+c]/255.0f*e;
        }
        if(weight>0) {
            image.emission.assign(mask,mask+(size_t)w*h); // Where shots break the glow (shot_lights.cpp).
            image.emissionU/=weight;image.emissionV/=weight;
            float peak=*std::max_element(image.emissionColor.begin(),image.emissionColor.end());
            for(float &c:image.emissionColor)c=std::max(0.04f,c/std::max(peak,0.001f));
            image.emissionCoverage=(float)weight/(w*h);
            image.emissionWeight=std::clamp(image.emissionCoverage*8.0f,0.25f,1.0f);
        }
    }
    int channels=wide?4:2,levels=1;
    const byte *levelData=wide?packed.data():pixels;
    std::vector<byte> chain;
    if(mipmaps) {
        std::vector<byte> mips=paletteMips(w,h,levelData,channels,levels);
        chain.assign(levelData,levelData+(size_t)w*h*channels);chain.insert(chain.end(),mips.begin(),mips.end());
        levelData=chain.data();
    }
    image.texture=gpuCreateTexture(wide?GpuFormat::RGBA8:GpuFormat::RG8,w,h,levelData,w*channels,levels);
    if(!image.texture&&required) I_Error((char*)"Could not allocate a GPU texture");
    return image;
}
// Screen glass heights, or empty when the texture has no screens; frame
// receives where each glass pixel sits on its screen (doom_screen_glass),
// and each readout texel where it sits on its readout (doom_screen_readouts;
// empty when there are neither). Switches keep their lamps still, so the
// lit state stays plain.
static std::vector<byte> screenGlass(const char *name,bool flat,int w,int h,const byte *pixels,std::vector<byte> &frame) {
    frame.clear();
    if(!Game_ScreenTexture(name,flat))return {};
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    std::vector<byte> glass((size_t)w*h);frame.assign((size_t)w*h*4,0);
    int screens=doom_screen_glass(w,h,pixels,palette,glass.data(),frame.data());
    bool switches=!strncmp(name,"SW1",3)||!strncmp(name,"SW2",3);
    int readouts=switches?0:doom_screen_readouts(w,h,pixels,palette,glass.data(),frame.data());
    if(!readouts&&!screens)frame.clear();
    if(!screens)return {};
    return glass;
}
// Uploads the screen frame beside the image the shader refracts through it.
static Image &withGlassFrame(Image &image,const std::vector<byte> &frame,int width=0,int height=0) {
    if(frame.empty())return image;
    if(!width)width=image.width;
    if(!height)height=image.height;
    image.glassFrame=gpuCreateTexture(GpuFormat::RGBA8,width,height,frame.data(),width*4);
    if(!image.glassFrame)I_Error((char*)"Could not allocate a GPU texture");
    return image;
}
// Bump relief for walls and flats (Image::relief), from the artwork's log
// luminance, so a dark texture's seams count as much as a bright one's (in
// CEIL3_5 they are a single palette step). R/G: the slope along u and v, 128
// level and 255 just under 45 degrees; B: how grainy the texels around are,
// for varied highlights. Seams and mortar get real depth: the height is
// averaged 11 texels along each axis before taking its slope across, so long
// straight bands stand out while blotches a few texels wide wash out instead
// of turning into craters. A weak per-texel Sobel adds only fine pitting.
// Repeats like the texture. tiles: finds the painted tiles of a wall or flat
// (painted_tiles.h) so each gets a crooked lie; the relief is then stored at
// 16 bits with the anchor offset in alpha (noPaintedTile: none), the other
// channels as at 8 bits.
using Tiler=std::vector<uint16_t>(*)(const std::vector<float> &,int,int);
// depth scales the broad bands (seams, streaks); smooth leaves no grain
// (glassy highlights) and halves the per-texel tilt.
static Image &withRelief(Image &image,Tiler tiles=nullptr,float depth=1,bool smooth=false) {
    int w=image.width,h=image.height;size_t count=(size_t)w*h;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    std::vector<float> height(count),across(count),down(count),broad(count),grain(count),rough(count),scratch(count);
    for(size_t i=0;i<count;++i) {
        const byte *rgb=palette+image.pixels[2*i]*3;
        height[i]=std::log((0.299f*rgb[0]+0.587f*rgb[1]+0.114f*rgb[2])/255.0f+0.03f);
    }
    auto at=[&](const std::vector<float> &v,int x,int y) {return v[(size_t)((y%h+h)%h)*w+(x%w+w)%w];};
    // Separable filter: taps along x into scratch, then along y into to.
    auto filter=[&](const std::vector<float> &from,std::vector<float> &to,const std::vector<float> &alongX,const std::vector<float> &alongY) {
        int rx=(int)alongX.size()/2,ry=(int)alongY.size()/2;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
            float sum=0;for(int k=-rx;k<=rx;++k)sum+=alongX[k+rx]*at(from,x+k,y);
            scratch[(size_t)y*w+x]=sum;
        }
        for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
            float sum=0;for(int k=-ry;k<=ry;++k)sum+=alongY[k+ry]*at(scratch,x,y+k);
            to[(size_t)y*w+x]=sum;
        }
    };
    const std::vector<float> line(11,1/11.0f),tent={0.25f,0.5f,0.25f},binomial={1/16.0f,4/16.0f,6/16.0f,4/16.0f,1/16.0f};
    filter(height,across,tent,line); // Vertical bands, for the slope along u.
    filter(height,down,line,tent);   // Horizontal bands, for the slope along v.
    filter(height,broad,binomial,binomial);
    for(size_t i=0;i<count;++i)grain[i]=std::fabs(height[i]-broad[i]);
    filter(grain,rough,binomial,binomial);
    // Faint seams: some artwork paints its seams only a few palette steps
    // off the surface (FLAT18, COMPSPAN), so they barely tilt. Where the
    // strongest bands (99th percentile) clearly stand out from the typical
    // texel, they are deepened toward seamDepth; grain and organic artwork
    // without straight seams keep their relief. Only bands well above the
    // typical one deepen, so averaged speckle inside a slab stays shallow
    // instead of turning into streaks.
    std::vector<float> bands(count);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)
        bands[(size_t)y*w+x]=std::hypot(at(across,x+1,y)-at(across,x-1,y),at(down,x,y+1)-at(down,x,y-1))*1.5f;
    std::vector<float> ranked=bands;
    std::nth_element(ranked.begin(),ranked.begin()+count/2,ranked.end());float typical=ranked[count/2];
    std::nth_element(ranked.begin(),ranked.begin()+count*99/100,ranked.end());float strongest=ranked[count*99/100];
    const float seamDepth=0.35f,deepest=3.0f,standout=4.0f;
    float gain=strongest>0&&strongest>=standout*typical?std::clamp(seamDepth/strongest,1.0f,deepest):1.0f;
    std::vector<byte> cells(count*4);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        float fx=(at(height,x+1,y-1)+2*at(height,x+1,y)+at(height,x+1,y+1)-at(height,x-1,y-1)-2*at(height,x-1,y)-at(height,x-1,y+1))*0.25f;
        float fy=(at(height,x-1,y+1)+2*at(height,x,y+1)+at(height,x+1,y+1)-at(height,x-1,y-1)-2*at(height,x,y-1)-at(height,x+1,y-1))*0.25f;
        float t=std::clamp((bands[(size_t)y*w+x]-2*typical)/(2*typical+1e-6f),0.0f,1.0f);
        float deepen=1+(gain-1)*t*t*(3-2*t);
        float fine=smooth?0.125f:0.25f;
        float sx=fine*fx+1.5f*deepen*depth*(at(across,x+1,y)-at(across,x-1,y));
        float sy=fine*fy+1.5f*deepen*depth*(at(down,x,y+1)-at(down,x,y-1));
        float soften=1/(1+std::sqrt(sx*sx+sy*sy)); // Steep edges ease toward 45 degrees.
        byte *cell=&cells[((size_t)y*w+x)*4];
        cell[0]=(byte)std::lround(128+127*sx*soften);cell[1]=(byte)std::lround(128+127*sy*soften);
        cell[2]=smooth?0:(byte)std::lround(std::clamp(rough[(size_t)y*w+x]/0.25f,0.0f,1.0f)*255);cell[3]=255;
    }
    std::vector<uint16_t> anchors=tiles?tiles(height,w,h):std::vector<uint16_t>();
    if(std::any_of(anchors.begin(),anchors.end(),[](uint16_t a){return a!=noPaintedTile;})) {
        std::vector<uint16_t> wide(count*4);
        for(size_t i=0;i<count;++i) {
            for(int c=0;c<3;++c)wide[i*4+c]=(uint16_t)(cells[i*4+c]*257);
            wide[i*4+3]=anchors[i];
        }
        image.relief=gpuCreateTexture(GpuFormat::RGBA16Uint,w,h,wide.data(),w*8);
    } else image.relief=gpuCreateTexture(GpuFormat::RGBA8,w,h,cells.data(),w*4);
    if(!image.relief)I_Error((char*)"Could not allocate a GPU texture");
    return image;
}
// Leaded stained glass (Image::leaded): its relief in place of withRelief's.
// The glowing panes are the shards, split by the dark lead between them
// (4-connected groups of glowing texels): each shard is flat glass leaning a
// little its own way, by a hash of its first texel, so a light glints off
// some shards and not their neighbors. The lead is a groove: its texels
// slope down from the panes on either side, so its edges catch the light.
// RGBA8 as withRelief's (no tiles); B (grain) 0: glass is smooth.
static Image &withLeadedRelief(Image &image) {
    int w=image.width,h=image.height;size_t count=(size_t)w*h;
    const std::vector<byte> &mask=image.emission;
    std::vector<int> shard(count,-1);std::vector<size_t> stack;
    auto pane=[&](int x,int y){x=(x%w+w)%w;y=(y%h+h)%h;return !mask.empty()&&mask[(size_t)y*w+x]>0;};
    for(size_t start=0;start<count;++start) {
        if(shard[start]>=0||mask.empty()||!mask[start])continue;
        shard[start]=(int)start;stack.assign(1,start);
        while(!stack.empty()) {
            size_t i=stack.back();stack.pop_back();int x=(int)(i%w),y=(int)(i/w);
            const int steps[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
            for(const auto &s:steps) {
                int nx=x+s[0],ny=y+s[1];if(nx<0||ny<0||nx>=w||ny>=h)continue;
                size_t j=(size_t)ny*w+nx;
                if(shard[j]<0&&mask[j]) {shard[j]=(int)start;stack.push_back(j);}
            }
        }
    }
    std::vector<byte> cells(count*4);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        size_t i=(size_t)y*w+x;float sx=0,sy=0;
        if(shard[i]>=0) {
            uint32_t hash=(uint32_t)shard[i]*2654435761u;hash^=hash>>13;hash*=0x5bd1e995u;hash^=hash>>15;
            sx=((hash&1023)/1023.0f*2-1)*0.18f;sy=(((hash>>10)&1023)/1023.0f*2-1)*0.18f;
        } else {
            // Down from the panes: the slope points away from them.
            sx=0.45f*((float)pane(x-1,y)-(float)pane(x+1,y));sy=0.45f*((float)pane(x,y-1)-(float)pane(x,y+1));
        }
        byte *cell=&cells[i*4];
        cell[0]=(byte)std::lround(128+127*std::clamp(sx,-1.0f,1.0f));cell[1]=(byte)std::lround(128+127*std::clamp(sy,-1.0f,1.0f));
        cell[2]=0;cell[3]=255;
    }
    image.relief=gpuCreateTexture(GpuFormat::RGBA8,w,h,cells.data(),w*4);
    if(!image.relief)I_Error((char*)"Could not allocate a GPU texture");
    return image;
}
using doom_wall_immersion::Effect;
using doom_wall_immersion::Rect;
struct ImmersivePatch {
    const doom_wall_immersion::Artwork *art;
    Rect placement;
    int part;
};

static bool matchesPatch(int lump,uint32_t expected) {
    if(lump<0)return false;
    const int size=W_LumpLength(lump);
    if(size<8||size>65536)return false;
    const auto *data=static_cast<const byte*>(W_CacheLumpNum(lump,PU_CACHE));
    uint32_t fingerprint=2166136261u;
    for(int i=0;i<size;++i)fingerprint=(fingerprint^data[i])*16777619u;
    return fingerprint==expected;
}

static std::vector<ImmersivePatch> immersivePatches(int texture) {
    std::vector<ImmersivePatch> result;
    for(int part=0;;++part) {
        char name[9];Rect placement;
        const int lump=R_TexturePatchPlacement(texture,part,name,placement.data());
        if(lump<0)break;
        const auto *art=doom_wall_immersion::findArtwork(name);
        if(!art||placement[2]!=art->width||placement[3]!=art->height)continue;
        if(matchesPatch(lump,art->fingerprint))result.push_back({art,placement,part});
    }
    return result;
}

static Rect clippedArtwork(const ImmersivePatch &patch,Rect region,int w,int h) {
    return {std::clamp(region[0]+patch.placement[0],0,w),std::clamp(region[1]+patch.placement[1],0,h),
            std::clamp(region[2]+patch.placement[0],0,w),std::clamp(region[3]+patch.placement[1],0,h)};
}

std::vector<byte> indexedPatchPixels(const byte *data,int size,int w,int h) {
    const auto *patch=reinterpret_cast<const patch_t*>(data);
    std::vector<byte> pixels((size_t)w*h*2);
    for(int x=0;x<w;++x) {
        size_t pos=(uint32_t)LONG(patch->columnofs[x]); int previous=-1;
        while(pos<(size_t)size && data[pos]!=255) {
            if(pos+4>(size_t)size||pos+4+data[pos+1]>(size_t)size) I_Error((char*)"Invalid indexed patch column");
            int top=data[pos]; if(top<=previous) top+=previous; previous=top;
            for(int y=0;y<data[pos+1];++y) if(top+y>=0&&top+y<h) {
                size_t pixel=((size_t)(top+y)*w+x)*2;
                pixels[pixel]=data[pos+3+y]; pixels[pixel+1]=255;
            }
            pos+=data[pos+1]+4;
        }
    }
    return pixels;
}

static bool paintedRedSkullEye(int row,int eyeTop,byte index) {
    return row>=eyeTop&&row<eyeTop+3&&index>=176&&index<=190;
}

// The pressed variants keep their painted red sockets on the dormant face.
// Only texels still owned by this patch can change in the composite.
static void preservePressedSkullFaces(const std::vector<ImmersivePatch> &patches,
        const std::vector<short> &owners,int w,int h,std::vector<byte> &pixels) {
    for(const auto &patch:patches) {
        const auto &art=*patch.art;
        if(art.effect!=Effect::FixedSkullSwitch)continue;
        const bool wide=std::strcmp(art.name,"SW2_8")==0;
        const int dormant=W_CheckNumForName((char*)(wide?"SW2_7":"SW2_1"));
        if(!matchesPatch(dormant,wide?0x60c9cdfcu:0x8957fd8au))continue;
        const auto *data=static_cast<const byte*>(W_CacheLumpNum(dormant,PU_CACHE));
        const auto face=indexedPatchPixels(data,W_LumpLength(dormant),art.width,art.height);
        const Rect bounds=clippedArtwork(patch,{0,0,art.width,art.height},w,h);
        const int eyeTop=wide?22:16;
        for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
            const size_t i=(size_t)y*w+x;
            if(owners[i]!=patch.part)continue;
            const int localY=y-patch.placement[1],localX=x-patch.placement[0];
            const size_t j=(size_t)localY*art.width+localX;
            const byte index=pixels[2*i];
            if(!paintedRedSkullEye(localY,eyeTop,index)&&face[2*j+1])pixels[2*i]=face[2*j];
        }
    }
}

struct PatchEmission {
    uint64_t led=0,diffuse=0,skullEyes=0,signal=0,painted=0;
    uint64_t signalEmitter=0; // Only fingerprint-validated SignalLED artwork casts light.
};

static PatchEmission correctPatchEmission(const std::vector<ImmersivePatch> &patches,
        const std::vector<short> &owners,int w,int h,const byte *pixels,const byte *palette,std::vector<byte> &mask) {
    PatchEmission emission;
    for(const auto &patch:patches) {
        const auto &art=*patch.art;
        if(art.effect==Effect::FixedSkullSwitch&&std::strcmp(art.name,"SW2_2")==0) {
            const Rect bounds=clippedArtwork(patch,{0,16,art.width,19},w,h);
            for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
                const size_t i=(size_t)y*w+x;
                if(owners[i]!=patch.part||!paintedRedSkullEye(y-patch.placement[1],16,pixels[2*i]))continue;
                mask[i]=255;
                emission.skullEyes+=mask[i];
            }
            continue;
        }
        const bool signal=art.effect==Effect::SignalLED;
        const bool painted=art.effect==Effect::PaintedLights;
        if(!painted&&!signal&&art.effect!=Effect::RedLED&&art.effect!=Effect::GreenLED&&art.effect!=Effect::Fluorescent)continue;
        const Rect body=clippedArtwork(patch,{0,0,art.width,art.height},w,h);
        for(int y=body[1];y<body[3];++y)for(int x=body[0];x<body[2];++x) {
            const size_t i=(size_t)y*w+x;
            if(owners[i]==patch.part)mask[i]=0;
        }
        if(painted) {
            for(const auto &light:art.lights) {
                const Rect bounds=clippedArtwork(patch,light.bounds,w,h);
                const int range=std::max(1,light.last-light.first);
                for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
                    const size_t i=(size_t)y*w+x;
                    const byte index=pixels[2*i];
                    if(owners[i]!=patch.part||!pixels[2*i+1]||index<light.first||index>light.last)continue;
                    mask[i]=light.peak-(light.peak-light.edge)*(index-light.first)/range;
                    (light.blink?emission.signal:emission.painted)+=mask[i];
                }
            }
            continue;
        }
        for(const Rect &region:art.regions) {
            const Rect bounds=clippedArtwork(patch,region,w,h);
            for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
                const size_t i=(size_t)y*w+x;
                if(owners[i]!=patch.part||!pixels[i*2+1])continue;
                const byte *rgb=palette+pixels[i*2]*3;
                const int r=rgb[0],g=rgb[1],b=rgb[2];
                if(art.effect==Effect::Fluorescent) {
                    if(r>=110&&g>=90&&r>=g&&r-g<=85&&b<g*.85f) {
                        mask[i]=(byte)std::clamp(72+(r+g-200)*3/4,72,144);
                        emission.diffuse+=mask[i];
                    }
                } else if(signal) {
                    if(r>g*2&&r>b*2) {
                        mask[i]=255;
                        emission.signal+=mask[i];
                        emission.signalEmitter+=mask[i];
                    }
                } else if(art.effect==Effect::RedLED?(r>g*2&&r>b*2):(g>r*1.4f&&g>b*1.2f)) {
                    // Match the stock door panel's saturation and brightness curve.
                    mask[i]=doom_emissive_pixel(DOOM_EMISSIVE_PANEL,rgb,pixels[i*2+1]);
                    emission.led+=mask[i];
                }
            }
        }
    }
    return emission;
}

// Independent CPU emitters. The original Image mask, GPU texture and
// shader ABI stay untouched; this sidecar is keyed by the composed wall ID.
static std::unordered_map<int,doom_material_light::ArtworkEmission> artworkEmission;
static size_t artworkBytes=0;
static size_t lensWallBytes=0;
static constexpr size_t maxLensWallBytes=2u*1024u*1024u;
static uint64_t artworkSerial=0;
const doom_material_light::ArtworkEmission *wallArtworkEmission(int texture) {
    const auto found=artworkEmission.find(texture);
    return found==artworkEmission.end()?nullptr:&found->second;
}

static void buildArtworkEmission(int texture,const char *name,Image &image,
        const std::vector<ImmersivePatch> &patches,const std::vector<short> &owners,
        const std::vector<byte> &mask,const byte *pixels,float legacyWeight) {
    using namespace doom_material_light;
    using doom_wall_immersion::LightCast;
    const bool adaptiveDoor=image.adaptiveEmission==DOOM_ADAPTIVE_DOOR;
    if(image.explicitEmissionHash||image.switchIndicator||
        !strncmp(name,"DOORBLU",7)||!strncmp(name,"DOORRED",7)||!strncmp(name,"DOORYEL",7)||
        strstr(name,"OFF")||(!adaptiveDoor&&(patches.empty()||owners.size()!=mask.size()))||mask.size()>1024*1024)return;
    const int rule=Game_GlowKind(name,false);
    if(rule==DOOM_EMISSIVE_GLASS||rule==DOOM_EMISSIVE_LAVA||rule==DOOM_EMISSIVE_MAGMA||rule==DOOM_EMISSIVE_SLIME)return;
    auto paintedKind=[](const doom_wall_immersion::PaintedLight &light) {
        // Only explicitly opted-in blinking regions may use a pulsed profile.
        if(light.blink!=(light.cast==LightCast::ConsolePulse))return Kind::None;
        switch(light.cast) {
        case LightCast::Step: return Kind::ArtworkStep;
        case LightCast::Accent: return Kind::ArtworkAccent;
        case LightCast::ConsoleDot: return Kind::ConsoleDot;
        case LightCast::ConsolePulse: return Kind::ConsolePulse;
        case LightCast::GreenPixel: return Kind::GreenPixel;
        case LightCast::ExitDoor: return Kind::ExitDoor;
        case LightCast::Bookshelf: return Kind::Bookshelf;
        case LightCast::SecurityStrip: return Kind::SecurityStrip;
        case LightCast::MiniIndicator: return Kind::MiniIndicator;
        case LightCast::ScreenText: return Kind::ScreenText;
        default: return Kind::None;
        }
    };
    bool candidate=adaptiveDoor;
    for(const auto &p:patches) {
        const auto &a=*p.art;
        candidate|=a.effect==Effect::SignalLED||a.effect==Effect::RedLED||a.effect==Effect::GreenLED||a.effect==Effect::Fluorescent;
        if(a.effect==Effect::PaintedLights)for(const auto &l:a.lights)candidate|=paintedKind(l)!=Kind::None;
    }
    if(!candidate)return;
    const int w=image.width,h=image.height;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    std::vector<byte> remaining=mask;
    ArtworkEmission data;
    size_t texels=0;
    bool overflow=false;
    auto add=[&](Rect bounds,Kind kind,int part,float legacy=0.f,const std::vector<size_t> *component=nullptr) {
        if(overflow||bounds[2]<=bounds[0]||bounds[3]<=bounds[1])return;
        ArtworkRegion r;r.kind=kind;r.bounds=bounds;
        double rgb[3]={};
        auto accumulateTexel=[&](size_t i) {
            if(overflow||!remaining[i]||(part>=0&&owners[i]!=part))return;
            if(++texels>maxArtworkTexels){overflow=true;return;}
            const int x=int(i%w),y=int(i/w);
            const auto value=remaining[i];remaining[i]=0;
            r.texels.push_back({uint16_t(x),uint16_t(y),value});
            r.full.add({double(value),(x+.5)*value,(y+.5)*value});
            for(int c=0;c<3;++c)rgb[c]+=palette[pixels[2*i]*3+c]*double(value);
        };
        if(component)for(size_t i:*component)accumulateTexel(i);
        else for(int y=bounds[1];y<bounds[3]&&!overflow;++y)for(int x=bounds[0];x<bounds[2];++x)
            accumulateTexel(size_t(y)*w+x);
        if(overflow)return;
        if(r.full.weight<=0)return;
        if(data.regions.size()>=maxArtworkRegions){overflow=true;return;}
        const double peak=std::max({rgb[0],rgb[1],rgb[2],1.0});
        for(int c=0;c<3;++c)r.color[c]=std::max(.04f,float(rgb[c]/peak));
        r.weight=legacy>0?legacy:regionWeight(kind,r.full.weight,w,h);
        data.regions.push_back(std::move(r));
    };
    if(adaptiveDoor) {
        // Keep both white lamps and both coloured strip banks independent.
        // Use the existing compact, live artwork indicator profiles so
        // lights follow moving doors and never average white and key colours.
        add({16,35,30,37},Kind::MiniIndicator,-1);
        add({98,35,112,37},Kind::MiniIndicator,-1);
        add({0,77,64,96},Kind::ArtworkIndicator,-1);
        add({64,77,128,96},Kind::ArtworkIndicator,-1);
    }
    auto addStrip=[&](Rect bounds,Kind kind,int part) {
        // A long horizontal strip uses two or three independently positioned
        // samples. Short strips keep one. No synthetic light across gaps.
        const int pieces=std::clamp((bounds[2]-bounds[0]+23)/24,1,3);
        for(int j=0;j<pieces;++j) {
            Rect piece=bounds;
            piece[0]=bounds[0]+(bounds[2]-bounds[0])*j/pieces;
            piece[2]=bounds[0]+(bounds[2]-bounds[0])*(j+1)/pieces;
            add(piece,kind,part);
        }
    };
    // Pixel clusters, not the entire bounding strip, are the light source.
    // Work only inside the validated region and its still-owned mask texels.
    auto addComponents=[&](Rect bounds,Kind kind,int part) {
        const int bw=bounds[2]-bounds[0],bh=bounds[3]-bounds[1];
        if(bw<=0||bh<=0)return;
        std::vector<uint8_t> seen(size_t(bw)*bh);
        std::vector<size_t> component;
        auto push=[&](int x,int y) {
            if(x<bounds[0]||x>=bounds[2]||y<bounds[1]||y>=bounds[3])return;
            const size_t local=size_t(y-bounds[1])*bw+x-bounds[0],i=size_t(y)*w+x;
            if(seen[local]||!remaining[i]||owners[i]!=part)return;
            seen[local]=1;component.push_back(i);
        };
        for(int y=bounds[1];y<bounds[3]&&!overflow;++y)for(int x=bounds[0];x<bounds[2]&&!overflow;++x) {
            component.clear();push(x,y);
            if(component.empty())continue;
            Rect tight={x,y,x+1,y+1};
            for(size_t n=0;n<component.size();++n) {
                const int cx=int(component[n]%w),cy=int(component[n]/w);
                tight={std::min(tight[0],cx),std::min(tight[1],cy),std::max(tight[2],cx+1),std::max(tight[3],cy+1)};
                push(cx-1,cy);push(cx+1,cy);push(cx,cy-1);push(cx,cy+1);
            }
            add(tight,kind,part,0.f,&component);
        }
    };
    for(const auto &patch:patches) {
        const auto &a=*patch.art;
        if(a.effect==Effect::SignalLED||a.effect==Effect::RedLED||a.effect==Effect::GreenLED||a.effect==Effect::Fluorescent) {
            for(const auto &rect:a.regions) {
                const Rect bounds=clippedArtwork(patch,rect,w,h);
                if(a.effect==Effect::Fluorescent) {
                    const Kind kind=rect[1]>=a.height/2?Kind::ArtworkLowerDiffuser:Kind::ArtworkDiffuser;
                    addStrip(bounds,kind,patch.part);
                } else add(bounds,a.effect==Effect::SignalLED?Kind::Signal:Kind::ArtworkIndicator,patch.part);
            }
        } else if(a.effect==Effect::PaintedLights) {
            // Group display text by the upper/lower artwork panel. Use only
            // texels in the validated text rectangles, not the intervening art.
            std::array<std::vector<size_t>,2> screenPixels;
            std::array<Rect,2> screenBounds={{{w,h,0,0},{w,h,0,0}}};
            for(const auto &light:a.lights) {
                const Kind kind=paintedKind(light);
                if(kind==Kind::None)continue;
                const Rect bounds=clippedArtwork(patch,light.bounds,w,h);
                if(kind==Kind::ScreenText) {
                    const int panel=light.bounds[1]>=a.height/2?1:0;
                    auto &b=screenBounds[panel];
                    for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
                        const size_t i=size_t(y)*w+x;
                        if(!remaining[i]||owners[i]!=patch.part)continue;
                        const byte index=pixels[2*i];if(index<light.first||index>light.last)continue;
                        screenPixels[panel].push_back(i);
                        b={std::min(b[0],x),std::min(b[1],y),std::max(b[2],x+1),std::max(b[3],y+1)};
                    }
                } else if(kind==Kind::GreenPixel||kind==Kind::ConsolePulse)addComponents(bounds,kind,patch.part);
                else if(artworkProfile(kind).shape==EmitterShape::Strip)addStrip(bounds,kind,patch.part);
                else add(bounds,kind,patch.part);
            }
            for(int panel=0;panel<2;++panel)
                if(!screenPixels[panel].empty())add(screenBounds[panel],Kind::ScreenText,patch.part,0.f,&screenPixels[panel]);
        }
    }
    if(overflow||data.regions.empty())return;
    // Preserve the successful v1.2 path for a single signal-only region.
    if(image.lightMaterial==Kind::Signal&&data.regions.size()==1&&data.regions.front().kind==Kind::Signal)return;
    // Corrected patches had their entire owned mask cleared before the
    // validated details were painted. Unpromoted details remain surface-only.
    for(const auto &patch:patches) {
        const auto &a=*patch.art;
        if(a.effect==Effect::RedLED||a.effect==Effect::GreenLED||a.effect==Effect::SignalLED||a.effect==Effect::Fluorescent||a.effect==Effect::PaintedLights) {
            const auto bounds=clippedArtwork(patch,{0,0,a.width,a.height},w,h);
            for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
                const size_t i=size_t(y)*w+x;if(owners[i]==patch.part)remaining[i]=0;
            }
        } else if(a.effect==Effect::FixedSkullSwitch&&!strcmp(a.name,"SW2_2")) {
            const auto bounds=clippedArtwork(patch,{0,16,a.width,19},w,h);
            for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
                const size_t i=size_t(y)*w+x;
                if(owners[i]==patch.part&&paintedRedSkullEye(y-patch.placement[1],16,pixels[2*i]))remaining[i]=0;
            }
        }
    }
    // Preserve the ordinary contribution separately; never average it into
    // the color or position of an independently classified LED/strip.
    const double residual=std::accumulate(remaining.begin(),remaining.end(),0.0);
    if(residual>0&&legacyWeight>0) {
        const auto kind=classify(rule,false,false,false,false,false,legacyWeight);
        const double total=std::accumulate(mask.begin(),mask.end(),0.0);
        if(total>0)add({0,0,w,h},kind,-1,legacyWeight*float(residual/total));
    }
    if(overflow)return; // Whole texture falls back, never partial/double emission.
    size_t bytes=data.regions.capacity()*sizeof(ArtworkRegion);
    for(const auto &r:data.regions)bytes+=r.texels.capacity()*sizeof(RegionTexel);
    if(bytes>maxArtworkBytes-artworkBytes)return;
    data.serial=++artworkSerial;
    const auto added=artworkEmission.emplace(texture,std::move(data));
    if(!added.second)return;
    artworkBytes+=bytes;
    // Existing lamp discovery, damage and crowding use the Image summary.
    // It must remain nonzero, but the wall light collector uses only regions.
    for(const auto &r:added.first->second.regions)image.emissionWeight=std::max(image.emissionWeight,r.weight);
    if(M_CheckParm((char*)"-signalsourceaudit")) {
        fprintf(stderr,"Artwork material %s: regions=%zu\n",name,added.first->second.regions.size());
        for(const auto &r:added.first->second.regions) {
            const auto p=r.full.center();
            fprintf(stderr,"  region kind=%u uv=(%.2f,%.2f) weight=%.4f rgb=(%.2f,%.2f,%.2f)\n",unsigned(r.kind),p.x,p.y,r.weight,r.color[0],r.color[1],r.color[2]);
        }
    }
}

// The crawl envelopes are small. Find the largest fully visible rectangle
// within each one so a partially overpainted body can still host crawlers.
static Rect visibleCrawlerBounds(Rect bounds,int part,int width,const std::vector<short> &owners) {
    Rect best={};
    int bestArea=0;
    for(int left=bounds[0];left+8<=bounds[2];++left) {
        for(int top=bounds[1];top+10<=bounds[3];++top) {
            int right=bounds[2];
            for(int y=top;y<bounds[3];++y) {
                int x=left;
                while(x<right&&owners[(size_t)y*width+x]==part)++x;
                right=x;
                if(right-left<8)break;
                const int height=y+1-top,area=(right-left)*height;
                if(height>=10&&area>bestArea) {best={left,top,right,y+1};bestArea=area;}
            }
        }
    }
    return best;
}

static void removeOpticalEye(Image &image,size_t i) {
    if(image.emission.empty()||!image.emission[i])return;
    if(!image.opticalWallFiltered) {
        image.opticalWallMask=image.emission;
        image.opticalWallFiltered=true;
    }
    image.opticalWallMask[i]=0;
}

static void setWallImmersion(Image &image,const std::vector<ImmersivePatch> &patches,
        const std::vector<short> &owners,std::vector<byte> &frame,int &frameWidth,int &frameHeight) {
    const int w=image.width,h=image.height;
    std::vector<byte> eyes;
    for(const auto &patch:patches) {
        const auto &art=*patch.art;
        if(art.chainedBaron&&(image.livingProfile!=LS_PINNED_BODY||image.livingVariant!=LS_BARON_VARIANT))continue;
        if(art.effect==Effect::BleedingBody||art.effect==Effect::CorpseAmbience||art.effect==Effect::SkullEyes) {
            for(const Rect &region:art.regions) {
                Rect bounds=clippedArtwork(patch,region,w,h);
                if(bounds[0]>=bounds[2]||bounds[1]>=bounds[3])continue;
                if(art.effect==Effect::SkullEyes) {
                    const size_t i=(size_t)bounds[1]*w+bounds[0];
                    if(owners[i]!=patch.part)continue;
                    if(eyes.empty())eyes.resize((size_t)w*h*4);
                    eyes[i*4]=255;
                } else {
                    const bool blood=art.effect==Effect::BleedingBody;
                    if(blood) {
                        if(owners[(size_t)bounds[1]*w+bounds[0]]!=patch.part)continue;
                    } else {
                        bounds=visibleCrawlerBounds(bounds,patch.part,w,owners);
                        if(bounds[2]<=bounds[0])continue;
                    }
                    image.wallAmbience.push_back({bounds,blood,art.bloodTint,art.chainedBaron});
                }
            }
        } else if(art.effect==Effect::ReactiveEyes) {
            const auto &pair=art.eyes;
            const float mx=(pair.lx+pair.rx)*.5f,my=(pair.ly+pair.ry)*.5f;
            for(int side=0;side<2;++side) {
                const float cx=side?pair.rx:pair.lx,cy=side?pair.ry:pair.ly;
                const Rect bounds=clippedArtwork(patch,
                    {(int)cx-5,(int)cy-5,(int)cx+6,(int)cy+6},w,h);
                for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
                    const size_t i=(size_t)y*w+x;
                    if(owners[i]!=patch.part)continue;
                    const float u=float(x-patch.placement[0]),v=float(y-patch.placement[1]);
                    const float dx=(u-cx)/pair.width;
                    const float dy=(v-cy-(u-cx)*pair.tilt*(side?-1.f:1.f))/pair.height;
                    if(dx*dx+dy*dy>=1.f)continue;
                    if(eyes.empty())eyes.resize((size_t)w*h*4);
                    // RG is the tilted socket ellipse; BA is the offset to the
                    // shared face center (half-texel units, signed about 128).
                    eyes[i*4]=(byte)std::lround(128.f+dx*120.f);
                    eyes[i*4+1]=(byte)std::lround(128.f+dy*120.f);
                    eyes[i*4+2]=(byte)std::lround(128.f+(u-mx)*2.f);
                    eyes[i*4+3]=(byte)std::lround(128.f+(v-my)*2.f);
                }
            }
        }
    }
    if(eyes.empty())return;
    for(size_t i=0;i<eyes.size()/4;++i)
        if(eyes[4*i]||eyes[4*i+1])removeOpticalEye(image,i);
    // The existing frame sampler can hold both data planes. Real CRT data
    // stays at the original coordinates, with eye data next to or below it.
    if(frame.empty()) {
        frame=std::move(eyes);
    } else if(h<=4096) {
        frame.insert(frame.end(),eyes.begin(),eyes.end());
        frameHeight=h*2;
    } else if(w<=4096) {
        std::vector<byte> combined(frame.size()*2);
        const size_t row=(size_t)w*4;
        for(int y=0;y<h;++y) {
            memcpy(combined.data()+2*y*row,frame.data()+y*row,row);
            memcpy(combined.data()+(2*y+1)*row,eyes.data()+y*row,row);
        }
        frame.swap(combined);
        frameWidth=w*2;
    } else {
        return; // A full-size frame already occupies the texture limit.
    }
    image.wallEyes=true;
}

// Masks live beside graphics.cfg, or in the directory selected by -emissive.
static std::vector<byte> emissionMask(const char *name,bool flat,int w,int h,const byte *pixels,uint64_t &explicitHash,
        doom_adaptive_kind &adaptive, const std::vector<ImmersivePatch> *patches=nullptr,const std::vector<short> *owners=nullptr,
        PatchEmission *emission=nullptr) {
    std::vector<byte> mask(doom_material_light::maskSize(w,h),0);
    int paletteLump=W_GetNumForName((char*)"PLAYPAL");
    if(W_LumpLength(paletteLump)<768) I_Error((char*)"Invalid emissive palette");
    const byte *palette=(const byte*)W_CacheLumpNum(paletteLump,PU_CACHE);
    int kind=Game_GlowKind(name,flat);
    for(size_t i=0;i<mask.size();++i)
        mask[i]=doom_emissive_pixel(kind,palette+pixels[2*i]*3,pixels[2*i+1]);
    const bool off=strstr(name,"OFF")!=nullptr;
    if(!off&&!flat && doom_switch_texture(name)) {
        char companion[9];strcpy(companion,name);
        companion[2]=name[2]=='1'?'2':'1';
        int other=R_CheckTextureNumForName(companion),ow=0,oh=0;
        if(other>=0)R_TextureDimensions(other,&ow,&oh);
        if(ow==w && oh==h) {
            std::vector<byte> paired((size_t)w*h*2);
            R_CopyIndexedTexture(other,paired.data());
            for(size_t i=0;i<mask.size();++i)
                mask[i]=pixels[2*i+1]&&paired[2*i+1]?
                    doom_switch_pixel(palette+pixels[2*i]*3,palette+paired[2*i]*3):0;
        }
    }
    if(!off&&patches) *emission=correctPatchEmission(*patches,*owners,w,h,pixels,palette,mask);
    std::string root=graphicsConfig;
    size_t slash=root.find_last_of("/\\");
    root=slash==std::string::npos?"Emissive":root.substr(0,slash+1)+"Emissive";
    int option=M_CheckParm((char*)"-emissive");
    if(option && option+1<myargc) root=myargv[option+1];
    while(root.size()>1&&(root.back()=='/'||root.back()=='\\'))root.pop_back();
    std::string file=root+(flat?"/flats/":"/walls/")+name+".png";
    if(FILE *probe=fopen(file.c_str(),"rb")) {
        fclose(probe);
        std::vector<float> values;
        if(!platformReadMask(file.c_str(),w,h,values)||values.size()!=mask.size()) {
            fprintf(stderr,"Emissive mask must be %dx%d: %s\n",w,h,file.c_str());
        } else {
            for(size_t i=0;i<mask.size();++i)
                mask[i]=doom_material_light::explicitTexel(values[i],pixels[i*2+1]);
            explicitHash=doom_material_light::explicitMaskIdentity(mask.data(),mask.size(),w,h);
            if(emission)*emission={};
            fprintf(stderr,"Loaded emissive mask: %s\n",file.c_str());
        }
    }
    // Run only after all established rules and explicit masks (including a
    // valid black mask) have had their chance. Preserve validated patch art,
    // switches and known liquid/ice flats, even when they contain no emission.
    if(adaptiveEmissiveActive && kind==DOOM_EMISSIVE_NONE && !explicitHash && !off &&
       (!patches||patches->empty()) && (!flat||(!Game_IceFlat(name)&&Game_LiquidFlat(name)==GAME_LIQUID_NONE))) {
        adaptive=doom_adaptive_uac::mask(name,flat,w,h,pixels,mask.data());
        const auto candidate=adaptive==DOOM_ADAPTIVE_NONE?doom_adaptive_emissive_kind(name):DOOM_ADAPTIVE_NONE;
        if(candidate!=DOOM_ADAPTIVE_NONE) {
            const int rule=doom_adaptive_pixel_rule(candidate);
            for(size_t i=0;i<mask.size();++i)
                mask[i]=doom_emissive_pixel(rule,palette+pixels[2*i]*3,pixels[2*i+1]);
            if(std::any_of(mask.begin(),mask.end(),[](byte p){return p!=0;}))adaptive=candidate;
        }
    }
    return mask;
}
// Sprite lumps a living monster shows in its ordinary (not fullbright)
// frames: those its spawn, chase, pain and attack states lead through, read
// from the state table so DEHACKED monsters count. Death frames never get eyes.
static bool livingMonsterLump(int lump) {
    static std::vector<char> living;
    if(living.empty()) {
        living.assign(numlumps,0);
        for(const mobjinfo_t &info:mobjinfo) {
            if(!(info.flags&MF_COUNTKILL))continue;
            for(int start:{info.spawnstate,info.seestate,info.painstate,info.meleestate,info.missilestate})
                for(int s=start,steps=0;s>0&&s<NUMSTATES&&steps<64;s=states[s].nextstate,++steps) {
                    const state_t &state=states[s];int frame=state.frame&FF_FRAMEMASK;
                    if((state.frame&FF_FULLBRIGHT)||state.sprite<0||state.sprite>=numsprites||frame>=sprites[state.sprite].numframes)continue;
                    for(short rotation:sprites[state.sprite].spriteframes[frame].lump)
                        if(rotation>=0&&firstspritelump+rotation<numlumps)living[firstspritelump+rotation]=1;
                }
        }
    }
    return lump>=0&&lump<(int)living.size()&&living[lump];
}
// The general 0.25 emission-weight floor supports small real fixtures,
// but is too strong for tiny switch LEDs and key-door strips. Restrict
// those emitters using their actual glowing texel coverage. Their pixel
// emission remains unchanged in the shader; only cast-light power drops.
// Existing low-coverage computer-panel handling is preserved. Stained
// glass glows softly as a window, not a strong colored point light.
static Image &speckledPanel(Image &image,const char *name,bool flat) {
    int kind=Game_GlowKind(name,flat);
    if(image.emissionCoverage>0&&image.emissionCoverage<0.006f&&kind==DOOM_EMISSIVE_PANEL)
        image.emissionWeight=image.emissionCoverage*8.0f;
    if(!flat&&image.emissionCoverage>0) {
        if(doom_switch_texture(name))
            image.emissionWeight=std::min(image.emissionWeight,image.emissionCoverage*12.0f);
        else if(!strncmp(name,"DOORBLU",7)||!strncmp(name,"DOORRED",7)||!strncmp(name,"DOORYEL",7))
            image.emissionWeight=std::min(image.emissionWeight,
                std::clamp(image.emissionCoverage*5.0f,.03f,.45f));
    }
    if(kind==DOOM_EMISSIVE_GLASS) {image.emissionWeight*=0.2f;image.leaded=!image.emission.empty();}
    if(kind==DOOM_EMISSIVE_DIFFUSE)image.emissionWeight*=0.5f;   // diffuser panels: a dim, broad light
    return image;
}

static void classifyEmission(Image &image,const char *name,bool flat,uint64_t explicitHash,
                             PatchEmission corrected={}) {
    const bool keyLight=!flat&&(!strncmp(name,"DOORBLU",7)||!strncmp(name,"DOORRED",7)||!strncmp(name,"DOORYEL",7));
    image.explicitEmissionHash=explicitHash;
    const int rule=image.adaptiveEmission==DOOM_ADAPTIVE_NONE?Game_GlowKind(name,flat):
        doom_adaptive_pixel_rule(image.adaptiveEmission);
    image.lightMaterial=doom_material_light::classify(rule,flat,image.switchIndicator||keyLight,
        explicitHash!=0,corrected.led>0,corrected.diffuse>0,image.emissionWeight);
}

static float tunedEmissionScale(const char *name) {
    // The stock wall textures use these named wall patches.
    if(!strcmp(name,"FIREBLU1")||!strcmp(name,"FIREBLU2")||
       !strcmp(name,"W65B_1")||!strcmp(name,"W65B_2"))return .80f;
    if(!strcmp(name,"ROCKRED1")||!strcmp(name,"ROCKRED2")||!strcmp(name,"ROCKRED3")||
       !strcmp(name,"WALL64_2")||!strcmp(name,"W64B_1")||!strcmp(name,"W64B_2")||
       !strcmp(name,"RROCK05")||!strcmp(name,"RROCK01")||!strncmp(name,"NUKAGE",6))return .85f;
    return 1.f;
}

static void classifyRecessedDownlight(Image &image,const char *name) {
    if(strcmp(name,"TLITE6_5")||image.emission.empty())return;
    image.recessedDownlight=true;
    image.emissionScale=.76f;
    // The stock tile has one recessed lamp in each quadrant. Keep the
    // emissive mask authoritative for each bulb's center and output.
    for(int y=0;y<image.height;++y)for(int x=0;x<image.width;++x) {
        auto &bulb=image.downlightBulbs[(y>=image.height/2)*2+(x>=image.width/2)];
        const float weight=image.emission[size_t(y)*image.width+x]/255.f;
        bulb[0]+=(x+.5f)*weight;
        bulb[1]+=(y+.5f)*weight;
        bulb[2]+=weight;
    }
    for(auto &bulb:image.downlightBulbs)if(bulb[2]>0.f) {
        bulb[0]/=bulb[2];
        bulb[1]/=bulb[2];
        bulb[2]=std::min(1.f,bulb[2]/160.f);
    }
}
// Classify once when a wall or flat is loaded. WAD names are eight bytes,
// NUL padded, and compared without ASCII case distinctions.
struct LivingMaterial { unsigned profile=LS_NONE,variant=0; };
static LivingMaterial livingSurfaceProfile(const char *name) {
    static constexpr struct { const char *name; LivingMaterial material; } profiles[]={
        {"HELL5_1",{LS_HELL_FLESH}}, {"HELL5_2",{LS_HELL_FLESH}},
        {"SPINE3_1",{LS_SPINE_WALL}}, {"SPINE3_2",{LS_SPINE_WALL}}, {"SPINE4_1",{LS_SPINE_WALL}},
        {"BODIES",{LS_BODY_MASS}}, {"SFLR6_4",{LS_TENTACLE_MEAT}},
        {"W98_1",{LS_DRY_SKIN}}, {"W98_2",{LS_DRY_SKIN}}, {"W99_1",{LS_DRY_SKIN}}, {"W99_2",{LS_DRY_SKIN}},
        {"W100_1",{LS_DRY_SKIN}}, {"W100_2",{LS_DRY_SKIN}}, {"W101_1",{LS_DRY_SKIN}}, {"W101_2",{LS_DRY_SKIN}},
        {"W103_1",{LS_DRY_SKIN}}, {"W103_2",{LS_DRY_SKIN}},
        {"W102_1",{LS_DRY_SKIN,1}}, {"W102_2",{LS_DRY_SKIN,1}},
        {"WALL25_1",{LS_TORTURED_FACES}},
        {"W108_1",{LS_PINNED_BODY,LS_BARON_VARIANT}},
        {"MWALL4_1",{LS_MARBLE_FACES}}, {"MWALL4_2",{LS_MARBLE_FACES,1}}, {"MWALL5_1",{LS_MARBLE_FACES,2}},
        {"GATE1",{LS_TELEPORT}}, {"GATE2",{LS_TELEPORT}}, {"GATE3",{LS_TELEPORT}}, {"GATE4",{LS_TELEPORT,1}},
        {"RP2_1",{LS_BLOOD_FLOW}}, {"RP2_2",{LS_BLOOD_FLOW}}, {"RP2_3",{LS_BLOOD_FLOW}}, {"RP2_4",{LS_BLOOD_FLOW}},
        {"WALL58_1",{LS_BLOOD_FLOW,1}}, {"WALL58_2",{LS_BLOOD_FLOW,1}}, {"WALL58_3",{LS_BLOOD_FLOW,1}},
        {"SW2_5",{LS_EYE_SWITCH}}, {"SW2_6",{LS_EYE_SWITCH,1}},
        {"SW2_7",{LS_SKULL_SWITCH}}, {"SW2_8",{LS_SKULL_SWITCH,1}},
        {"SW2_1",{LS_SKULL_SWITCH,2}}, {"SW2_2",{LS_SKULL_SWITCH,3}},
        {"SW2_4",{LS_SKULL_SWITCH,4}},
        {"SNAK7_1",{LS_INTESTINES}}, {"SNAK8_1",{LS_INTESTINES,1}},
        {"W65B_1",{LS_FIRE,1}}, {"W65B_2",{LS_FIRE,1}},
        {"W73A_1",{LS_FIRE}}, {"W73A_2",{LS_FIRE}}, {"W73B_1",{LS_FIRE}}, {"W73B_2",{LS_FIRE}},
        {"W74A_1",{LS_FIRE}}, {"W74A_2",{LS_FIRE}}, {"W74B_1",{LS_FIRE}},
        {"WALL22_1",{LS_FIRE}}, {"WALL22_2",{LS_FIRE}}, {"WALL23_1",{LS_FIRE}}, {"WALL23_2",{LS_FIRE}},
        {"RSKY1",{LS_SKY,1}}, {"RSKY2",{LS_SKY,2}}, {"RSKY3",{LS_SKY,3}}
    };
    char canonical[9]={};
    for(int i=0;i<8&&name[i];++i)
        canonical[i]=name[i]>='a'&&name[i]<='z'?char(name[i]-'a'+'A'):name[i];
    for(const auto &entry:profiles)
        if(strcmp(canonical,entry.name)==0)return entry.material;
    return {};
}
// The new eye landmarks use texel coordinates on the complete patch.
static bool chainedBaronMaterial(LivingMaterial material) {
    return material.profile==LS_PINNED_BODY&&material.variant==LS_BARON_VARIANT;
}
static bool livingArtworkFits(LivingMaterial material,int width,int height) {
    if(material.profile==LS_MARBLE_FACES)return width==128&&height==128;
    if(material.profile==LS_INTESTINES||chainedBaronMaterial(material))return width==64&&height==128;
    if(material.profile!=LS_SKULL_SWITCH)return true;
    if(material.variant<2)return width==36&&height==38;
    if(material.variant<4)return width==22&&height==26;
    return width==53&&height==41;
}
// Adjacent patches with the same material can animate as one wall. Leave
// unrelated or ambiguous overlapping composites on the normal path.
static void setLivingWallProfile(Image &image,int index,const char *name,const std::vector<ImmersivePatch> &patches) {
    LivingMaterial material=livingSurfaceProfile(name);
    const bool fixedSkull=material.profile==LS_SKULL_SWITCH&&material.variant<4;
    if(!fixedSkull&&!chainedBaronMaterial(material)&&material.profile!=LS_NONE&&
       livingArtworkFits(material,image.width,image.height)) {
        image.livingProfile=material.profile;image.livingVariant=material.variant;
        image.livingBounds={0,0,image.width,image.height};
        return;
    }
    char patchName[9];std::array<int,4> bounds;
    int selected=-1,joined=-1;
    for(int part=0;R_TexturePatchInfo(index,part,patchName,bounds.data());++part) {
        LivingMaterial candidate=livingSurfaceProfile(patchName);
        if(candidate.profile==LS_NONE||bounds[0]>=bounds[2]||bounds[1]>=bounds[3]||
           !livingArtworkFits(candidate,bounds[2]-bounds[0],bounds[3]-bounds[1]))continue;
        if(chainedBaronMaterial(candidate)) {
            // immersivePatches already verified the raw lump and original dimensions.
            const auto baron=std::find_if(patches.begin(),patches.end(),[](const ImmersivePatch &patch) {
                return patch.art->chainedBaron;
            });
            if(baron==patches.end()||baron->part!=part)continue;
            if(std::any_of(baron+1,patches.end(),[](const ImmersivePatch &patch) {
                return patch.art->chainedBaron;
            }))return;
        }
        if(candidate.profile==LS_SKULL_SWITCH&&candidate.variant<4) {
            int rect[4];
            int lump=R_TexturePatchPlacement(index,part,patchName,rect);
            const auto *art=doom_wall_immersion::findArtwork(patchName);
            uint32_t fingerprint=art?art->fingerprint:candidate.variant==0?0x60c9cdfcu:0x8957fd8au;
            if(!matchesPatch(lump,fingerprint))continue;
        }
        if(selected<0) {
            selected=part;material=candidate;image.livingBounds=bounds;
            continue;
        }
        auto &region=image.livingBounds;
        // WOOD4 stacks a pressed skull above a dormant skull with the same x origin.
        if(joined<0&&material.profile==LS_SKULL_SWITCH&&material.variant==3&&
           candidate.profile==LS_SKULL_SWITCH&&candidate.variant==2&&
           region[0]==bounds[0]&&region[2]==bounds[2]&&bounds[1]-region[1]==58) {
            joined=part;material.variant=5;region[3]=bounds[3];
            continue;
        }
        if(joined>=0||material.profile!=candidate.profile||material.variant!=candidate.variant||
           bounds[1]!=region[1]||bounds[3]!=region[3]||
           (bounds[0]!=region[2]&&bounds[2]!=region[0]))return;
        joined=part;
        region[0]=std::min(region[0],bounds[0]);
        region[2]=std::max(region[2],bounds[2]);
    }
    if(selected<0)return;
    const auto &region=image.livingBounds;
    for(int part=0;R_TexturePatchInfo(index,part,patchName,bounds.data());++part) {
        // The stock eye switch is painted over its flesh backing. Its shader
        // mask stays inside the eye, where the switch patch is opaque.
        if((material.profile==LS_EYE_SWITCH||material.profile==LS_SKULL_SWITCH)&&part<selected)continue;
        if(part!=selected&&part!=joined&&bounds[0]<region[2]&&bounds[2]>region[0]&&
           bounds[1]<region[3]&&bounds[3]>region[1])return;
    }
    image.livingProfile=material.profile;image.livingVariant=material.variant;
}
#include "sky_depth.inc"

/* Texture keys: wall index >=0, WAD lump = -1-lump. */
doom_cycle::Environment atmosphericEnvironmentForTexture(int index) {
    Image probe;R_TextureDimensions(index,&probe.width,&probe.height);
    if(probe.width!=256||probe.height!=128)return doom_cycle::Environment::Unknown;
    probe.pixels.resize(size_t(probe.width)*probe.height*2);
    R_CopyIndexedTextureOwners(index,probe.pixels.data(),nullptr);
    probe.skyArtwork=classifySkyArtwork(probe);
    const int lump=W_CheckNumForName((char*)"PLAYPAL");
    if(lump<0||W_LumpLength(lump)<768)return doom_cycle::Environment::Unknown;
    probe.skyPalette=skyFingerprint((const byte*)W_CacheLumpNum(lump,PU_CACHE),768);
    return atmosphericEnvironment(probe);
}
Image &wallImage(int index) {
    auto found=images.find(index); if(found!=images.end()) return found->second;
    loadingTick();
    int w,h; R_TextureDimensions(index,&w,&h);
    if(w<1||h<1||w>8192||h>8192) I_Error((char*)"Unsupported texture dimensions");
    const auto patches=immersivePatches(index);
    char lensName[9]; R_TextureName(index,lensName);
    const bool namedTexture=std::strcmp(lensName,"T14_5")==0;
    std::vector<int> namedParts;
    for(int part=0;;++part){char patchName[9];int bounds[4];if(R_TexturePatchPlacement(index,part,patchName,bounds)<0)break;
        if(std::strcmp(patchName,"T14_5")==0)namedParts.push_back(part);}
    std::vector<short> owners(patches.empty()&&namedParts.empty()?0:(size_t)w*h);
    std::vector<byte> pixels((size_t)w*h*2);
    R_CopyIndexedTextureOwners(index,pixels.data(),owners.empty()?nullptr:owners.data());
    preservePressedSkullFaces(patches,owners,w,h,pixels);
    char name[9]; R_TextureName(index,name);
    PatchEmission patchEmission;
    uint64_t explicitHash=0;
    doom_adaptive_kind adaptive=DOOM_ADAPTIVE_NONE;
    auto mask=emissionMask(name,false,w,h,pixels.data(),explicitHash,adaptive,&patches,&owners,&patchEmission);
    bool glowing=std::any_of(mask.begin(),mask.end(),[](byte p){return p!=0;});
    std::vector<byte> frame;auto glass=screenGlass(name,false,w,h,pixels.data(),frame);
    // Masked walls (bars, fences) show what lies behind instead of tiles;
    // animated ones would change tiles every frame.
    int next;bool animated=P_PicAnimationNext(true,index,&next)>0;
    Image &image=speckledPanel(images.emplace(index,upload(w,h,pixels.data(),0,0,glowing?mask.data():nullptr,nullptr,
        glass.empty()?nullptr:glass.data(),true)).first->second,name,false);
    image.adaptiveEmission=adaptive;
    const float originalEmissionWeight=image.emissionWeight;
    image.signalLED=patchEmission.signal>0;
    const uint64_t surfaceOnly=patchEmission.skullEyes+patchEmission.signal+patchEmission.painted;
    if(patchEmission.led||patchEmission.diffuse||surfaceOnly) {
        const float pixels255=float(w)*h*255.f;
        const float led=patchEmission.led/pixels255,diffuse=patchEmission.diffuse/pixels255;
        const float total=image.emissionCoverage;
        const float generic=std::max(0.f,total-led-diffuse-surfaceOnly/pixels255);
        // Only treat the corrected part as a small indicator or diffuser.
        // Small painted details glow on the surface only.
        if(total>0.f)image.emissionWeight=(generic*image.emissionWeight+
            led*std::min(.45f,led*8.f)+diffuse*.5f*std::clamp(diffuse*8.f,.25f,1.f))/total;
    }
    int frameWidth=w,frameHeight=h;
    setLivingWallProfile(image,index,name,patches);
    setWallImmersion(image,patches,owners,frame,frameWidth,frameHeight);
    for(const auto &patch:patches) {
        if(patch.art->effect!=Effect::FixedSkullSwitch||image.emission.empty())continue;
        const int row=std::strcmp(patch.art->name,"SW2_8")==0?22:16;
        const auto bounds=clippedArtwork(patch,{0,row,patch.art->width,row+3},w,h);
        for(int y=bounds[1];y<bounds[3];++y)for(int x=bounds[0];x<bounds[2];++x) {
            const size_t i=size_t(y)*w+x;
            if(owners[i]==patch.part&&paintedRedSkullEye(y-patch.placement[1],row,pixels[2*i]))
                removeOpticalEye(image,i);
        }
    }
    image.switchIndicator=doom_switch_texture(name);
    classifyEmission(image,name,false,explicitHash,patchEmission);
    // Promote only single-category artwork in the legacy summary. Explicit
    // painted light casts are handled by buildArtworkEmission below.
    // Keep switches, key-door policy and user-supplied masks authoritative.
    if(!explicitHash&&!image.switchIndicator&&
       strncmp(name,"DOORBLU",7)&&strncmp(name,"DOORRED",7)&&strncmp(name,"DOORYEL",7)) {
        const float pixels255=float(w)*h*255.f;
        const uint64_t excluded=patchEmission.skullEyes+patchEmission.painted+
            (patchEmission.signal-patchEmission.signalEmitter);
        const auto kind=doom_material_light::artworkKind(image.emissionCoverage,
            patchEmission.led/pixels255,patchEmission.diffuse/pixels255,
            excluded/pixels255,patchEmission.signalEmitter/pixels255);
        if(kind!=doom_material_light::Kind::None) {
            image.emissionWeight=doom_material_light::artworkWeight(kind,image.emissionCoverage,image.emissionWeight);
            image.lightMaterial=kind;
        }
    }
    buildArtworkEmission(index,name,image,patches,owners,mask,pixels.data(),originalEmissionWeight);
    if(const auto *art=wallArtworkEmission(index))for(const auto &region:art->regions)
        image.lensRegionWeight=std::max(image.lensRegionWeight,doom_lens::eligibility(region.kind,image.emissionCoverage));
    // T14_5 may be a texture name or one patch inside a composite texture.
    // Restrict to pixels still owned by that patch after compositing. Never
    // modify world emission, the original palette, or the bake policy.
    if((namedTexture||!namedParts.empty())&&!image.switchIndicator&&!image.liquidEmitter&&
       !image.wallEyes&&size_t(w)*h<=128u*1024u&&size_t(w)*h<=maxLensWallBytes-lensWallBytes) {
        std::vector<byte> optical(size_t(w)*h);
        const auto *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
        for(size_t i=0;i<optical.size();++i){
            if(!namedTexture&&std::find(namedParts.begin(),namedParts.end(),int(owners[i]))==namedParts.end())continue;
            if(!pixels[2*i+1])continue;
            if(!image.opticalWallMask.empty())optical[i]=image.opticalWallMask[i];
            else if(!image.emission.empty())optical[i]=image.emission[i];
        }
        // Explicitly approved named fixture only: if no authored mask exists,
        // use the same luminous-artwork predicate as verified lamp sprites.
        if(!explicitHash&&std::none_of(optical.begin(),optical.end(),[](byte v){return v!=0;}))
            for(size_t i=0;i<optical.size();++i){
                if(!namedTexture&&std::find(namedParts.begin(),namedParts.end(),int(owners[i]))==namedParts.end())continue;
                if(!pixels[2*i+1])continue;
                const byte *rgb=pal+3*pixels[2*i];
                optical[i]=(byte)std::lround(255.f*opticalGlowPixelWeight(rgb[0]/255.f,rgb[1]/255.f,rgb[2]/255.f,1.f,true,false));
            }
        image.lensWallAnchor=doom_lens::luminousAnchor(optical,w,h);
        if(image.lensWallAnchor.weight>0.f) {
            // Reuse texture upload API; this separate small mask is flare-only.
            image.lensWallMask=gpuCreateTexture(GpuFormat::R8,w,h,optical.data(),w);
            image.lensNamedFixture=bool(image.lensWallMask);
            if(image.lensNamedFixture)lensWallBytes+=optical.size();
        }
        if(M_CheckParm((char*)"-lensflareaudit"))fprintf(stderr,"Lens T14_5 texture %s: mask=%d anchor=(%.1f,%.1f) weight=%.3f\n",name,int(image.lensNamedFixture),image.lensWallAnchor.u,image.lensWallAnchor.v,image.lensWallAnchor.weight);
    }
    // For a mixed parent, use only explicitly eligible artwork regions.
    if(!image.lensNamedFixture&&image.lensRegionWeight>0.f&&
       doom_lens::eligibility(image.lightMaterial,image.emissionCoverage)<=0.f&&
       !image.switchIndicator&&!image.liquidEmitter&&!image.wallEyes&&
       size_t(w)*h<=128u*1024u&&size_t(w)*h<=maxLensWallBytes-lensWallBytes) {
        std::vector<byte> optical(size_t(w)*h);
        if(const auto *art=wallArtworkEmission(index))for(const auto &region:art->regions)
            if(doom_lens::eligibility(region.kind,image.emissionCoverage)>0.f)for(const auto &p:region.texels)
                if(p.x<w&&p.y<h)optical[size_t(p.y)*w+p.x]=std::max(optical[size_t(p.y)*w+p.x],p.value);
        image.lensWallAnchor=doom_lens::luminousAnchor(optical,w,h);
        if(image.lensWallAnchor.weight>0.f){image.lensWallMask=gpuCreateTexture(GpuFormat::R8,w,h,optical.data(),w);if(image.lensWallMask)lensWallBytes+=optical.size();}
    }
    if(!image.lensWallMask&&lensWallEligibility(image)>0.f&&!image.emission.empty()) {
        const auto &eligible=image.opticalWallMask.empty()?image.emission:image.opticalWallMask;
        image.lensWallAnchor=doom_lens::luminousAnchor(eligible,w,h);
    }
    if(settings.lensFlare&&settings.emissiveLensFlare&&lensWallEligibility(image)>0.f)prepareOpticalWallMask(image);
    if(glowing)image.emissionScale=tunedEmissionScale(name);
    // Optional diagnostic: report the actual composed texture, not just its patch name.
    if(M_CheckParm((char*)"-signalsourceaudit")) {
        const bool signalPatch=std::any_of(patches.begin(),patches.end(),[](const ImmersivePatch &patch) {
            return std::strcmp(patch.art->name,"RW33_2")==0;
        });
        if(signalPatch||image.signalLED||std::strcmp(name,"METAL3")==0) {
            fprintf(stderr,"Signal material %s: validated_RW33_2=%d signal_texels=%.2f total_coverage=%.6f weight=%.6f kind=%u signal_profile=%d explicit_mask=%d excluded_texels=%.2f center=(%.2f,%.2f)\n",
                name,int(signalPatch),double(patchEmission.signalEmitter)/255.0,
                image.emissionCoverage,image.emissionWeight,unsigned(image.lightMaterial),
                int(image.lightMaterial==doom_material_light::Kind::Signal),int(explicitHash!=0),
                double(patchEmission.skullEyes+patchEmission.painted+patchEmission.signal-patchEmission.signalEmitter)/255.0,
                image.emissionU,image.emissionV);
        }
    }
    image.skyArtwork=classifySkyArtwork(image);
    if(image.skyArtwork!=SkyArtwork::Unknown) {
        const int lump=W_GetNumForName((char*)"PLAYPAL");
        if(W_LumpLength(lump)>=768) {
            const auto *palette=(const byte*)W_CacheLumpNum(lump,PU_CACHE);
            image.skyPalette=skyFingerprint(palette,768);
            if(gamemode==commercial&&image.skyArtwork==SkyArtwork::BrownClouds)
                cacheSkyAtmosphere(image,palette);
            else if(gamemode!=commercial)
                cachePaintedSky(image,palette,name);
        }
    }
    if(settings.doom2DeepSky&&settings.immersiveSky>0&&gamemode==commercial) {
        if((image.skyArtwork==SkyArtwork::BurningCity||skyMountainProfile(image))&&image.skyPalette==stockSkyPalette)
            skyDepthScene(image);
        else if(devparm&&SDL_strcasecmp(name,"SKY2")==0) {
            const char *reason=image.skyArtwork==SkyArtwork::BurningCity?"custom PLAYPAL":"unrecognized artwork";
            fprintf(stderr,"Sky depth: SKY2 fallback (%s).\n",reason);
        }
    }
    if(settings.doom2DeepSky&&settings.immersiveSky>0&&gamemode!=commercial&&skyTerrainProfile(image))
        skyDepthScene(image);
    withGlassFrame(image,frame,frameWidth,frameHeight);
    if(image.leaded)return withLeadedRelief(image);
    return withRelief(image,image.opaque&&!animated?wallTiles:nullptr);
}
SpriteAccent spriteAccent(int lump) {
    const char *name=lumpinfo[lump].name;
    if(!memcmp(name,"BON1",4)&&name[4]>='A'&&name[4]<='D'&&name[5]=='0'&&!name[6])return SpriteAccent::Vial;
    if(!memcmp(name,"BAR1",4)&&(name[4]=='A'||name[4]=='B')&&name[5]=='0'&&!name[6])return SpriteAccent::Nukage;
    if(!memcmp(name,"MEDIA0",7))return SpriteAccent::Medkit;
    if(!memcmp(name,"BON2C0",7))return SpriteAccent::Armor;
    if(!memcmp(name,"CELPA0",7))return SpriteAccent::CellPack;
    if(!memcmp(name,"CELLA0",7))return SpriteAccent::Cell;
    return SpriteAccent::None;
}

struct SpriteAccentMask { int key=0; float centerV=0.f; };

static SpriteAccentMask buildSpriteAccent(int w,int h,std::vector<byte> &pixels,const byte *palette,SpriteAccent accent) {
    std::vector<byte> mask(pixels.size());
    float weight=0.f,centerV=0.f;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        const size_t i=2*(size_t(y)*w+x);
        if(!pixels[i+1])continue;
        const int index=pixels[i];
        const byte *rgb=palette+3*index;
        const bool green=rgb[1]>rgb[0]+25&&rgb[1]>rgb[2]+25;
        int coverage=0;
        switch(accent) {
        case SpriteAccent::Vial:
            if(rgb[2]>rgb[0]+10&&rgb[2]>rgb[1]+10)coverage=255;
            break;
        case SpriteAccent::Nukage:
            if(y<h/8&&green)coverage=rgb[1];
            break;
        case SpriteAccent::Medkit:
            if(rgb[0]>=100&&rgb[1]*3<rgb[0]&&rgb[2]*3<rgb[0])coverage=255;
            break;
        case SpriteAccent::Armor:
            if(green&&rgb[1]>=67)coverage=std::min(255,int(rgb[1])*2);
            break;
        case SpriteAccent::CellPack:
            if(index>=162&&index<=167&&rgb[0]>rgb[1]&&rgb[1]>rgb[2])coverage=rgb[0];
            break;
        case SpriteAccent::Cell:
            if(green&&rgb[1]>=100)coverage=255;
            break;
        default:break;
        }
        if(!coverage)continue;
        mask[i+1]=byte(coverage);
        weight+=coverage;
        centerV+=(y+.5f)*coverage;
    }
    if(weight<=0.f)return {};
    auto layer=upload(w,h,mask.data(),0,0,nullptr,nullptr,nullptr,false,false);
    if(!layer.texture)return {};
    const int key=allocateGeneratedImageKey();
    images.emplace(key,std::move(layer));
    if(accent==SpriteAccent::Vial)
        for(size_t i=1;i<pixels.size();i+=2)if(mask[i])pixels[i]=169;
    return {key,centerV/weight};
}

Image &lumpImage(int lump,bool flat) {
    int key=-1-lump; auto found=images.find(key); if(found!=images.end()) return found->second;
    loadingTick();
    int size=W_LumpLength(lump);
    const byte *data=(const byte*)W_CacheLumpNum(lump,PU_CACHE);
    if(flat) {
        if(size<4096) I_Error((char*)"Invalid floor texture");
        std::vector<byte> pixels(64*64*2);
        for(int i=0;i<4096;++i) {pixels[2*i]=data[i];pixels[2*i+1]=255;}
        char name[9];memcpy(name,lumpinfo[lump].name,8);name[8]=0;
        uint64_t explicitHash=0;
        doom_adaptive_kind adaptive=DOOM_ADAPTIVE_NONE;
        auto mask=emissionMask(name,true,64,64,pixels.data(),explicitHash,adaptive);
        bool glowing=std::any_of(mask.begin(),mask.end(),[](byte p){return p!=0;});
        std::vector<byte> frame;auto glass=screenGlass(name,true,64,64,pixels.data(),frame);
        // Animated flats (liquids, lights) change their tiles every frame.
        int next;bool animated=P_PicAnimationNext(false,lump-firstflat,&next)>0;
        // Ice: its painted streaks cut grooves twice as deep, in a smooth,
        // glassy surface; no crooked tiles.
        if(Game_IceFlat(name)) {
            auto &image=images.emplace(key,upload(64,64,pixels.data(),0,0,glowing&&explicitHash?mask.data():nullptr,
                nullptr,nullptr,true)).first->second;
            classifyEmission(image,name,true,explicitHash);
            if(image.emissionWeight>0.f)image.emissionScale=tunedEmissionScale(name);
            return withRelief(image,nullptr,2.0f,true);
        }
        Image &result=withRelief(withGlassFrame(speckledPanel(images.emplace(key,upload(64,64,pixels.data(),0,0,glowing?mask.data():nullptr,nullptr,
            glass.empty()?nullptr:glass.data(),true)).first->second,name,true),frame),animated?nullptr:flatTiles);
        result.adaptiveEmission=adaptive;
        int kind=doom_emissive_kind(name,true);
        LivingMaterial material=livingSurfaceProfile(name);
        result.livingProfile=material.profile;result.livingVariant=material.variant;
        if(result.livingProfile!=LS_NONE)result.livingBounds={0,0,64,64};
        result.liquidEmitter=kind==DOOM_EMISSIVE_LAVA||kind==DOOM_EMISSIVE_SLIME;
        classifyEmission(result,name,true,explicitHash);
        if(glowing)result.emissionScale=tunedEmissionScale(name);
        classifyRecessedDownlight(result,name);
        return result;
    }
    if(size<8) I_Error((char*)"Invalid sprite texture");
    const patch_t *patch=(const patch_t*)data;
    int w=SHORT(patch->width),h=SHORT(patch->height);
    if(w<1||h<1||w>8192||h>8192||8+(size_t)w*4>(size_t)size)
        I_Error((char*)"Invalid sprite dimensions");
    auto pixels=indexedPatchPixels(data,size,w,h);
    int paletteLump=W_GetNumForName((char*)"PLAYPAL");
    if(W_LumpLength(paletteLump)<768) I_Error((char*)"Invalid lighting palette");
    const byte *palette=(const byte*)W_CacheLumpNum(paletteLump,PU_CACHE);
    auto normals=spriteNormals(w,h,pixels.data());
    // Glowing eyes take normals no silhouette has: x all the way right
    // and y over halfway down, the glow in y's top quarter (eyeGlow).
    // Stock monsters' eyes are authored (sprite_eyes_stock.h); other
    // artwork is searched for them (sprite_eyes.h).
    if(livingMonsterLump(lump)) {
        char name[9];memcpy(name,lumpinfo[lump].name,8);name[8]=0;
        std::vector<byte> eyes;
        if(!doom_stock_eyes(name,w,h,pixels.data(),eyes))eyes=doom_sprite_eyes(w,h,pixels.data(),palette);
        for(size_t i=0;i<eyes.size();++i)if(eyes[i]) {normals[2*i]=255;normals[2*i+1]=(byte)(192+eyes[i]*63/255);}
    }
    const auto accent=spriteAccent(lump);
    const auto accentMask=accent==SpriteAccent::None?SpriteAccentMask{}:buildSpriteAccent(w,h,pixels,palette,accent);
    Image image=upload(w,h,pixels.data(),SHORT(patch->leftoffset),SHORT(patch->topoffset),nullptr,normals.data());
    image.accentMaskKey=accentMask.key;
    image.accentCenterV=accentMask.centerV;
    image.glowWeight=doom_sprite_glow(pixels.data(),(size_t)w*h,palette,image.glow.data());
    image.glowHeight=doom_sprite_glow_height(pixels.data(),w,h,palette,image.glow.data());
    return images.emplace(key,std::move(image)).first->second;
}
namespace {
constexpr size_t maxOpticalMaskBytes=16u*1024u*1024u;
size_t opticalMaskBytes=0;

void uploadOpticalMask(Image &image,const std::vector<byte> &mask) {
    if(mask.size()>maxOpticalMaskBytes-opticalMaskBytes||
       std::none_of(mask.begin(),mask.end(),[](byte weight){return weight!=0;}))return;
    image.opticalMask=gpuCreateTexture(GpuFormat::R8,image.width,image.height,mask.data(),image.width);
    if(image.opticalMask)opticalMaskBytes+=mask.size();
}
}

void resetOpticalMasks() {opticalMaskBytes=0;lensWallBytes=0;}

void prepareOpticalWallMask(Image &image) {
    if(!image.opticalWallFiltered||image.opticalMaskAttempted)return;
    image.opticalMaskAttempted=true;
    uploadOpticalMask(image,image.opticalWallMask);
}

bool prepareOpticalSpriteMask(Image &image,const byte *voxelTexels,bool rocket) {
    if(image.opticalMaskAttempted)return bool(image.opticalMask);
    image.opticalMaskAttempted=true;
    const size_t count=size_t(image.width)*image.height;
    if(count==0||count>maxOpticalMaskBytes-opticalMaskBytes||image.pixels.size()!=count*2)return false;
    const auto *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    std::array<float,256> weights{};
    for(int n=0;n<256;++n) {
        const byte *rgb=palette+3*n;
        // The stock rocket uses red/orange artwork for the exhaust. Do
        // not include the bright neutral hull in the flight-frame mask.
        if(rocket&&!(rgb[0]>rgb[1]&&rgb[1]>=rgb[2]&&rgb[0]>rgb[2]+55))continue;
        weights[n]=opticalGlowPixelWeight(rgb[0]/255.f,rgb[1]/255.f,rgb[2]/255.f,1.f,true,false);
    }
    std::vector<byte> mask(count);
    for(size_t i=0;i<count;++i) {
        if(voxelTexels&&voxelTexels[2*i+1])continue; // Authored KVX eye face.
        mask[i]=(byte)std::lround(weights[image.pixels[2*i]]*image.pixels[2*i+1]);
    }
    image.lensAnchor=doom_lens::luminousAnchor(mask,image.width,image.height);
    uploadOpticalMask(image,mask);
    return bool(image.opticalMask);
}

int allocateGeneratedImageKey() {
    static int nextKey=-1900000000;
    while(images.count(nextKey))++nextKey;
    return nextKey++;
}
Image &playerColourImage(Image &source,int sourceKey,int color,int &key,const byte *voxelNormals) {
    if(!color)return source;
    key=-20000000+sourceKey*4-color;
    auto found=images.find(key);if(found!=images.end())return found->second;
    auto pixels=source.pixels;
    const int ramps[]={0x70,0x60,0x40,0x20};
    for(size_t i=0;i<pixels.size();i+=2)if(pixels[i]>=0x70&&pixels[i]<=0x7f)pixels[i]=ramps[color&3]+(pixels[i]&15);
    auto normals=voxelNormals?std::vector<byte>():spriteNormals(source.width,source.height,pixels.data());
    return images.emplace(key,upload(source.width,source.height,pixels.data(),source.left,source.top,nullptr,voxelNormals?voxelNormals:normals.data())).first->second;
}
// Immutable derived artwork, selected per actor. Original pixels and alpha stay intact.
Image &protonCellImage(Image &source,int state,int &key) {
    if(source.width<=0||source.height<=0||source.pixels.size()!=size_t(source.width)*source.height*2)return source;
    const int derived=-520000000-state*1000000+key;
    auto found=images.find(derived);if(found!=images.end()){key=derived;return found->second;}
    const byte *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    auto nearest=[&](int r,int g,int b){int best=0,dist=INT_MAX;for(int i=0;i<256;++i){const int dr=pal[3*i]-r,dg=pal[3*i+1]-g,db=pal[3*i+2]-b;int v=dr*dr+dg*dg+db*db;if(v<dist){best=i;dist=v;}}return byte(best);};
    auto pixels=source.pixels;std::vector<byte> mask(size_t(source.width)*source.height,0);
    // Preserve the original silhouette and metal pixel art. Replace only bright colored cell indicators.
    bool marked=false;
    for(size_t i=0;i<mask.size();++i){if(!pixels[i*2+1])continue;const byte *c=pal+3*pixels[i*2];int hi=std::max({int(c[0]),int(c[1]),int(c[2])}),lo=std::min({int(c[0]),int(c[1]),int(c[2])});
        if(hi>95&&hi-lo>40&&(c[2]>c[0]+15||c[1]>c[0]+20||c[0]>c[2]+35)){
            if(state==5||state==6)pixels[i*2]=nearest(45,43,41);
            else if(state==1)pixels[i*2]=nearest(240,24,18);
            else pixels[i*2]=nearest(state==4?255:180,state==4?140:65,12);
            mask[i]=(state==5||state==6)?0:255;marked=true;
        }}
    // Custom palette/patch fallback: two tiny opaque front-panel pixels only.
    if(!marked&&state!=5&&state!=6){for(int k=0;k<2;++k){int x=source.width*(k?6:4)/10,y=source.height*2/3;size_t i=size_t(y)*source.width+x;if(i<mask.size()&&pixels[i*2+1]){pixels[i*2]=state==1?nearest(240,24,18):nearest(230,91,12);mask[i]=255;}}}
    auto normals=spriteNormals(source.width,source.height,pixels.data());
    Image image=upload(source.width,source.height,pixels.data(),source.left,source.top,nullptr,normals.data());
    image.opticalMaskAttempted=true;uploadOpticalMask(image,mask);key=derived;
    return images.emplace(key,std::move(image)).first->second;
}
Image &charredImage(Image &source,int sourceKey,int &key) {
    key=-400000000+sourceKey;
    auto found=images.find(key);if(found!=images.end())return found->second;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    byte lut[256];
    for(int c=0;c<256;++c){
        int grey=(palette[c*3]*30+palette[c*3+1]*59+palette[c*3+2]*11)*23/10000;
        int best=0,distance=INT_MAX;
        for(int n=0;n<256;++n){int d=0;for(int k=0;k<3;++k){int v=palette[n*3+k]-grey;d+=v*v;}if(d<distance){distance=d;best=n;}}
        lut[c]=(byte)best;
    }
    auto pixels=source.pixels;for(size_t i=0;i+1<pixels.size();i+=2)pixels[i]=lut[pixels[i]];
    auto normals=spriteNormals(source.width,source.height,pixels.data());
    return images.emplace(key,upload(source.width,source.height,pixels.data(),source.left,source.top,nullptr,normals.data())).first->second;
}
namespace {
struct TreeArtwork {
    int lump=-1;
    bool scanned=false;
    doom_pixel_fx::Crown crown;
    std::array<int,9> variants{};
    std::array<std::array<WoodEmber,6>,9> embers{};
};
std::array<TreeArtwork,2> treeArtwork{};
std::size_t burningWoodBytes=0;
constexpr int failedWoodImage=1;

bool paletteSpritePixels(const Image &image) {
    return image.width>0&&image.height>0&&
        image.pixels.size()==std::size_t(image.width)*image.height*2;
}
}

Image &plasmaEnergyImage(Image &source,int profile,int &key) {
    if (!paletteSpritePixels(source)) return source;
    const int derived=-510000000-profile*1000000+key;
    auto found=images.find(derived);
    if (found!=images.end()) {key=derived;return found->second;}
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    const std::array<std::array<int,3>,4> ramps[2]={
        {{{36,74,146},{82,155,225},{162,220,255},{239,251,255}}},
        {{{139,36,27},{230,83,38},{255,173,73},{255,242,193}}}
    };
    const auto &ramp=ramps[profile==FP_THERMAL];
    std::array<byte,256> lookup{};
    for (int i=0;i<256;++i) {
        const byte *rgb=palette+i*3;
        // Stock plasma has saturated blue edges. Peak channel brightness
        // would map those edges and the white core to the same color.
        const float shade=(rgb[0]+2.f*rgb[1]+rgb[2])*3.f/(4.f*255.f);
        const int lo=std::min(2,int(shade));
        int best=INT_MAX;
        for (int n=0;n<256;++n) {
            int distance=0;
            for (int c=0;c<3;++c) {
                const int target=int(ramp[lo][c]+(shade-lo)*(ramp[lo+1][c]-ramp[lo][c]));
                const int delta=palette[n*3+c]-target;
                distance+=delta*delta;
            }
            if (distance<best) {best=distance;lookup[i]=static_cast<byte>(n);}
        }
    }
    auto pixels=source.pixels;
    for (size_t i=0;i<pixels.size();i+=2) pixels[i]=lookup[pixels[i]];
    auto normals=spriteNormals(source.width,source.height,pixels.data());
    key=derived;
    return images.emplace(key,upload(source.width,source.height,pixels.data(),source.left,source.top,
        nullptr,normals.data())).first->second;
}

bool treeCrownArtwork(const mobj_t &thing,int &lump,float &offset,float &z) {
    const bool small=thing.type==MT_MISC40&&thing.sprite==SPR_TRE1;
    if(!small&&!(thing.type==MT_MISC76&&thing.sprite==SPR_TRE2))return false;
    if((thing.frame&FF_FRAMEMASK)!=0||!thing.subsector||
       voxelMonster(thing))return false;
    const auto &def=sprites[thing.sprite];
    if(def.numframes!=1||def.spriteframes[0].rotate)return false;
    const auto &frame=def.spriteframes[0];
    lump=firstspritelump+frame.lump[0];
    if(lump<0||lump>=numlumps||lumpinfo[lump].handle!=lumpinfo[0].handle||
       std::memcmp(lumpinfo[lump].name,small?"TRE1A0":"TRE2A0",7)!=0||
       W_CheckNumForName((char*)"FREEDOOM")>=0)return false;
    TreeArtwork &art=treeArtwork[small?0:1];
    if(art.lump!=-1&&art.lump!=lump)return false;
    Image &image=lumpImage(lump,false);
    if(!art.scanned) {
        art.lump=lump;
        art.scanned=true;
        if(paletteSpritePixels(image))
            art.crown=doom_pixel_fx::findCrown(image.pixels.data(),image.width,image.height);
    }
    if(!art.crown.valid)return false;
    const float pixel=art.crown.x+.5f;
    offset=(frame.flip[0]?image.width-pixel:pixel)-image.left;
    z=decorationSpriteTop(thing,image)-(art.crown.y+.5f);
    return true;
}

Image &burningWoodImage(Image &source,int sourceKey,unsigned stage,unsigned frame,int &key) {
    if(stage>=4||!paletteSpritePixels(source))return source;
    TreeArtwork *art=nullptr;
    for(auto &entry:treeArtwork)if(entry.lump>=0&&sourceKey==-1-entry.lump)art=&entry;
    if(!art)return source;
    constexpr unsigned start[]={0,2,6,8},count[]={2,4,2,1};
    frame%=count[stage];
    const unsigned slot=start[stage]+frame;
    int &cached=art->variants[slot];
    unsigned emberCount=0;
    if(cached==failedWoodImage)return source;
    if(cached) {
        auto found=images.find(cached);
        if(found!=images.end()){key=cached;return found->second;}
        return source;
    }
    // Two CPU bytes and four base GPU bytes per pixel. Allocator overhead
    // and backend alignment are independent of this payload cap.
    const std::size_t bytes=source.pixels.size()*3;
    if(bytes>2u*1024u*1024u-burningWoodBytes){cached=failedWoodImage;return source;}
    const auto *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    const byte warm=paletteIndex({.60f,.20f,.035f},palette);
    const byte ember=paletteIndex({1.f,.28f,.025f},palette);
    const byte hot=paletteIndex({1.f,.70f,.18f},palette);
    std::array<byte,256> scorch{};
    for(int i=0;i<256;++i) {
        const float gray=(.30f*palette[3*i]+.59f*palette[3*i+1]+.11f*palette[3*i+2])/255.f;
        scorch[i]=paletteIndex({gray*.36f,gray*.24f,gray*.19f},palette);
    }
    auto pixels=source.pixels;
    const std::uint32_t seed=art==&treeArtwork[0]?0x6ebe9129u:0xa587cf83u;
    using doom_pixel_fx::SurfaceMark;
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x) {
        const std::size_t at=(std::size_t(y)*source.width+x)*2;
        if(!pixels[at+1])continue;
        const auto mark=doom_pixel_fx::burningWoodTexel(x,y,source.width,source.height,stage,frame,seed);
        if((mark==SurfaceMark::HotEmber||mark==SurfaceMark::Ember)&&
           emberCount<art->embers[slot].size()) {
            auto &points=art->embers[slot];
            bool spaced=true;
            for(unsigned i=0;i<emberCount;++i)
                if(std::abs(points[i].x-x)+std::abs(points[i].y-y)<5)spaced=false;
            if(spaced)points[emberCount++]={x,y};
        }
        switch(mark) {
        case SurfaceMark::Original: break;
        case SurfaceMark::Scorch: pixels[at]=scorch[pixels[at]];break;
        case SurfaceMark::Warm: pixels[at]=warm;break;
        case SurfaceMark::Ember: pixels[at]=ember;break;
        case SurfaceMark::HotEmber: pixels[at]=hot;break;
        }
    }
    auto normals=spriteNormals(source.width,source.height,source.pixels.data());
    auto variant=upload(source.width,source.height,pixels.data(),source.left,source.top,
        nullptr,normals.data(),nullptr,false,false);
    if(!variant.texture){cached=failedWoodImage;return source;}
    variant.opaque=source.opaque;
    burningWoodBytes+=bytes;
    cached=key=allocateGeneratedImageKey();
    return images.emplace(key,std::move(variant)).first->second;
}

const std::array<WoodEmber,6> *burningWoodEmbers(int key) {
    if(key>=0)return nullptr;
    for(const auto &art:treeArtwork)
        for(unsigned slot=0;slot<art.variants.size();++slot)
            if(art.variants[slot]==key)return &art.embers[slot];
    return nullptr;
}

Image &acidCorpseImage(int lump,Image &source,int &key) {
    // Dedicated range below eye injuries. One variant per source frame.
    if(lump<0||lump>=1000000)return source;
    key=INT_MIN+lump;
    auto found=images.find(key);
    if(found!=images.end())return found->second;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    byte tint[256];
    for(int i=0;i<256;++i) {
        const byte *rgb=palette+3*i;
        tint[i]=bloodTintIndex((byte)i,LIQUID_TINT_ACID);
        int lo=std::min({rgb[0],rgb[1],rgb[2]}),hi=std::max({rgb[0],rgb[1],rgb[2]});
        if(lo<120||hi-lo>55)continue;
        // Bright neutral details are bone or highlights. Keep them legible.
        int desired[]={hi*85/100,hi*92/100,hi*68/100};
        int best=INT_MAX;
        for(int j=0;j<256;++j) {
            int distance=0;
            for(int c=0;c<3;++c) {
                int delta=palette[3*j+c]-desired[c];distance+=delta*delta;
            }
            if(distance<best){best=distance;tint[i]=(byte)j;}
        }
    }
    auto pixels=source.pixels;
    for(size_t i=0;i+1<pixels.size();i+=2)if(pixels[i+1])pixels[i]=tint[pixels[i]];
    auto normals=spriteNormals(source.width,source.height,pixels.data());
    return images.emplace(key,upload(source.width,source.height,pixels.data(),
        source.left,source.top,nullptr,normals.data())).first->second;
}

static bool validCorpseRemnantPatch(int lump) {
    const int size=W_LumpLength(lump);
    if(size<8||size>65536)return false;
    const byte *data=(const byte*)W_CacheLumpNum(lump,PU_CACHE);
    const patch_t *patch=(const patch_t*)data;
    int width=SHORT(patch->width),height=SHORT(patch->height);
    if(width<=0||height<=0||width>256||height>256||8+4*width>size)return false;
    for(int x=0;x<width;++x) {
        size_t pos=(uint32_t)LONG(patch->columnofs[x]);
        if(pos<(size_t)(8+4*width))return false;
        while(pos<(size_t)size&&data[pos]!=255) {
            if(pos+4>(size_t)size||pos+4+data[pos+1]>(size_t)size)return false;
            pos+=4+data[pos+1];
        }
        if(pos>=(size_t)size)return false;
    }
    return true;
}

static int corpseRemnantLump(const char *name) {
    // Keep stock remains independent of PWAD decoration replacements.
    static const lumpinfo_t *directory=nullptr;
    static unsigned level=~0u;
    static int pool=-1,blood=-1;
    if(directory!=lumpinfo||level!=r_levelserial) {
        directory=lumpinfo;level=r_levelserial;pool=blood=-1;
        if(numlumps>0&&lumpinfo[0].handle>=0)
            for(int i=0;i<numlumps&&(pool<0||blood<0);++i) {
                if(lumpinfo[i].handle!=lumpinfo[0].handle)continue;
                if(pool<0&&!memcmp(lumpinfo[i].name,"POL5A0\0",8)&&validCorpseRemnantPatch(i))pool=i;
                if(blood<0&&!memcmp(lumpinfo[i].name,"BRS1A0\0",8)&&validCorpseRemnantPatch(i))blood=i;
            }
    }
    return !strcmp(name,"BRS1A0")&&blood>=0?blood:pool;
}

Image *dissolvedCorpseImage(int &key) {
    const int lump=corpseRemnantLump("POL5A0");
    if(lump<0||lump>=1000000)return nullptr;
    key=INT_MIN+lump;
    auto found=images.find(key);
    if(found!=images.end())return &found->second;
    return &acidCorpseImage(lump,lumpImage(lump,false),key);
}

const std::array<float,3> &averageColor(Image &image) {
    if(image.averaged)return image.average;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    double sum[3]={},count=0;
    for(size_t i=0;i+1<image.pixels.size();i+=2) if(image.pixels[i+1]) {
        for(int c=0;c<3;++c)sum[c]+=palette[image.pixels[i]*3+c]/255.0;
        ++count;
    }
    for(int c=0;c<3;++c)image.average[c]=count?(float)(sum[c]/count):0.5f;
    image.averaged=true;return image.average;
}
// Particles are chunky: opaque blocks of whole Doom pixels in WAD palette
// colors, taken from random texels of the art they come from.
byte paletteIndex(const std::array<float,3> &color,const byte *palette) {
    static std::vector<int16_t> nearest;
    if(nearest.empty())nearest.assign(32*32*32,-1);
    int cell[3];for(int c=0;c<3;++c)cell[c]=std::clamp((int)std::lround(color[c]*31),0,31);
    int16_t &index=nearest[(cell[0]*32+cell[1])*32+cell[2]];
    if(index<0) {
        int best=1<<30;
        for(int i=0;i<256;++i) {
            int d=0;for(int c=0;c<3;++c){int e=palette[i*3+c]-cell[c]*255/31;d+=e*e;}
            if(d<best){best=d;index=(int16_t)i;}
        }
    }
    return (byte)index;
}
std::array<float,3> paletteColor(const std::array<float,3> &color) {
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    const byte index=paletteIndex(color,palette);
    return {palette[index*3]/255.0f,palette[index*3+1]/255.0f,palette[index*3+2]/255.0f};
}
// The brightest opaque texel's color.
const std::array<float,3> &brightestColor(Image &image) {
    if(image.brightened)return image.brightest;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    int best=-1,bestSum=-1;
    for(size_t i=0;i+1<image.pixels.size();i+=2) if(image.pixels[i+1]) {
        int index=image.pixels[i],sum=palette[index*3]+palette[index*3+1]+palette[index*3+2];
        if(sum>bestSum){bestSum=sum;best=index;}
    }
    image.brightest=best<0?averageColor(image):std::array<float,3>{palette[best*3]/255.0f,palette[best*3+1]/255.0f,palette[best*3+2]/255.0f};
    image.brightened=true;return image.brightest;
}
std::array<float,3> texelColor(Image &image) {
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    size_t count=image.pixels.size()/2;
    for(int tries=0;count&&tries<8;++tries) {
        size_t i=std::min(count-1,(size_t)randomRange(0,(float)count));
        if(image.pixels[2*i+1])return {palette[image.pixels[2*i]*3]/255.0f,palette[image.pixels[2*i]*3+1]/255.0f,palette[image.pixels[2*i]*3+2]/255.0f};
    }
    return averageColor(image);
}
int translucentWallImage(int index) {
    int key=0x20000000+index;if(images.find(key)!=images.end())return key;
    const Image &source=wallImage(index);auto pixels=source.pixels;
    for(size_t i=1;i<pixels.size();i+=2)pixels[i]=(byte)((pixels[i]+1)/2);
    Image result=upload(source.width,source.height,pixels.data(),0,0,
        source.emission.empty()?nullptr:source.emission.data(),nullptr,nullptr,true);
    result.signalLED=source.signalLED;
    result.opticalWallFiltered=source.opticalWallFiltered;
    result.opticalWallMask=source.opticalWallMask;
    images.emplace(key,std::move(result));return key;
}
namespace {
constexpr size_t maxSkinPixelsBytes=32u*1024u*1024u;
size_t skinPixelsBytes=0;
std::unordered_map<int,bool> stockSkinArtwork;
std::unordered_set<int> rejectedSkinVariants;
}
void monsterSkinReset() {skinPixelsBytes=0;stockSkinArtwork.clear();rejectedSkinVariants.clear();}

// Three reusable tiers, cached per stock sprite LUMP and health band; never
// per-monster textures. Uses original frame identity/regions; reject custom art.
Image &monsterSkinImage(int type,int lump,Image &source,int health,int spawnHealth,int &key) {
    if(P_BloodlessSpecies(type))return source;
    if(health<=0||spawnHealth<=0||health>=spawnHealth||lump<0||lump>20000000)return source;
    // Preserve Prototype 1 for the three remaining original monster types.
    // New types are enabled only on verified stock artwork.
    doom_skin_regions::Kind added=doom_skin_regions::Kind::None;
    switch(type) {
    case MT_FATSO:added=doom_skin_regions::Kind::Mancubus;break;
    case MT_VILE:added=doom_skin_regions::Kind::Archvile;break;
    case MT_CYBORG:added=doom_skin_regions::Kind::Cyberdemon;break;
    case MT_HEAD:added=doom_skin_regions::Kind::Cacodemon;break;
    case MT_KNIGHT:added=doom_skin_regions::Kind::HellKnight;break;
    case MT_POSSESSED:added=doom_skin_regions::Kind::Zombieman;break;
    default:break;
    }
    const bool legacy=type==MT_TROOP||type==MT_BRUISER||type==MT_SERGEANT;
    if(!legacy && added==doom_skin_regions::Kind::None)return source;
    // Preserve pristine artwork above 75% health; stages 1/2/3 are
    // 51-75%, 26-50%, and 1-25% respectively.
    if((int64_t)health*4>(int64_t)spawnHealth*3)return source;
    int tier=(int64_t)health*2>spawnHealth?1:(int64_t)health*4>spawnHealth?2:3;
    // Keys do not intersect original WAD image keys or existing blood/charred art.
    int variantKey=-800000000-4*lump-tier;
    if(rejectedSkinVariants.count(variantKey))return source;
    auto found=images.find(variantKey);
    if(found!=images.end()) {key=variantKey;return found->second;}
    if(source.width<8||source.height<8||source.pixels.empty()||
       size_t(source.width)*source.height>maxSkinPixelsBytes/6)return source;
    auto known=stockSkinArtwork.find(lump);
    if(known!=stockSkinArtwork.end()&&!known->second)return source;
    // Fingerprint-verified stock artwork ONLY. No guessed annotations on PWAD skins.
    doom_regions::Mask regions=doom_regions::build(type,source.width,source.height,
        source.left,source.top,source.pixels.data());
    if(!regions.stock) {stockSkinArtwork[lump]=false;return source;}
    stockSkinArtwork[lump]=true;
    if(bloodPalette().empty())return source;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    std::vector<byte> allowed((size_t)source.width*source.height,0);
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x) {
        size_t at=(size_t)y*source.width+x;
        if(!source.pixels[at*2+1]||regions.pixels[at]!=WP_BODY)continue;
        const byte *rgb=palette+source.pixels[at*2]*3;
        if(legacy) {
            // Approved Prototype 1 mask: intentionally byte-for-byte identical.
            float part=float(y+0.5f)/source.height;
            if(part<(type==MT_SERGEANT?0.43f:0.32f)||part>0.89f)continue;
            if(rgb[0]<28||rgb[0]<rgb[1]*1.055f||rgb[0]<rgb[2]*0.95f)continue;
        } else {
            // Cacodemon has no distinct head: avoid its central face and eye;
            // permit only orb flanks, except on the authored rear view.
            const bool cacoRear=type==MT_HEAD&&lumpinfo[lump].name[5]=='5';
            if(!doom_skin_regions::permit(added,x,y,source.width,source.height,
                                        source.pixels[at*2],rgb[0],rgb[1],rgb[2],cacoRear))continue;
        }
        allowed[at]=1;
    }
    if(std::none_of(allowed.begin(),allowed.end(),[](byte b){return b!=0;})) {
        stockSkinArtwork[lump]=false;return source;
    }
    size_t bytes=(size_t)source.width*source.height*6;
    if(bytes>maxSkinPixelsBytes-skinPixelsBytes)return source;
    auto pixels=source.pixels;
    const uint32_t seed=(uint32_t)type*0x79b97f4au;
    if(!doom_skin_damage::paint(pixels,source.pixels,allowed,source.width,source.height,tier,seed,
         monsterSkinBloodIndex(type,0.06f),monsterSkinBloodIndex(type,0.38f),monsterSkinBloodIndex(type,0.69f))) {
        rejectedSkinVariants.insert(variantKey);return source;
    }
    // Rebuild normals from SOURCE art, not the dark stains. Preserve stock
    // eye-glow flags which spriteNormals alone cannot reconstruct.
    auto normals=spriteNormals(source.width,source.height,source.pixels.data());
    if(livingMonsterLump(lump)) {
        char name[9];memcpy(name,lumpinfo[lump].name,8);name[8]=0;
        std::vector<byte> eyes;
        if(!doom_stock_eyes(name,source.width,source.height,source.pixels.data(),eyes))
            eyes=doom_sprite_eyes(source.width,source.height,source.pixels.data(),palette);
        for(size_t i=0;i<eyes.size();++i)if(eyes[i]) {normals[2*i]=255;normals[2*i+1]=(byte)(192+eyes[i]*63/255);}
    }
    Image variant=upload(source.width,source.height,pixels.data(),source.left,source.top,nullptr,normals.data());
    variant.glow=source.glow;variant.glowWeight=source.glowWeight;variant.glowHeight=source.glowHeight;
    auto inserted=images.emplace(variantKey,std::move(variant));
    if(!inserted.second)return source;
    skinPixelsBytes+=bytes;
    key=variantKey;
    return inserted.first->second;
}

namespace {
constexpr std::size_t eyeTextureBudget = 8u * 1024u * 1024u;
constexpr std::size_t eyeRecordLimit = 4096;
// Below the upward-growing acid range (-1900000000) and the other
// generated namespaces. The bounded range also keeps -1-key representable.
constexpr int eyeKeyBase = -2000000000;
std::size_t eyeTextureBytes = 0;
std::map<std::tuple<int, int, int>, int> eyeVariants;

doom_eye_damage::PaintColors eyeColors(int type, const Image &original,
                                      const std::vector<byte> &mask, const byte *palette) {
    std::array<int, 256> nearby{};
    const int w = original.width, h = original.height;
    // Sample opaque flesh within two texels of the authored socket.
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const auto at = (std::size_t)y * w + x;
        if (mask[at] || !original.pixels[at * 2 + 1]) continue;
        const byte index = original.pixels[at * 2];
        const byte *rgb = palette + index * 3;
        const int r = rgb[0], g = rgb[1], b = rgb[2];
        if (r < 24 || r > 200 || r < g + 12 || r < b + 12) continue;
        // Reject the Pain Elemental's red eye ramp and favor brown flesh.
        if (type == MT_PAIN && (g < r / 3 || g <= b)) continue;
        int distance = 3;
        for (int ny = std::max(0, y - 2); ny <= std::min(h - 1, y + 2); ++ny)
            for (int nx = std::max(0, x - 2); nx <= std::min(w - 1, x + 2); ++nx)
                if (mask[(std::size_t)ny * w + nx])
                    distance = std::min(distance, std::abs(nx - x) + std::abs(ny - y));
        nearby[index] += 3 - distance;
    }
    const auto middle = std::max_element(nearby.begin(), nearby.end());
    const bool flesh = *middle > 0;
    const byte *rgb = palette + (middle - nearby.begin()) * 3;
    const auto nearest = [&](float scale) {
        return (byte)doom_decay::closest(palette, rgb[0] * scale, rgb[1] * scale, rgb[2] * scale);
    };
    const bool blood = !bloodPalette().empty();
    const byte dark = blood ? monsterSkinBloodIndex(type, 0.12f) : nearest(0.45f);
    return {flesh ? nearest(0.19f) : dark, flesh ? nearest(0.53f) : dark,
            flesh ? nearest(0.86f) : dark, dark,
            blood ? monsterSkinBloodIndex(type, 0.43f) : dark,
            blood ? monsterSkinBloodIndex(type, 0.62f) : dark};
}
}

static std::map<int,int> bloodyEyeVariants;
Image &bloodySoulImage(int lump,Image &source,int &key) {
    const auto old=bloodyEyeVariants.find(lump);
    if(old!=bloodyEyeVariants.end()){if(!old->second)return source;key=old->second;return images.at(key);}
    if(bloodyEyeVariants.size()>=128)return source;
    const int candidate=-2010000000-int(bloodyEyeVariants.size());
    auto &entry=bloodyEyeVariants.emplace(lump,0).first->second;
    const int w=source.width,h=source.height;
    if(lump<0||w<1||h<1||w>192||h>192||source.pixels.size()!=size_t(w)*h*2||images.count(candidate))return source;
    const int palLump=W_CheckNumForName((char*)"PLAYPAL");
    if(palLump<0||W_LumpLength(palLump)<768)return source;
    const byte *pal=(const byte*)W_CacheLumpNum(palLump,PU_CACHE);
    std::vector<byte> eyes;char name[9];memcpy(name,lumpinfo[lump].name,8);name[8]=0;
    if(std::strncmp(name,"SKUL",4)!=0)return source;
    if(!doom_stock_eyes(name,w,h,source.pixels.data(),eyes))eyes=doom_sprite_eyes(w,h,source.pixels.data(),pal);
    if(eyes.size()!=size_t(w)*h||std::none_of(eyes.begin(),eyes.end(),[](byte v){return v!=0;}))return source;
    // Keep sprite coverage and normals. Select the darkest palette entry, never punch holes.
    int darkest=0;for(int i=1;i<256;++i)if(int(pal[i*3])+pal[i*3+1]+pal[i*3+2]<int(pal[darkest*3])+pal[darkest*3+1]+pal[darkest*3+2])darkest=i;
    auto pixels=source.pixels;for(size_t i=0;i<eyes.size();++i)if(eyes[i]&&pixels[2*i+1])pixels[2*i]=byte(darkest);
    auto normals=spriteNormals(w,h,source.pixels.data());
    Image variant=upload(w,h,pixels.data(),source.left,source.top,nullptr,normals.data());
    variant.glow=source.glow;variant.glowWeight=source.glowWeight;variant.glowHeight=source.glowHeight;
    auto inserted=images.emplace(candidate,std::move(variant));if(!inserted.second)return source;
    entry=key=candidate;return inserted.first->second;
}
void monsterEyeInjuryReset() {
    bloodyEyeVariants.clear();
    eyeVariants.clear();
    eyeTextureBytes = 0;
}

Image &monsterEyeInjuryImage(int type, int lump, const Image &original, Image &source, int &key) {
    if ((type != MT_HEAD && type != MT_PAIN) || lump < 0)
        return source;
    const auto identity = std::make_tuple(type, lump, key);
    const auto found = eyeVariants.find(identity);
    if (found != eyeVariants.end()) {
        if (!found->second) return source;
        key = found->second;
        return images.at(key);
    }
    if (eyeVariants.size() >= eyeRecordLimit) return source;
    const int variantKey = eyeKeyBase - (int)eyeVariants.size();
    auto &record = eyeVariants.emplace(identity, 0).first->second;

    const int w = original.width, h = original.height;
    if (w < 1 || h < 1 || w > 256 || h > 256 || w != source.width || h != source.height ||
        original.left != source.left || original.top != source.top)
        return source;
    const std::size_t count = (std::size_t)w * h;
    if (original.pixels.size() != count * 2 || source.pixels.size() != count * 2)
        return source;
    // Indexed pixels, RGBA8 texture, and the CPU mask used by acid coating.
    const std::size_t bytes = count * 7 + source.emission.size();
    if (bytes > eyeTextureBudget - eyeTextureBytes || images.count(variantKey))
        return source;
    const int paletteLump = W_CheckNumForName((char*)"PLAYPAL");
    if (paletteLump < 0 || W_LumpLength(paletteLump) < 768) return source;
    auto regions = doom_regions::build(type, w, h, original.left, original.top, original.pixels.data());
    if (!regions.stock || regions.eyes.size() != count ||
        std::none_of(regions.eyes.begin(), regions.eyes.end(), [](byte b) { return b != 0; }))
        return source;

    const byte *palette = (const byte*)W_CacheLumpNum(paletteLump, PU_CACHE);
    auto pixels = source.pixels;
    if (!doom_eye_damage::paint(pixels, original.pixels, regions.eyes, w, h,
                               eyeColors(type, original, regions.eyes, palette)))
        return source;
    auto normals = spriteNormals(w, h, original.pixels.data());
    Image variant = upload(w, h, pixels.data(), source.left, source.top,
                           source.emission.empty() ? nullptr : source.emission.data(), normals.data());
    variant.glow = source.glow;
    variant.glowWeight = source.glowWeight;
    variant.glowHeight = source.glowHeight;
    variant.eyeDamageMask = std::move(regions.eyes);
    auto inserted = images.emplace(variantKey, std::move(variant));
    eyeTextureBytes += bytes;
    record = key = variantKey;
    return inserted.first->second;
}

namespace {
std::size_t decayTextureBytes=0,conventionalDecayBytes=0;
std::unordered_set<int> rejectedDecayTextures;
}
bool reserveCorpseDecayBytes(std::size_t bytes) {
    if(bytes>doom_decay::textureBudget-decayTextureBytes)return false;
    decayTextureBytes+=bytes;
    return true;
}
void releaseCorpseDecayBytes(std::size_t bytes) {
    assert(bytes<=decayTextureBytes);
    if(bytes<=decayTextureBytes)decayTextureBytes-=bytes;
}
std::size_t corpseDecayBytesUsed() {return decayTextureBytes;}
void corpseDecayImageReset() {
    releaseCorpseDecayBytes(conventionalDecayBytes);
    conventionalDecayBytes=0;
    rejectedDecayTextures.clear();
}

// Each stage is a shared image, never an allocation per corpse. Work on the
// WAD's currently loaded pixels and PLAYPAL, leaving transparency unchanged.
Image &corpseDecayImage(int lump,Image &source,int stage,int family,int &key) {
    if(stage<1||stage>3||lump<0||lump>20000000||family<0||family>doom_decay::putridGreen)return source;
    // 24 slots per lump keep the dry and putrid palettes separate.
    const int variantKey=-1200000000-24*lump-3*family-stage;
    // The lump bound above also keeps this negative key inside signed int.
    if(rejectedDecayTextures.count(variantKey))return source;
    auto found=images.find(variantKey);
    if(found!=images.end()){key=variantKey;return found->second;}
    if(source.width<1||source.height<1||source.width>256||source.height>256||
       source.pixels.size()!=std::size_t(source.width)*source.height*2) {
        if(rejectedDecayTextures.insert(variantKey).second && M_CheckParm((char*)"-decaydebug"))
            std::fprintf(stderr,"HELLFORGE DECAY: TEXTURE-SKIP lump=%d stage=%d dimensions=%dx%d (unsupported sprite)\n",
                         lump,stage,source.width,source.height);
        return source;
    }
    const std::size_t bytes=std::size_t(source.width)*source.height*6u;
    CorpseDecayReservation reservation(bytes);
    if(!reservation) {
        if(rejectedDecayTextures.insert(variantKey).second && M_CheckParm((char*)"-decaydebug"))
            std::fprintf(stderr,"HELLFORGE DECAY: TEXTURE-SKIP lump=%d stage=%d need=%zu remaining=%zu (budget exceeded)\n",
                         lump,stage,bytes,doom_decay::textureBudget-decayTextureBytes);
        return source;
    }
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    std::vector<byte> pixels;
    if(!doom_decay::paint(pixels,source.pixels,source.width,source.height,palette,stage,family,
                          doom_decay::mix32(unsigned(lump)*0x79b97f4au))) {
        rejectedDecayTextures.insert(variantKey);return source;
    }
    auto normals=spriteNormals(source.width,source.height,source.pixels.data());
    Image variant=upload(source.width,source.height,pixels.data(),source.left,source.top,
                         nullptr,normals.data(),nullptr,false,false);
    if(!variant.texture) {
        if(rejectedDecayTextures.insert(variantKey).second&&M_CheckParm((char*)"-decaydebug"))
            std::fprintf(stderr,"HELLFORGE DECAY: TEXTURE-SKIP lump=%d stage=%d (upload failed)\n",lump,stage);
        return source;
    }
    variant.glow=source.glow;variant.glowWeight=source.glowWeight;variant.glowHeight=source.glowHeight;
    auto added=images.emplace(variantKey,std::move(variant));
    if(!added.second)return source;
    conventionalDecayBytes+=reservation.take();
    if(M_CheckParm((char*)"-decaydebug"))
        std::fprintf(stderr,"HELLFORGE DECAY: TEXTURE built lump=%d stage=%d family=%d dimensions=%dx%d bytes=%zu used=%zu key=%d\n",
                     lump,stage,family,source.width,source.height,bytes,decayTextureBytes,variantKey);
    key=variantKey;return added.first->second;
}

Image *putridCorpseImage(int type,bool green,int &key) {
    const char *name=corpsePutridSprite(type);
    if(!name)return nullptr;
    const int lump=corpseRemnantLump(name);
    if(lump<0)return nullptr;
    auto &source=lumpImage(lump,false);
    auto &variant=corpseDecayImage(lump,source,3,green?doom_decay::putridGreen:doom_decay::putridBrown,key);
    return &source==&variant?nullptr:&variant;
}

static std::array<GpuTextureRef,7> liquidDetailTextures;
static std::array<bool,7> liquidDetailAttempted{};
const GpuTextureRef &liquidDetailMap(unsigned kind) {
    kind&=7u;
    if(kind==0||kind>6)return liquidDetailTextures[0];
    if(!liquidDetailAttempted[kind]) {
        liquidDetailAttempted[kind]=true;
        auto pixels=liquid_detail::build(kind);
        liquidDetailTextures[kind]=gpuCreateTexture(GpuFormat::RGBA8,liquid_detail::size,
            liquid_detail::size,pixels.data(),liquid_detail::size*4,liquid_detail::levels);
    }
    return liquidDetailTextures[kind];
}
void imagesShutdown() {
    liquidDetailTextures={};liquidDetailAttempted={};
    monsterSkinReset();corpseDecayImageReset();monsterEyeInjuryReset();images.clear();
    artworkEmission.clear();artworkBytes=0;
    resetOpticalMasks();
    treeArtwork={};burningWoodBytes=0;
    skyDepthCache={};skyAtmosphereCache.clear();cloudTexture=nullptr;
    resetHDArtwork();
    resetMarsArtwork();
}
} // namespace doom3d
