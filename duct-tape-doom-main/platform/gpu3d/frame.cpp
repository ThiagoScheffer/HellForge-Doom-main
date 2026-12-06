#include "../monster_profile.h"
#include "../game_profile.h"
#include "../wad_probe.h"
#include <stdexcept>
#include <string>
#include <optional>
extern "C" {extern int r_photoactive,r_photodof,r_photostyle;extern float r_photofocus;}
extern "C" int Menu_BrandOpen(void);
extern "C" float I_PhotoFlash(void);
/* One frame: the scene prepared by prepareFrame drawn in passes (liquid and
   glass reflections, depth for the mist, the main view with mist and overlays,
   bloom), then presented with the HUD and the settings panel. */
#include "internal.h"
#include "../infernal_fx.h"
#include "../hud_screen_position.h"
#include "../scene3d/footprint_rules.h"
#include "visor_layout.h"
#include "../performance_trace.h"
extern "C" int Arcade_PodiumRect(float*);
extern "C" int Arcade_MenuOpen(void);
extern "C" int director_view_active;
extern "C" {extern unsigned r_levelserial,g_saveLoadLevelSerial;extern boolean menuactive;}
namespace doom3d {extern GpuTextureRef arcadeRankTexture;}

namespace gpu3d {
// The in-game settings panel: a quad over the whole drawable whose texture
// coordinates place the 640x400 image at a whole-pixel scale in the middle;
// beyond it the clamped border texels dim the view.
static std::vector<Vertex> settingsQuad;
static std::vector<Vertex> unifiedVisorQuad;
static std::vector<Vertex> toastyQuad,romeroQuad,arcadePodiumQuad;
static std::vector<Vertex> arcadeRankQuad;
static float settingsOrigin[2]={},settingsScale=1;
struct alignas(16) PresentUniforms {
    float photo[4];
    float shutter[4];
    float chromatic[4];
    float sceneRect[4];
    float overlayRects[3][4];
    float visor[4],visorFilm[4];
    float visorLiquid[4],visorWetState[4],visorStainPos[4][4],visorStainData[4][4];
    float lensConfig[4],lensSources[doom_lens::slots][4];
};
static_assert(sizeof(PresentUniforms)==528,"Present uniform layout mismatch");

static void present(SDL_GPUCommandBuffer *command,SDL_GPUTexture *target,const FrameView &view,
                    int targetW,int targetH,const std::vector<Vertex>&hud,const std::vector<Vertex>&cross) {
    SDL_GPUColorTargetInfo info={};
    info.texture=target;info.load_op=SDL_GPU_LOADOP_DONT_CARE;info.store_op=SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *pass=SDL_BeginGPURenderPass(command,&info,1,nullptr);
    const bool glowActive=view.optical.glowActive();
    SDL_BindGPUGraphicsPipeline(pass,glowActive?presentGlowPipeline:presentPipeline);
    float hudRect[8]={view.uiX/width,view.uiY/height,view.uiWidth/width,view.uiHeight/height,(settings.hudStyle||(settings.immersiveVisor&&Game_WadKind()==DOOM_WAD_DOOM)||settings.hudLayout!=1)?1.f:0.f,(settings.hudStyle||(settings.immersiveVisor&&Game_WadKind()==DOOM_WAD_DOOM))?1.f:0.f,0,0};
    SDL_PushGPUFragmentUniformData(command,0,hudRect,sizeof(hudRect));
    SDL_PushGPUFragmentUniformData(command,1,&view.camera,sizeof(view.camera));
    PresentUniforms uniforms={
        {(float)r_photoactive,(float)r_photodof,r_photofocus,(float)r_photostyle},
        {I_PhotoFlash(),view.optical.bloomIntensity,view.optical.glowIntensity,0},
        {view.chromaticDisplacement,std::clamp(settings.chromaticAberrationCoverage/100.f,0.f,1.f),1.f,0.f},{},{}
    };
    std::copy_n(view.visor,4,uniforms.visor);std::copy_n(view.visorFilm,4,uniforms.visorFilm);
    std::copy_n(view.visorLiquid,4,uniforms.visorLiquid);
    std::copy_n(view.visorWetState,4,uniforms.visorWetState);
    for(int i=0;i<4;++i){std::copy_n(view.visorStainPos[i],4,uniforms.visorStainPos[i]);std::copy_n(view.visorStainData[i],4,uniforms.visorStainData[i]);}
    if(!visorAtlas)uniforms.visorLiquid[2]=0.f;
    if(view.visorActive&&settings.visorChromatic)uniforms.chromatic[1]=std::min(uniforms.chromatic[1],.35f);
    bool lensActive=false;
    if(lensVisibilityTexture)for(int i=0;i<doom_lens::slots;++i) {
        const auto &p=view.lensSources[i];
        uniforms.lensSources[i][0]=p.x;uniforms.lensSources[i][1]=p.y;
        uniforms.lensSources[i][2]=p.gain;uniforms.lensSources[i][3]=i==0?1.f:0.f;
        lensActive|=p.gain>0.f;
    }
    if(lensActive) {
        uniforms.lensConfig[0]=float(std::clamp(settings.lensFlareStyle,0,2));
        uniforms.lensConfig[1]=std::clamp(settings.lensFlareStreak*.01f,0.f,1.f);
        uniforms.lensConfig[2]=std::clamp(settings.lensFlareGhost*.01f,0.f,1.f);
        uniforms.lensConfig[3]=float(std::clamp(settings.lensFlareSources,1,5));
    }
    if(view.chromaticDisplacement>0.f||glowActive||view.visorActive||lensActive) {
        // Intersect the viewport's covered pixel centers with setView's integer scissor.
        uniforms.sceneRect[0]=std::max((float)(int)view.worldX,std::ceil(view.worldX-0.5f));
        uniforms.sceneRect[1]=std::max((float)(int)view.worldY,std::ceil(view.worldY-0.5f));
        uniforms.sceneRect[2]=std::min((float)((int)view.worldX+(int)view.worldW),std::ceil(view.worldX+view.worldW-0.5f));
        uniforms.sceneRect[3]=std::min((float)((int)view.worldY+(int)view.worldH),std::ceil(view.worldY+view.worldH-0.5f));
        for(int i=0;i<3;++i)
            std::copy_n(view.overlayRects[i],4,uniforms.overlayRects[i]);
    }
    SDL_PushGPUFragmentUniformData(command,2,&uniforms,sizeof(uniforms));
    // A base-level sampler is only a placeholder when optics are disabled.
    auto *haloSampler=opticalSampler?opticalSampler:linearClamp;
    SDL_GPUTextureSamplerBinding samplers[]={
        {colorTexture,linearClamp},{bloomTexture,haloSampler},
        {hudTexture,linearClamp},{paletteLUT,nearestClamp},
        {sampleCount!=SDL_GPU_SAMPLECOUNT_1?sceneDepth:depthTexture,nearestClamp},
        {visorAtlas?visorAtlas:dummyContact,linearClamp},
        {view.optical.bloomActive()?opticalGlowTexture:bloomTexture,
         haloSampler}
    };
    SDL_BindGPUFragmentSamplers(pass,0,samplers,glowActive?7:6);
    SDL_GPUTextureSamplerBinding lens={lensActive?lensVisibilityTexture:dummyContact,nearestClamp};
    SDL_BindGPUFragmentSamplers(pass,glowActive?7:6,&lens,1);
    SDL_DrawGPUPrimitives(pass,3,1,0,0);
    if(view.visorActive){
        const float sx=float(targetW)/width,sy=float(targetH)/height;
        SDL_Rect full{0,0,targetW,targetH};float noVoxel[24]={};
        SDL_PushGPUVertexUniformData(command,0,&view.camera,sizeof(view.camera));
        SDL_PushGPUVertexUniformData(command,1,noVoxel,sizeof(noVoxel));
        // Frame and LEDs are drawn AFTER glass/world postprocessing but BEFORE instruments.
        if(unifiedVisorArt&&!unifiedVisorQuad.empty()){
            setView(pass,0,0,float(targetW),float(targetH),&full);
            SDL_BindGPUGraphicsPipeline(pass,settingsPipeline);
            SDL_GPUTextureSamplerBinding frameArt={gpu(unifiedVisorArt),linearClamp};
            SDL_BindGPUFragmentSamplers(pass,0,&frameArt,1);drawVertices(pass,unifiedVisorQuad);
        }
        setView(pass,0,view.worldY*sy,float(targetW),view.worldH*sy,&full);
        SDL_BindGPUGraphicsPipeline(pass,settingsPipeline);
        SDL_GPUTextureSamplerBinding atlas={hudTexture,nearestClamp};
        SDL_BindGPUFragmentSamplers(pass,0,&atlas,1);drawVertices(pass,hud);
        if(!cross.empty()){
            setView(pass,view.worldX*sx,view.worldY*sy,view.worldW*sx,view.worldH*sy,&full);
            SDL_BindGPUGraphicsPipeline(pass,presentCrossPipeline);drawVertices(pass,cross);
        }
        setView(pass,0,0,float(targetW),float(targetH),&full);
    }
    if(!toastyQuad.empty() && toastyTexture) {
        SDL_BindGPUGraphicsPipeline(pass,settingsPipeline);
        SDL_GPUTextureSamplerBinding portrait={gpu(toastyTexture),linearClamp};
        SDL_BindGPUFragmentSamplers(pass,0,&portrait,1);
        drawVertices(pass,toastyQuad);
    }
    if(!romeroQuad.empty() && romeroTexture) {
        SDL_BindGPUGraphicsPipeline(pass,settingsPipeline);
        SDL_GPUTextureSamplerBinding portrait={gpu(romeroTexture),linearClamp};
        SDL_BindGPUFragmentSamplers(pass,0,&portrait,1);drawVertices(pass,romeroQuad);
    }
    if(!arcadePodiumQuad.empty()&&arcadePodiumTexture){
        SDL_BindGPUGraphicsPipeline(pass,settingsPipeline);
        SDL_GPUTextureSamplerBinding art={gpu(arcadePodiumTexture),linearClamp};
        SDL_BindGPUFragmentSamplers(pass,0,&art,1);drawVertices(pass,arcadePodiumQuad);
    }
    if(!arcadeRankQuad.empty()&&arcadeRankTexture){
        SDL_BindGPUGraphicsPipeline(pass,settingsPipeline);
        SDL_GPUTextureSamplerBinding lettering={gpu(arcadeRankTexture),nearestClamp};
        SDL_BindGPUFragmentSamplers(pass,0,&lettering,1);drawVertices(pass,arcadeRankQuad);
    }
    if(!settingsQuad.empty()) {
        SDL_BindGPUGraphicsPipeline(pass,settingsPipeline);
        SDL_GPUTextureSamplerBinding panel={settingsTexture,nearestClamp};
        SDL_BindGPUFragmentSamplers(pass,0,&panel,1);
        drawVertices(pass,settingsQuad);
    }
    SDL_EndGPURenderPass(pass);
}
static void capture(SDL_GPUCommandBuffer *command,const FrameView &view,int w,int h,
                    const std::vector<Vertex>&hud,const std::vector<Vertex>&cross) {
    SDL_GPUTexture *image=createTexture(swapchainFormat,w,h,SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    SDL_GPUTransferBufferCreateInfo info={SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,(Uint32)(w*h*4),0};
    SDL_GPUTransferBuffer *download=image?SDL_CreateGPUTransferBuffer(device,&info):nullptr;
    if(!download) {
        release(image);SDL_SubmitGPUCommandBuffer(command);
        saveScreenshot(nullptr,0,0,0);return;
    }
    present(command,image,view,w,h,hud,cross);
    SDL_GPUCopyPass *copy=SDL_BeginGPUCopyPass(command);
    SDL_GPUTextureRegion source={};source.texture=image;source.w=(Uint32)w;source.h=(Uint32)h;source.d=1;
    SDL_GPUTextureTransferInfo target={download,0,(Uint32)w,(Uint32)h};
    SDL_DownloadFromGPUTexture(copy,&source,&target);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence=SDL_SubmitGPUCommandBufferAndAcquireFence(command);
    if(fence) {SDL_WaitForGPUFences(device,true,&fence,1);SDL_ReleaseGPUFence(device,fence);}
    std::vector<unsigned> pixels((size_t)w*h);
    memcpy(pixels.data(),SDL_MapGPUTransferBuffer(device,download,false),pixels.size()*4);
    SDL_UnmapGPUTransferBuffer(device,download);
    SDL_ReleaseGPUTransferBuffer(device,download);release(image);
    if(swapchainFormat==SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)
        for(unsigned &p:pixels)p=(p&0xff00ff00u)|((p&0xffu)<<16)|((p>>16)&0xffu);
    saveScreenshot(fence?pixels.data():nullptr,w,h,w*4);
}
std::vector<Vertex> panelQuad(Uint32 drawableWidth,Uint32 drawableHeight,float origin[2],float &scale) {
    float dw=(float)drawableWidth,dh=(float)drawableHeight;
    scale=std::max(1.0f,std::floor(std::min(dw/DOOM_SETTINGS_WIDTH,dh/DOOM_SETTINGS_HEIGHT)));
    float pw=DOOM_SETTINGS_WIDTH*scale,ph=DOOM_SETTINGS_HEIGHT*scale;
    origin[0]=std::floor((dw-pw)/2);origin[1]=std::floor((dh-ph)/2);
    std::vector<Vertex> quad;
    screenQuad(quad,-1,1,2,2,-origin[0]/pw,-origin[1]/ph,(dw-origin[0])/pw,(dh-origin[1])/ph);
    return quad;
}
// Draws the settings panel into image and places it over the drawable.
static void layoutSettingsPanel(Uint32 drawableWidth,Uint32 drawableHeight,std::vector<unsigned> &image) {
    image.assign((size_t)DOOM_SETTINGS_WIDTH*DOOM_SETTINGS_HEIGHT,0);
    I_Render3DSettingsDraw(image.data());
    settingsQuad=panelQuad(drawableWidth,drawableHeight,settingsOrigin,settingsScale);
}
// Mirrors and probes draw the whole map from elsewhere; a depth prepass of
// the opaque batches first, as in the main view, lets each pixel shade once.
static void mirrorPrepass(SDL_GPURenderPass *pass) {
    SDL_BindGPUGraphicsPipeline(pass,reflectPrepassPipeline);
    for(const auto &batch:batches) if(opaqueBatch(batch)) drawVertices(pass,batch.second);
}
// A mirror's render target at the reflection resolution, reallocated when the view changes size.
struct MirrorTarget { SDL_GPUTexture *color=nullptr,*depth=nullptr; int width=0,height=0; };
static MirrorTarget liquidMirror,glassMirror;
static bool glassReflected; // This frame drew a glass reflection.
// Glass probes: per probe a row of six glassProbeSize faces (+x, -x, +y,
// -y, +z, -z; glass.frag reads them the same way), for glassProbeSerial.
static SDL_GPUTexture *probeAtlas,*probeDepth;
static unsigned probeAtlasSerial=~0u;
// The world drawn again at reduced resolution from the mirrored camera,
// clipped to the eye's side of plane (unit normal toward the eye, offset).
// Its sprites: the main view's, or extra in their place.
static void drawMirror(SDL_GPUCommandBuffer *render,const FrameView &view,const Uniforms &mirror,const float plane[4],MirrorTarget &target,
                       const std::map<int,std::vector<Vertex>> *extra=nullptr) {
    int divisor=settings.retroReflections?8:2;
    int rw=std::max(1,(int)(view.worldW/divisor)),rh=std::max(1,(int)(view.worldH/divisor));
    if(!target.color||rw!=target.width||rh!=target.height) {
        release(target.color);release(target.depth);
        target.color=createTexture(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,rw,rh,SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER);
        target.depth=createTexture(depthFormat,rw,rh,SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
        if(!target.color||!target.depth)I_Error((char*)"Could not allocate reflection targets");
        target.width=rw;target.height=rh;
    }
    SDL_GPUColorTargetInfo color={};
    color.texture=target.color;color.load_op=SDL_GPU_LOADOP_CLEAR;color.store_op=SDL_GPU_STOREOP_STORE;
    color.clear_color={0.025f,0.025f,0.03f,1};
    SDL_GPUDepthStencilTargetInfo depth={};
    depth.texture=target.depth;depth.clear_depth=1;depth.load_op=SDL_GPU_LOADOP_CLEAR;depth.store_op=SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op=SDL_GPU_LOADOP_DONT_CARE;depth.stencil_store_op=SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *pass=SDL_BeginGPURenderPass(render,&color,1,&depth);
    pushWorldUniforms(render,mirror);
    SDL_PushGPUVertexUniformData(render,1,plane,4*sizeof(float));
    mirrorPrepass(pass);
    drawWorld(render,pass,reflectOpaquePipeline,reflectSkySurfacePipeline,reflectSkyPipeline,reflectWorldPipeline,nullptr,nullptr,nullptr,!extra);
    if(extra) {
        SDL_BindGPUGraphicsPipeline(pass,reflectWorldPipeline);bindWorld(pass,nullptr);
        for(const auto &batch:*extra) if(!batch.second.empty()) {bindSurface(render,pass,batch.first,3);drawVertices(pass,batch.second);}
        drawVoxels(render,pass,voxelMirrorDraws,true);
    }
    SDL_EndGPURenderPass(pass);
}
// Liquid reflections: the camera mirrored at the liquid height, clipped to
// above the surface. Its alpha holds how near each point is to the surface
// along the mirrored ray; the mirror pass is flagged by water = (plane, 0, 0, 1).
static void drawReflection(SDL_GPUCommandBuffer *render,const FrameView &view,Uniforms &camera) {
    camera.water[2]=camera.water[3]=0;
    if(!worldPending||!reflectionActive)return;
    Uniforms mirror=camera;
    mirror.eye[2]=2*reflectionPlane-camera.eye[2];mirror.forward[2]=-camera.forward[2];mirror.up[2]=-camera.up[2];
    mirror.water[0]=reflectionPlane;mirror.water[3]=1;
    float plane[4]={0,0,1,reflectionPlane};
    drawMirror(render,view,mirror,plane,liquidMirror);
    camera.water[0]=view.worldX;camera.water[1]=view.worldY;camera.water[2]=1/view.worldW;camera.water[3]=1/view.worldH;
}
// Glass probes: each probe in glassCaptures drawn six times into its row of
// the atlas, a 90-degree view per cube face from the probe. Only the map,
// as its bakes light it: no sprites, no dynamic lights (they would freeze
// in the glass), no fog and no eye adaptation.
static void captureGlassProbes(SDL_GPUCommandBuffer *render,const Uniforms &camera) {
    if(!worldPending)return;
    if(!settings.glassReflections){release(probeAtlas);release(probeDepth);probeAtlasSerial=~0u;return;}
    if(probeAtlasSerial!=glassProbeSerial) {
        release(probeAtlas);release(probeDepth);probeAtlasSerial=glassProbeSerial;
    }
    if(glassCaptures.empty())return;
    if(!probeAtlas) {
        if(!glassProbes.empty()) {
            int w=6*glassProbeSize,h=(int)glassProbes.size()*glassProbeSize;
            probeAtlas=createTexture(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER);
            probeDepth=createTexture(depthFormat,w,h,SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
            if(!probeAtlas||!probeDepth)I_Error((char*)"Could not allocate the glass probe atlas");
        }
    }
    if(glassCaptures.empty()||!probeAtlas)return;
    static const float faces[6][2][3]={{{1,0,0},{0,0,1}},{{-1,0,0},{0,0,1}},{{0,1,0},{0,0,1}},{{0,-1,0},{0,0,1}},{{0,0,1},{0,1,0}},{{0,0,-1},{0,1,0}}};
    SDL_GPUColorTargetInfo color={};
    color.texture=probeAtlas;color.load_op=SDL_GPU_LOADOP_LOAD;color.store_op=SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo depth={};
    depth.texture=probeDepth;depth.clear_depth=1;depth.load_op=SDL_GPU_LOADOP_CLEAR;depth.store_op=SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op=SDL_GPU_LOADOP_DONT_CARE;depth.stencil_store_op=SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *pass=SDL_BeginGPURenderPass(render,&color,1,&depth);
    static const FlashSet noFlashes;static const FogLights noFog;
    const float noClip[4]={0,0,0,-1e9f};
    for(int index:glassCaptures) {
        const GlassProbe &probe=glassProbes[index];
        for(int face=0;face<6;++face) {
            Uniforms view=camera;
            const float *f=faces[face][0],*u=faces[face][1];
            for(int i=0;i<3;++i) {view.eye[i]=probe.at[i];view.forward[i]=f[i];view.up[i]=u[i];}
            view.right[0]=f[1]*u[2]-f[2]*u[1];view.right[1]=f[2]*u[0]-f[0]*u[2];view.right[2]=f[0]*u[1]-f[1]*u[0];
            view.projection[0]=view.projection[1]=1;
            for(float &w:view.water)w=0;
            view.materials[2]=0;view.fx[0]=1;view.fx2[0]=glassProbeSize/200.0f;
            setView(pass,(float)(face*glassProbeSize),(float)(index*glassProbeSize),(float)glassProbeSize,(float)glassProbeSize);
            pushWorldUniforms(render,view);
            SDL_PushGPUFragmentUniformData(render,1,&noFlashes,sizeof(noFlashes));
            SDL_PushGPUFragmentUniformData(render,2,&noFog,sizeof(noFog));
            SDL_PushGPUVertexUniformData(render,1,noClip,sizeof(noClip));
            mirrorPrepass(pass);
            drawWorld(render,pass,reflectOpaquePipeline,reflectSkySurfacePipeline,reflectSkyPipeline,reflectWorldPipeline,nullptr,nullptr,nullptr,false);
        }
    }
    SDL_EndGPURenderPass(pass);
}
// Glass reflections: the camera and its axes mirrored across the chosen
// window's upright plane (glassMirrorPlane), so each point of the mirrored
// view lands where its reflection shows on the pane and glass.frag reads it
// at its own screen position. water stays 0: nothing in it is a liquid
// mirror. Its sprites are its own (mirrorBatches), the player's included.
static bool drawGlassReflection(SDL_GPUCommandBuffer *render,const FrameView &view,const Uniforms &camera) {
    if(!worldPending||!glassMirrorActive)return false;
    const float *n=glassMirrorPlane;
    Uniforms mirror=camera;
    float side=n[0]*camera.eye[0]+n[1]*camera.eye[1]-n[3];
    mirror.eye[0]-=2*side*n[0];mirror.eye[1]-=2*side*n[1];
    for(float *axis:{mirror.forward,mirror.right,mirror.up}) {
        float along=n[0]*axis[0]+n[1]*axis[1];
        axis[0]-=2*along*n[0];axis[1]-=2*along*n[1];
    }
    for(float &w:mirror.water)w=0;
    drawMirror(render,view,mirror,n,glassMirror,&mirrorBatches);
    return true;
}
// Soft mist needs single-sample scene depth; under MSAA a depth-only prepass supplies it.
static void drawMistDepth(SDL_GPUCommandBuffer *render,const FrameView &view,const Uniforms &camera) {
    SDL_GPUDepthStencilTargetInfo depth={};
    depth.texture=sceneDepth;depth.clear_depth=1;depth.load_op=SDL_GPU_LOADOP_CLEAR;depth.store_op=SDL_GPU_STOREOP_STORE;
    depth.stencil_load_op=SDL_GPU_LOADOP_DONT_CARE;depth.stencil_store_op=SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *pass=SDL_BeginGPURenderPass(render,nullptr,0,&depth);
    setView(pass,view.worldX,view.worldY,view.worldW,view.worldH);
    SDL_BindGPUGraphicsPipeline(pass,depthPipeline);
    SDL_PushGPUVertexUniformData(render,0,&camera,sizeof(camera));
    for(const auto &batch:batches) if(!batch.second.empty()) {bindImage(pass,images.at(batch.first).texture,nearestClamp);drawVertices(pass,batch.second);}
    drawVoxels(render,pass,voxelDraws,false,true);
    SDL_GPUTextureSamplerBinding solid={solidTexel,nearestClamp};
    SDL_BindGPUFragmentSamplers(pass,0,&solid,1);drawVertices(pass,skyVertices);for(const auto &sky:transferredSkies)drawVertices(pass,sky.second);
    SDL_EndGPURenderPass(pass);
}
// The world, its shadows, decals, particles and heat haze.
static const Image &batchImage(int key,const char *group) {
    auto found=images.find(key);
    if(found==images.end())throw std::runtime_error(std::string("Missing image ")+std::to_string(key)+" in nonempty "+group+" batch after level "+std::to_string(r_levelserial));
    return found->second;
}
static void drawScene(SDL_GPUCommandBuffer *render,SDL_GPURenderPass *pass,const FrameView &view,const Uniforms &camera) {
    setView(pass,view.worldX,view.worldY,view.worldW,view.worldH);
    // Only fully covered textures use early depth writes. Cutouts and
    // sprites retain discard-aware shading after the sky background.
    // The whole map is drawn each frame in texture order, so without a
    // depth prepass hidden walls and floors would run the full lighting
    // before nearer ones cover them; with it each pixel shades once.
    SDL_BindGPUGraphicsPipeline(pass,prepassPipeline);
    for(const auto &batch:batches) if(opaqueBatch(batch)) drawVertices(pass,batch.second);
    drawWorld(render,pass,opaquePipeline,skySurfacePipeline,skyPipeline,worldPipeline,camera.water[2]>0?liquidMirror.color:nullptr,
              coveragePipeline,cutoutPipeline);
    // The completed world depth hides shadows behind walls and enemies.
    SDL_BindGPUGraphicsPipeline(pass,shadowPipeline);
    for(const auto &batch:shadowBatches) {if(batch.second.empty())continue;bindImage(pass,batchImage(-1-batch.first,"shadow").texture,linearClamp);drawVertices(pass,batch.second);}
    SDL_BindGPUGraphicsPipeline(pass,decalPipeline);
    for(const auto &batch:decalBatches) {if(batch.second.empty())continue;bindImage(pass,batchImage(-1-batch.first,"decal").texture,linearClamp);drawVertices(pass,batch.second);}
    SDL_BindGPUGraphicsPipeline(pass,particlePipeline);drawVertices(pass,particleVertices);
    SDL_BindGPUGraphicsPipeline(pass,decalPipeline);
    for(const auto &batch:effectBatches) {if(batch.second.empty())continue;bindImage(pass,batchImage(-1-batch.first,"effect").texture,linearClamp);drawVertices(pass,batch.second);}
    SDL_BindGPUGraphicsPipeline(pass,effectAddPipeline);
    for(const auto &batch:effectAddBatches) {if(batch.second.empty())continue;bindImage(pass,batchImage(-1-batch.first,"additive effect").texture,linearClamp);drawVertices(pass,batch.second);}
    SDL_BindGPUGraphicsPipeline(pass,crestPipeline);drawVertices(pass,crestVertices);
    // Window glass over everything behind it, shards included; it writes no depth.
    if(!glassVertices.empty()) {
        SDL_BindGPUGraphicsPipeline(pass,glassPipeline);
        SDL_GPUTextureSamplerBinding images[]={{gpu(wallImage(skytexture).texture),linearRepeat},{paletteTexture,nearestClamp},
                                              {glassReflected?glassMirror.color:paletteTexture,nearestClamp},
                                              {probeAtlas?probeAtlas:paletteTexture,nearestClamp}};
        SDL_BindGPUFragmentSamplers(pass,0,images,4);bindLightBlockers(pass);
        // Where the mirrored view sits on screen (z is 0 without a
        // reflection), the probe face size and the mirror's fade-in, then each
        // probe's point and box.
        static std::vector<std::array<float,4>> mirror(2+3*maxGlassProbes);
        mirror[0]={view.worldX,view.worldY,glassReflected?1/view.worldW:0,1/view.worldH};
        mirror[1]={(float)glassProbeSize,glassMirrorFade,(float)glassMaterialBase,0};
        for(size_t i=0;i<glassProbes.size();++i) {
            const GlassProbe &p=glassProbes[i];
            mirror[2+3*i]={p.at[0],p.at[1],p.at[2],0};mirror[3+3*i]={p.low[0],p.low[1],p.low[2],0};mirror[4+3*i]={p.high[0],p.high[1],p.high[2],0};
        }
        SDL_PushGPUFragmentUniformData(render,3,mirror.data(),(Uint32)(mirror.size()*sizeof(mirror[0])));
        drawVertices(pass,glassVertices);
    }
    // Hot air marks the color target's alpha for the shimmer in present.
    if(!heatVertices.empty()) {SDL_BindGPUGraphicsPipeline(pass,heatPipeline);drawVertices(pass,heatVertices);}
}
// Soft mist and sunbeams over the finished scene, against its depth.
static void drawMistPass(SDL_GPUCommandBuffer *render,SDL_GPURenderPass *pass,const Uniforms &camera,bool msaa) {
    SDL_BindGPUGraphicsPipeline(pass,mistPipeline);
    SDL_PushGPUVertexUniformData(render,0,&camera,sizeof(camera));
    SDL_PushGPUFragmentUniformData(render,0,&camera,sizeof(camera));
    SDL_GPUTextureSamplerBinding mist[]={{gpu(cloudTexture),linearRepeat},{msaa?sceneDepth:depthTexture,nearestClamp}};
    SDL_BindGPUFragmentSamplers(pass,0,mist,2);
    drawVertices(pass,mistVertices);
    if(!shaftVertices.empty()) {
        SDL_BindGPUGraphicsPipeline(pass,shaftPipeline);SDL_BindGPUFragmentSamplers(pass,0,mist,2);
        drawVertices(pass,shaftVertices);
    }
}
// The scene with mist and the overlays on top, into colorTexture.
static void drawMainView(SDL_GPUCommandBuffer *render,const FrameView &view,const Uniforms &camera,bool drawMist,bool msaa,
                  const std::vector<SpriteDraw> &weapons,const std::vector<Vertex> &hud,const std::vector<Vertex> &cross) {
    SDL_GPUColorTargetInfo color={};
    color.texture=msaa?multisampleTexture:colorTexture;color.clear_color={0.025f,0.025f,0.03f,1};
    color.load_op=SDL_GPU_LOADOP_CLEAR;
    color.store_op=msaa&&!drawMist?SDL_GPU_STOREOP_RESOLVE:SDL_GPU_STOREOP_STORE;
    color.resolve_texture=msaa&&!drawMist?colorTexture:nullptr;
    SDL_GPUDepthStencilTargetInfo depth={};
    depth.texture=depthTexture;depth.clear_depth=1;depth.load_op=SDL_GPU_LOADOP_CLEAR;
    depth.store_op=(drawMist||r_photoactive)&&!msaa?SDL_GPU_STOREOP_STORE:SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op=SDL_GPU_LOADOP_DONT_CARE;depth.stencil_store_op=SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *pass=SDL_BeginGPURenderPass(render,&color,1,&depth);
    pushWorldUniforms(render,camera);
    if(worldPending)drawScene(render,pass,view,camera);
    if(drawMist) {
        SDL_EndGPURenderPass(pass);
        color.load_op=SDL_GPU_LOADOP_LOAD;
        color.store_op=msaa?SDL_GPU_STOREOP_RESOLVE:SDL_GPU_STOREOP_STORE;
        color.resolve_texture=msaa?colorTexture:nullptr;
        pass=SDL_BeginGPURenderPass(render,&color,1,nullptr);
        setView(pass,view.worldX,view.worldY,view.worldW,view.worldH);
        drawMistPass(render,pass,camera,msaa);
        pushWorldUniforms(render,camera);
    }
    static const std::vector<Vertex> emptyOverlay;
    drawOverlays(render,pass,view,weapons,view.visorActive?emptyOverlay:hud,view.visorActive?emptyOverlay:cross,!drawMist);
    SDL_EndGPURenderPass(pass);
}
// Each signal is depth tested at half resolution, then filtered through the same scratch targets.
static void drawOptical(SDL_GPUCommandBuffer *render,const FrameView &view,const std::vector<SpriteDraw> &weapons,
                        SDL_GPUTexture *output,bool broadGlow,bool lensMask=false) {
    Uniforms camera=view.camera;
    if(lensMask){camera.equipmentVision[2]=-1.f;if(view.lensSources[0].gain<=0.f)camera.fx2[3]=0.f;}
    auto *extraction=broadGlow?opticalGlowPipeline:emissionPipeline;
    int bw=std::max(1,width/2),bh=std::max(1,height/2);
    float sx=(float)bw/width,sy=(float)bh/height;
    SDL_GPUColorTargetInfo glow={};
    glow.texture=emissionTexture;glow.load_op=SDL_GPU_LOADOP_CLEAR;glow.store_op=SDL_GPU_STOREOP_STORE;glow.clear_color={0,0,0,0}; // Alpha is the isolated solar veiling signal.
    SDL_GPUDepthStencilTargetInfo glowDepth={};
    glowDepth.texture=emissionDepth;glowDepth.clear_depth=1;glowDepth.load_op=SDL_GPU_LOADOP_CLEAR;
    glowDepth.store_op=SDL_GPU_STOREOP_DONT_CARE;glowDepth.stencil_load_op=SDL_GPU_LOADOP_DONT_CARE;glowDepth.stencil_store_op=SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *glowPass=SDL_BeginGPURenderPass(render,&glow,1,&glowDepth);
    SDL_Rect area={0,0,bw,bh};
    if(lensMask) {
        // Restrict fragment work to the bounding rectangle of active probes.
        // The viewport remains unchanged so projection and sky rays match.
        int left=bw,top=bh,right=0,bottom=0;
        for(const auto &p:view.lensSources)if(p.gain>0.f) {
            const float x=(view.worldX+p.x*view.worldW)*sx,y=(view.worldY+p.y*view.worldH)*sy;
            const float n=p.sprite||p.depth>0.f?2.f:1.f;
            const float dx=n*p.stepX*view.worldW*sx+2,dy=n*p.stepY*view.worldH*sy+2;
            left=std::min(left,std::max(0,int(std::floor(x-dx))));
            top=std::min(top,std::max(0,int(std::floor(y-dy))));
            right=std::max(right,std::min(bw,int(std::ceil(x+dx))));
            bottom=std::max(bottom,std::min(bh,int(std::ceil(y+dy))));
        }
        area={left,top,std::max(0,right-left),std::max(0,bottom-top)};
    }
    setView(glowPass,view.worldX*sx,view.worldY*sy,view.worldW*sx,view.worldH*sy,&area);
    SDL_BindGPUGraphicsPipeline(glowPass,extraction);
    SDL_PushGPUVertexUniformData(render,0,&camera,sizeof(camera));
    SDL_GPUTextureSamplerBinding palette={paletteTexture,nearestClamp};
    SDL_BindGPUFragmentSamplers(glowPass,1,&palette,1);
    bindEmissionEdges(render,glowPass,camera);
    for(const auto &batch:batches) if(!batch.second.empty()&&(!lensMask||!footprint::blendedBatch(batch.first))) {
        bindSurface(render,glowPass,batch.first,0,false,broadGlow,lensMask);drawVertices(glowPass,batch.second);
    }
    drawVoxels(render,glowPass,voxelDraws,false,false,true,broadGlow,lensMask);
    // The sky hides glow behind it: a covered texel with no emission.
    SDL_GPUTextureSamplerBinding solid={solidTexel,nearestClamp};
    SDL_BindGPUFragmentSamplers(glowPass,0,&solid,1);SDL_BindGPUFragmentSamplers(glowPass,2,&solid,1);
    float noBlend[8]={};SDL_PushGPUFragmentUniformData(render,0,noBlend,(broadGlow?8:4)*sizeof(float));
    if(broadGlow)bindOpticalMasks(glowPass,nullptr,nullptr);
    if(drawSkyOptical(render,glowPass,camera,broadGlow,lensMask)) {
        SDL_BindGPUGraphicsPipeline(glowPass,extraction);
        SDL_BindGPUFragmentSamplers(glowPass,1,&palette,1);
        bindEmissionEdges(render,glowPass,camera);
        SDL_PushGPUFragmentUniformData(render,0,noBlend,(broadGlow?8:4)*sizeof(float));
        if(broadGlow)bindOpticalMasks(glowPass,nullptr,nullptr);
    } else {
        drawVertices(glowPass,skyVertices);for(const auto &sky:transferredSkies)drawVertices(glowPass,sky.second);
    }
    // Use the completed world depth to keep rubble emission behind intact
    // walls. Reuse the existing HDR blur, with no extra full-screen pass.
    if(!lensMask&&!broadGlow&&!rubbleEmissionVertices.empty()){
        SDL_BindGPUGraphicsPipeline(glowPass,rubbleEmissionPipeline);
        drawVertices(glowPass,rubbleEmissionVertices);
        SDL_BindGPUGraphicsPipeline(glowPass,emissionPipeline);
    }
    if(!lensMask&&!infernalEmissionVertices.empty()){
        SDL_BindGPUGraphicsPipeline(glowPass,infernalEmissionPipeline);
        bindImage(glowPass,batchImage(-1-doom_infernal_fx::atlasKey,"infernal emission").texture,linearClamp);
        drawVertices(glowPass,infernalEmissionVertices);
        SDL_BindGPUGraphicsPipeline(glowPass,extraction);
        // Restore the palette slot before the existing weapon extraction.
        SDL_BindGPUFragmentSamplers(glowPass,1,&palette,1);
    }
    // The weapon hides glow behind it too; it is drawn over the view in
    // the HUD's frame, so the glow from lamps behind it would otherwise
    // show through it.
    if(!weapons.empty()) {
        setView(glowPass,0,view.uiY*sy,width*sx,view.uiHeight*sy,&area);
        for(const auto &draw:weapons) {
            if(lensMask&&draw.additive)continue;
            if(broadGlow) {
                if(draw.vertices.empty())continue;
                const bool emissive=draw.vertices.front().mode&(MODE_OPTICAL_GLOW_SOURCE|MODE_WEAPON_EMISSION);
                if(draw.additive&&!emissive)continue;
                SDL_BindGPUGraphicsPipeline(glowPass,draw.additive?opticalGlowAddPipeline:extraction);
                noBlend[7]=draw.additive;
                SDL_PushGPUFragmentUniformData(render,0,noBlend,sizeof(noBlend));
                bindOpticalMasks(glowPass,draw.image,nullptr);
            }
            SDL_GPUTextureSamplerBinding image[]={{gpu(draw.image->texture),nearestClamp},{paletteTexture,nearestClamp},{gpu(draw.image->texture),nearestClamp}};
            SDL_BindGPUFragmentSamplers(glowPass,0,image,3);drawVertices(glowPass,draw.vertices);
        }
    }
    SDL_EndGPURenderPass(glowPass);
    if(lensMask)return; // The compact reduction uses the unfiltered source mask.
    // Fine emissive creases need a continuous prefilter before the wide halo.
    // Only pay for it while rubble heat is visible.
    const int blurPasses=broadGlow||rubbleEmissionVertices.empty()?2:6;
    for(int pass=0;pass<blurPasses;++pass) {
        int axis=pass&1;
        SDL_GPUColorTargetInfo blur={};
        blur.texture=axis?output:bloomScratch;blur.load_op=SDL_GPU_LOADOP_DONT_CARE;blur.store_op=SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass *blurPass=SDL_BeginGPURenderPass(render,&blur,1,nullptr);
        SDL_BindGPUGraphicsPipeline(blurPass,blurPipeline);
        SDL_GPUTextureSamplerBinding source={axis?bloomScratch:(pass?output:emissionTexture),linearClamp};
        SDL_BindGPUFragmentSamplers(blurPass,0,&source,1);
        // Pair adjacent texels with linear sampling. Scale the weights with
        // resolution while keeping the taps contiguous to avoid repeated edges.
        float sigma=std::clamp(axis?bh*0.009f:bw*0.0056f,1.0f,2.2f);
        if(blurPasses>2&&pass<4)sigma=pass<2?1.0f:1.6f;
        float falloff=-0.5f/(sigma*sigma);
        float w1=std::exp(falloff),w2=std::exp(4*falloff);
        float w3=std::exp(9*falloff),w4=std::exp(16*falloff);
        float inner=w1+w2,outer=w3+w4,total=1+2*(inner+outer);
        float kernel[8]={axis?0.f:1.f/bw,axis?1.f/bh:0.f,1+w2/inner,3+w4/outer,
                         1/total,inner/total,outer/total,0};
        SDL_PushGPUFragmentUniformData(render,0,kernel,sizeof(kernel));
        SDL_DrawGPUPrimitives(blurPass,3,1,0,0);
        SDL_EndGPURenderPass(blurPass);
    }
    SDL_GenerateMipmapsForGPUTexture(render,output);
}
// Reuse the optical scratch texture/depth after normal Bloom and Glow are
// finished. Only thirteen RGBA16F texels survive for the final compositor.
static void drawLensVisibility(SDL_GPUCommandBuffer *render,FrameView &view,const std::vector<SpriteDraw> &weapons) {
    bool active=false;for(const auto &p:view.lensSources)active|=p.gain>0.f;
    if(!active)return;
    auto *target=lensVisibilityOutput();
    if(!target){view.lensSources={};return;}
    if(!opticalGlowPipeline) {
        // Solar extraction remains available on backends lacking the optional
        // sprite-mask shader. Do not silently use an unbound mask resource.
        static bool warned=false;if(!warned){warned=true;fprintf(stderr,"Lens Flare: emissive source extraction unavailable on this GPU.\n");}
        for(int i=1;i<doom_lens::slots;++i)view.lensSources[i]={};
        if(view.lensSources[0].gain<=0.f)return;
    }
    drawOptical(render,view,weapons,nullptr,opticalGlowPipeline!=nullptr,true);
    SDL_GPUColorTargetInfo info={};info.texture=target;info.load_op=SDL_GPU_LOADOP_CLEAR;
    info.store_op=SDL_GPU_STOREOP_STORE;info.clear_color={0,0,0,0};
    SDL_GPURenderPass *pass=SDL_BeginGPURenderPass(render,&info,1,nullptr);
    SDL_BindGPUGraphicsPipeline(pass,blurPipeline);
    SDL_GPUTextureSamplerBinding source={emissionTexture,nearestClamp};
    SDL_BindGPUFragmentSamplers(pass,0,&source,1);
    for(int i=0;i<doom_lens::slots;++i) {
        const auto &p=view.lensSources[i];if(p.gain<=0.f)continue;
        const SDL_Rect clip={i,0,1,1};setView(pass,float(i),0,1,1,&clip);
        const float kernel[8]={(view.worldX+p.x*view.worldW)/width,(view.worldY+p.y*view.worldH)/height,
            p.stepX*view.worldW/width,p.stepY*view.worldH/height,p.depth,
            (p.sprite?-1.f:1.f)*std::clamp(p.depth*.015f,5.f,12.f),0.f,-1.f};
        SDL_PushGPUFragmentUniformData(render,0,kernel,sizeof(kernel));
        SDL_DrawGPUPrimitives(pass,3,1,0,0);
    }
    SDL_EndGPURenderPass(pass);
}
// Profiling: submits the scene's own command buffer and times it.
static void submitProfiled(SDL_GPUCommandBuffer *render,uint64_t frameStart) {
    flushUploads();
    uint64_t submit=SDL_GetTicksNS();
    SDL_GPUFence *fence=SDL_SubmitGPUCommandBufferAndAcquireFence(render);
    if(!fence) I_Error((char*)"GPU rendering failed: %s",SDL_GetError());
    SDL_WaitForGPUFences(device,true,&fence,1);SDL_ReleaseGPUFence(device,fence);
    uint64_t done=SDL_GetTicksNS();
    profile.frame.cpuMs=(submit-frameStart)/1e6;profile.frame.gpuMs=(done-submit)/1e6;
}
void releaseReflection() {
    for(MirrorTarget *t:{&liquidMirror,&glassMirror}) {release(t->color);release(t->depth);t->width=t->height=0;}
    release(probeAtlas);release(probeDepth);probeAtlasSerial=~0u;
}
} // namespace gpu3d

using namespace gpu3d;
void I_Render3DPresent(const unsigned *pixels,const unsigned *palette) {
    MP_AUTO(MP_RENDER);
    HFPerfScope hf_renderer(HFPerf_Renderer);
    const bool hotspot=settings.accelerated&&settings.performanceTrace&&!profile.enabled;
    std::optional<performance::Frame> sample;
    static uint64_t lastHotspotEnd=0;
    const uint64_t hotspotBegin=hotspot?SDL_GetTicksNS():0;
    if(hotspot)sample.emplace();
    else lastHotspotEnd=0;
    auto elapsed=[](uint64_t start){return float((SDL_GetTicksNS()-start)/1e6);};
    const bool allFrames=M_CheckParm((char*)"-profileallframes")!=0;
    const bool trace=allFrames||M_CheckParm((char*)"-profilespikes")!=0;
    static uint64_t previousEnd=0;
    uint64_t begin=trace?SDL_GetTicksNS():0,mark=begin;
    double stages[5]={};
    auto stage=[&](int n){if(trace){auto now=SDL_GetTicksNS();stages[n]=(now-mark)/1e6;mark=now;}};
    const auto previousSamples=sampleCount;
    applySampleCount();
    if(sample&&previousSamples!=sampleCount) {
        sample->state|=performance::Targets;
        sample->targets=elapsed(hotspotBegin);
    }
    // A new level's build and bakes run first, with the loading screen up.
    if(loadPending()) {
        const uint64_t loadStart=hotspot?SDL_GetTicksNS():0;
        int w=width,h=height;
        if(!colorTexture) {
            int pw=1,ph=1;SDL_GetWindowSizeInPixels(gameWindow,&pw,&ph);
            w=std::max(1,pw*settings.scale/100);h=std::max(1,ph*settings.scale/100);
        }
        runLoading(w,h,showLoading);
        if(sample) {
            sample->loading=elapsed(loadStart);
            sample->state|=performance::Loading;
        }
    }
    const uint64_t hf_command=HFPerf_Begin(HFPerf_GpuWait);
    SDL_GPUCommandBuffer *command=SDL_AcquireGPUCommandBuffer(device);
    HFPerf_End(hf_command);
    if(!command) {
        if(sample)performance::boundary(SDL_GetTicksNS(),"command_buffer_unavailable");
        fprintf(stderr,"GPU command buffer: %s\n",SDL_GetError());return;
    }
    SDL_GPUTexture *swapchain=nullptr;Uint32 drawableWidth=0,drawableHeight=0;
    // A hidden window (render checks) has no swapchain: the frame is drawn for capture() alone.
    const auto windowFlags=SDL_GetWindowFlags(gameWindow);
    const uint64_t acquireStart=hotspot?SDL_GetTicksNS():0;
    if(windowFlags&SDL_WINDOW_HIDDEN) {
        int pw=1,ph=1;SDL_GetWindowSizeInPixels(gameWindow,&pw,&ph);drawableWidth=(Uint32)pw;drawableHeight=(Uint32)ph;
    }
    else {
        const uint64_t hf_wait=HFPerf_Begin(HFPerf_GpuWait);
        const bool acquired=SDL_WaitAndAcquireGPUSwapchainTexture(command,gameWindow,&swapchain,&drawableWidth,&drawableHeight);
        HFPerf_End(hf_wait);
        if(!acquired||!swapchain) {
            flushUploads();SDL_SubmitGPUCommandBuffer(command);
            if(sample){performance::boundary(SDL_GetTicksNS(),
                (windowFlags&SDL_WINDOW_INPUT_FOCUS)?"swapchain_unavailable":"focus_or_swapchain_lost");lastHotspotEnd=0;}
            return;
        }
    }
    uint64_t frameStart=SDL_GetTicksNS();
    stage(0);
    int w=std::max(1,(int)drawableWidth*settings.scale/100),h=std::max(1,(int)drawableHeight*settings.scale/100);
    float allocationMs=0;
    if(w!=width||h!=height||!colorTexture) {
        const uint64_t allocationStart=hotspot?SDL_GetTicksNS():0;
        width=w;height=h;allocateTargets(w,h);
        fprintf(stderr,"GPU resolution: %dx%d (display %ux%u, %d%%).\n",w,h,drawableWidth,drawableHeight,settings.scale);
        if(sample) {
            allocationMs=elapsed(allocationStart);
            sample->targets+=allocationMs;
            sample->state|=performance::Targets;
        }
    }
    if(!paletteLUT||((settings.palette||(settings.reflections&&settings.retroReflections))&&worldPending))updatePaletteLUT(palette);
    std::vector<unsigned> overlay=hudPixels(pixels,w,h);
    FrameView view=prepareFrame(w,h,sample?&*sample:nullptr);Uniforms &camera=view.camera;
    // Keep the world renderer usable if the optional optical sampler fails.
    // Clear the shader mode as well as the CPU policy: no stale mip reads.
    if(!opticalSampler) {view.optical={};camera.materials[1]=0.f;}
    SDL_GPUTexture *glowOutput=view.optical.glowActive()?opticalGlowOutput(view.optical.bloomActive()):nullptr;
    if(!glowOutput)view.optical.glowIntensity=0.f;
    stage(1);
    const bool drawMist=(!mistVertices.empty()||!shaftVertices.empty())&&
        !(profile.enabled&&(profile.skip&I_RENDER3D_SKIP_MIST_DRAW));
    bool msaa=sampleCount!=SDL_GPU_SAMPLECOUNT_1;
    if(profile.enabled) {
        profile.frame.msaaSamples=1<<(int)sampleCount;
        profile.frame.renderWidth=w;profile.frame.renderHeight=h;
        profile.frame.renderScale=settings.scale;
        profile.frame.photoActive=r_photoactive;
    }
    // Transient quads join the frame upload; textures created while drawing
    // go through the upload command buffer, which is submitted first.
    std::vector<SpriteDraw> weapons;if(worldPending&&!director_view_active)weapons=weaponDraws(camera);
    // Keep the original weapon scale, but allow its artwork outside the 4:3
    // UI rectangle. A full scissor alone cannot undo clip-space clipping.
    for(auto &draw:weapons)for(auto &v:draw.vertices)
        v.x=(v.x*view.uiWidth+2*view.uiX+view.uiWidth-width)/width;
    std::vector<Vertex> hud;screenQuad(hud,-1,1,2,2,0,0,1,1.f/3);
    // Separate HUD atlas layer: dock side panels to widescreen edges without
    // stretching lettering or shifting menus, notices, or the weapon wheel.
    const bool instrumentLayout=settings.hudStyle||(settings.immersiveVisor&&Game_WadKind()==DOOM_WAD_DOOM);
    const float edges[]={0,instrumentLayout?105.f:136.f,instrumentLayout?215.f:202.f,320};
    for(int group=0;group<3&&!speedrunOnlyHud(settings);++group) {
        const bool dock=settings.hudStyle||(settings.immersiveVisor&&Game_WadKind()==DOOM_WAD_DOOM)||settings.hudLayout!=1;
        // Match the actual visor/world bounds in letterboxed modes.
        const float left=view.visorActive?view.worldX:0.f,right=view.visorActive?view.worldX+view.worldW:float(width);
        float shift=!dock?0.f:(group==0?left-view.uiX:group==2?right-view.uiX-view.uiWidth:0.f);
        screenQuad(hud,-1+2*edges[group]/320+2*shift/view.uiWidth,1,
            2*(edges[group+1]-edges[group])/320,2,edges[group]/320,1.f/3,edges[group+1]/320,2.f/3);
    }
    for(auto &v:hud)v.x=(v.x*view.uiWidth+2*view.uiX+view.uiWidth-width)/width;
    const bool split=settings.speedrunLayout==2;
    for(size_t i=0;i<speedrunAtlasPanels.size();++i) {
        const auto &region=speedrunAtlasPanels[i];
        if(region.width<=0||region.height<=0)continue;
        const int anchor=i?(settings.speedrunPlayerAnchor|1):split?(settings.speedrunAnchor&~1):settings.speedrunAnchor;
        auto panel=hudScreenPosition((float)width,view.uiHeight,view.uiWidth,region.width,region.height,anchor,
            i?settings.speedrunPlayerX:settings.speedrunX,i?settings.speedrunPlayerY:settings.speedrunY,settings.hudLayout==2,split);
        auto &rect=view.overlayRects[i];
        rect[0]=panel.x;rect[1]=view.uiY+panel.y;
        rect[2]=panel.x+panel.w;rect[3]=view.uiY+panel.y+panel.h;
        screenQuad(hud,-1+2*panel.x/width,1-2*panel.y/view.uiHeight,2*panel.w/width,2*panel.h/view.uiHeight,
            region.x/320.f,2.f/3,(region.x+region.width)/320.f,2.f/3+region.height/600.f);
    }
    std::vector<Vertex> cross;if(!director_view_active&&!speedrunOnlyHud(settings))cross=crosshairVertices(view.worldW,view.worldH);
    if(view.chromaticDisplacement>0.f&&!cross.empty()) {
        // Crosshair and hit feedback live in the scene target, outside the HUD atlas.
        auto &rect=view.overlayRects[2];
        rect[0]=rect[2]=view.worldX+(cross.front().x+1.f)*view.worldW*0.5f;
        rect[1]=rect[3]=view.worldY+(1.f-cross.front().y)*view.worldH*0.5f;
        for(const auto &v:cross) {
            const float x=view.worldX+(v.x+1.f)*view.worldW*0.5f;
            const float y=view.worldY+(1.f-v.y)*view.worldH*0.5f;
            rect[0]=std::min(rect[0],x);rect[1]=std::min(rect[1],y);
            rect[2]=std::max(rect[2],x);rect[3]=std::max(rect[3],y);
        }
    }
    std::vector<const std::vector<Vertex>*> transient={&hud,&cross};
    unifiedVisorQuad.clear();
    if(view.visorActive&&!speedrunOnlyHud(settings)){
        ensureUnifiedVisorArt();
        if(unifiedVisorArt){
            const auto pieces=doom_visor_layout::pieces(view.worldX,view.worldY,view.worldW,view.worldH);
            float led=std::clamp(settings.visorLedIntensity,0.f,1.f);
            const int hp=players[displayplayer].health;
            if(hp<=10)led*=.72f+.28f*std::sin(float(leveltime)*(6.2831853f/(2.f*TICRATE)));
            if(hp<=25)led=-led;
            for(size_t i=0;i<pieces.size();++i){const auto &p=pieces[i];
                screenQuad(unifiedVisorQuad,2*p.x/width-1,1-2*p.y/height,2*p.w/width,2*p.h/height,p.u0,p.v0,p.u1,p.v1,
                    i<4?1.f:led,i<4?MODE_SCREEN:MODE_SCREEN|MODE_HUD_VISOR_LED);
            }
            transient.push_back(&unifiedVisorQuad);
        }
    }
    arcadeRankQuad.clear();
    if((Arcade_MenuOpen()||Menu_BrandOpen())&&arcadeRankTexture){
        // Composite after palette/post-processing so purple stays purple.
        screenQuad(arcadeRankQuad,2*view.uiX/width-1,1-2*view.uiY/height,
            2*view.uiWidth/width,2*view.uiHeight/height,0,0,1,1);
        transient.push_back(&arcadeRankQuad);
    }
    arcadePodiumQuad.clear();float artRect[4];
    if(arcadePodiumTexture&&Arcade_PodiumRect(artRect)){
        // Logical menu coordinates locate the box; fit the original aspect
        // in physical pixels, then composite after the low-resolution HUD.
        float x=(view.uiX+artRect[0]*view.uiWidth/320)/width;
        float y=(view.uiY+artRect[1]*view.uiHeight/200)/height;
        float bw=artRect[2]*view.uiWidth/320/width*drawableWidth;
        float bh=artRect[3]*view.uiHeight/200/height*drawableHeight;
        float aw=std::min(bw,bh*1.5f),ah=aw/1.5f;
        x+=(bw-aw)*.5f/drawableWidth;y+=(bh-ah)*.5f/drawableHeight;
        screenQuad(arcadePodiumQuad,x*2-1,1-y*2,aw*2/drawableWidth,ah*2/drawableHeight,0,0,1,1);
        transient.push_back(&arcadePodiumQuad);
    }
    romeroQuad.clear();
    if(romeroAge>=0 && romeroTexture){
        float t=romeroAge,rise=std::clamp(t/.15f,0.f,1.f),fly=std::clamp((t-.65f)/.6f,0.f,1.f);
        float h=1.0f*(1-.65f*fly),w=h*romeroAspect*drawableHeight/drawableWidth;
        float shake=(t>.15f&&t<.65f)?1.f:0.f;
        float cx=romeroCorner*1.5f*fly*fly+.055f*std::sin(t*173)*shake;
        float top=-1+(1-std::pow(1-rise,3.f))*1.3f+1.8f*fly*fly+.07f*std::sin(t*219)*shake;
        screenQuad(romeroQuad,cx-w*.5f,top,w,h,0,0,1,1);transient.push_back(&romeroQuad);
    }
    toastyQuad.clear();
    if(toastyVisible>0 && toastyTexture) {
        float h=.88f,w=h*toastyAspect*drawableHeight/drawableWidth;
        screenQuad(toastyQuad,1-w,-1+h*toastyVisible,w,h,0,0,1,1);
        transient.push_back(&toastyQuad);
    }
    for(const auto &draw:weapons)transient.push_back(&draw.vertices);
    std::vector<unsigned> settingsImage;settingsQuad.clear();
    if(I_Render3DSettingsOpen()) {layoutSettingsPanel(drawableWidth,drawableHeight,settingsImage);transient.push_back(&settingsQuad);}
    // Profiling: the scene goes in a command buffer of its own, timed by a
    // fence. The swapchain's may wait for the compositor, which in a window
    // keeps the display's rate even without vsync.
    SDL_GPUCommandBuffer *render=profile.enabled?SDL_AcquireGPUCommandBuffer(device):command;
    if(!render) I_Error((char*)"GPU command buffer: %s",SDL_GetError());
    const uint64_t uploadStart=hotspot?SDL_GetTicksNS():0;
    { MP_AUTO(MP_GPU_UPLOAD);
    uploadFrame(render,transient,sectorInfo(),palette,overlay,settingsImage);
    }
    stage(2);
    const uint64_t encodeStart=hotspot?SDL_GetTicksNS():0;
    if(sample) {
        sample->acquire=float((frameStart-acquireStart)/1e6);
        sample->prepare=float((uploadStart-frameStart)/1e6)-allocationMs;
        sample->prepare=std::max(0.f,sample->prepare);
        sample->upload=float((encodeStart-uploadStart)/1e6);
    }
    { MP_AUTO(MP_GPU_ENCODE);
    if(worldPending)prepareSkyDystopianArtwork();
    if(worldPending&&settings.marsSky)prepareMarsArtwork();
    else if(!settings.marsSky)resetMarsArtwork();
    drawReflection(render,view,camera);
    captureGlassProbes(render,camera);
    glassReflected=drawGlassReflection(render,view,camera);
    if((drawMist||r_photoactive)&&msaa)drawMistDepth(render,view,camera);
    drawMainView(render,view,camera,drawMist,msaa,weapons,hud,cross);
    if(view.optical.bloomActive())drawOptical(render,view,weapons,bloomTexture,false);
    if(glowOutput)drawOptical(render,view,weapons,glowOutput,true);
    drawLensVisibility(render,view,weapons);
    }
    if(sample) {
        if(worldPending&&reflectionActive)sample->passes|=performance::LiquidReflection;
        if(glassReflected)sample->passes|=performance::GlassReflection;
        if(worldPending&&probeAtlas&&!glassCaptures.empty()) {
            sample->passes|=performance::GlassProbes;
            sample->probes=unsigned(glassCaptures.size());
        }
        if((drawMist||r_photoactive)&&msaa)sample->passes|=performance::MistDepth;
        if(drawMist)sample->passes|=performance::Mist;
        if(worldPending)sample->passes|=performance::MainView;
        if(view.optical.bloomActive())sample->passes|=performance::Bloom;
        if(glowOutput)sample->passes|=performance::OpticalGlow;
    }
    stage(3);
    { MP_AUTO(MP_GPU_SUBMIT);
    if(render!=command)submitProfiled(render,frameStart);
    if(swapchain)present(command,swapchain,view,(int)drawableWidth,(int)drawableHeight,hud,cross);
    const uint64_t submitStart=hotspot?SDL_GetTicksNS():0;
    flushUploads();
    const bool captureFrame=screenshotPending||renderCheckDue();
    if(captureFrame) {screenshotPending=false;capture(command,view,(int)drawableWidth,(int)drawableHeight,hud,cross);}
    else {
        const uint64_t hf_submit=HFPerf_Begin(HFPerf_GpuWait);
        const bool submitted=SDL_SubmitGPUCommandBuffer(command);
        HFPerf_End(hf_submit);
        if(!submitted) I_Error((char*)"GPU rendering failed: %s",SDL_GetError());
    }
    if(sample) {
        sample->encode=float((submitStart-encodeStart)/1e6);
        sample->submit=elapsed(submitStart);
        if(captureFrame)sample->state|=performance::Screenshot;
    }
    }
    char renderer[64];snprintf(renderer,sizeof(renderer),"%s 3D",SDL_GetGPUDeviceDriver(device));
    if(renderer[0])renderer[0]=(char)toupper((unsigned char)renderer[0]);
    updateTitle(w,h,renderer);
    static unsigned presentedLevel=~0u;
    if(worldPending&&presentedLevel!=r_levelserial) {
        presentedLevel=r_levelserial;fprintf(stderr,"3D reload: first frame submitted for level %u; %zu cached images.\n",r_levelserial,images.size());fflush(stderr);
    }
    if(trace) {
        stage(4);auto end=SDL_GetTicksNS();
        double outside=previousEnd?(begin-previousEnd)/1e6:0,elapsed=(end-begin)/1e6;
        if(previousEnd&&(allFrames||elapsed+outside>16.67))
            fprintf(stderr,"Frame spike tic %d: total %.3f outside %.3f acquire %.3f prepare %.3f upload %.3f draw %.3f submit %.3f ms\n",gametic,elapsed+outside,outside,stages[0],stages[1],stages[2],stages[3],stages[4]);
        previousEnd=SDL_GetTicksNS();
    }
    if(sample) {
        HFPerfScope hf_trace(HFPerf_Trace);
        sample->time=SDL_GetTicksNS();
        performance::captureEngineFrame(*sample);
        if(lastHotspotEnd) {
            sample->interval=float((sample->time-lastHotspotEnd)/1e6);
            sample->outside=float((hotspotBegin-lastHotspotEnd)/1e6);
        }
        lastHotspotEnd=sample->time;
        sample->width=w;sample->height=h;
        sample->outputWidth=int(drawableWidth);sample->outputHeight=int(drawableHeight);
        sample->samples=1<<int(sampleCount);
        if(I_Render3DSettingsOpen())sample->state|=performance::Panel;
        if(menuactive)sample->state|=performance::Menu;
        if(paused)sample->state|=performance::Paused;
        bool focused=(windowFlags&SDL_WINDOW_INPUT_FOCUS)!=0;
#ifdef DOOM_TEST_DRIVER
        // The unattended integration test can run on a desktop with no
        // keyboard focus. This does not change presentation or input state.
        if(M_CheckParm((char*)"-test-performance-trace")&&M_CheckParm((char*)"-test-trace-no-focus"))focused=true;
#endif
        if(!focused)sample->state|=performance::Unfocused;
        if(!swapchain)sample->state|=performance::NoSwapchain;
        const uint64_t collectionStart=SDL_GetTicksNS();
        capturePerformanceView(*sample,camera);
        sample->traceCollection=elapsed(collectionStart);
        if(!sample->hasView)sample->state|=performance::NoWorld;
        if(sample->hasView&&!sample->state&&performance::detailed()) {
            performance::Evidence evidence;
            const uint64_t snapshotStart=SDL_GetTicksNS();
            capturePerformanceEvidence(*sample,camera,evidence);
            sample->traceSnapshot=elapsed(snapshotStart);
            performance::submit(*sample,sample->level==g_saveLoadLevelSerial,&evidence);
        } else performance::submit(*sample,sample->level==g_saveLoadLevelSerial);
    }
}

void I_Render3DSettingsMouse(float x,float y,int button) {
    float density=gameWindow?SDL_GetWindowPixelDensity(gameWindow):1;
    if(density<=0)density=1;
    float px=(x*density-settingsOrigin[0])/settingsScale,py=(y*density-settingsOrigin[1])/settingsScale;
    I_Render3DSettingsClick((int)std::floor(px),(int)std::floor(py),button);
}
