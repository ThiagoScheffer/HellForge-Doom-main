/* Drawing helpers: the per-frame upload of vertices and light and sector
   data, resource binding, and the world and overlay draws the passes share. */
#include "internal.h"
#include "../scene3d/footprint_rules.h"
#include "../optical_bloom.h"
#include "../sky_polish_rules.h"
#include "../dystopian_ambient.h"

namespace doom3d { doom_cycle::Environment atmosphericEnvironment(const Image &sky); }
#include "../scene3d/sky_atmosphere.h"
#include "../scene3d/sky_effects.h"
#include "../shaders/living_surfaces.h"
#include <set>

namespace gpu3d {
// Matches HellforgeSky in both sky fragment variants.
struct alignas(16) SkyUniforms {
    float legacy[16];
    std::array<float,4> horizon,zenith,dark,middle,light,projection,wind,scenery;
    doom3d::SkyFireSmokeGpuBlock fireSmoke;
    std::array<float,4> optical; // solar halo strength, atmosphere active, cloud front, night stars.
    std::array<float,4> celestialOptions; // twilight, Mars radius, visibility, phase.
    std::array<float,4> dystopian, dystopianOptions, dystopianPass;
};
static_assert(offsetof(SkyUniforms,horizon)==64 && offsetof(SkyUniforms,scenery)==176 &&
              offsetof(SkyUniforms,fireSmoke)==192 && offsetof(SkyUniforms,optical)==592 && offsetof(SkyUniforms,celestialOptions)==608 && offsetof(SkyUniforms,dystopian)==624 &&
              offsetof(SkyUniforms,dystopianOptions)==640 && offsetof(SkyUniforms,dystopianPass)==656 && sizeof(SkyUniforms)==672);

static int requestedDystopianProfile(const Image &art) {
    if(!settings.accelerated||!settings.immersiveSky||!settings.doom2DeepSky||!settings.dystopianProfile)return 0;
    return dystopian::resolve(true,settings.dystopianProfile,atmosphericEnvironment(art));
}
void prepareSkyDystopianArtwork() {
    unsigned required=0;
    if(dystopianSampler&&settings.accelerated&&settings.immersiveSky&&settings.doom2DeepSky&&settings.dystopianProfile) {
        auto collect=[&](int texture) {
            const int p=requestedDystopianProfile(wallImage(texture));
            if(p>=2&&p<=7&&p!=6)required|=1u<<p;
        };
        collect(skytexture);
        for(const auto &batch:transferredSkies)if(!batch.second.empty())collect(batch.first);
    }
    retainHDArtwork(required);
}
static int dystopianProfileFor(const Image &art) {
    const int profile=requestedDystopianProfile(art);
    const auto &atlas=hdArtworkFor(profile);
    // Never hide the original scenery if an HD resource is missing or invalid.
    return dystopianSampler&&atlas[0]&&atlas[1]?profile:0;
}
static bool deimosHDReady() {const auto &atlas=hdArtworkFor(3);return dystopianSampler&&atlas[0]&&atlas[1];}
static const std::array<GpuTextureRef,2> &skyArtworkFor(int profile) {return hdArtworkFor(profile);}
static void setDystopian(SkyUniforms &u,const Image &art,bool emission) {
    u.dystopianPass[0]=emission?1.f:0.f;
    const int profile=dystopianProfileFor(art);
    if(!profile)return;
    const auto &artwork=skyArtworkFor(profile);
    u.dystopianPass[3]=profile==3&&deimosHDReady()?1.f:0.f;
    u.dystopianPass[1]=dystopianSampler&&artwork[0]&&artwork[1]?1.f:0.f;
    u.dystopianPass[2]=float(std::clamp(settings.dystopianHazeIntensity,50,200))*.01f;
    u.dystopian={float(profile),float(std::clamp(settings.dystopianDetail,1,3)),
        float(std::clamp(settings.dystopianDensity,0,2)),float(std::clamp(settings.dystopianPower,0,3))};
    u.dystopianOptions={settings.dystopianLights?1.f:0.f,settings.dystopianHaze?1.f:0.f,
        settings.dystopianMotion?1.f:0.f,float(dystopian::seed(gameepisode,gamemap,profile,art.skyFingerprint))};
    std::copy(skyDepthOrigin.begin(),skyDepthOrigin.end(),u.legacy+8);
}

static void bindSkyImages(SDL_GPURenderPass *pass,const Image &art,SDL_GPUTexture *depth,bool useArtwork,int profile) {
    const auto atlas=[useArtwork,profile](int index) -> SDL_GPUTextureSamplerBinding {
        if(useArtwork)return {gpu(skyArtworkFor(profile)[index]),dystopianSampler};
        return {dummyContact,nearestClamp};
    };
    const SDL_GPUTextureSamplerBinding images[]={{gpu(art.texture),linearRepeat},{paletteTexture,nearestClamp},
        {gpu(cloudTexture),linearRepeat},{depth,linearRepeat},atlas(0),atlas(1),
        {marsArtwork?gpu(marsArtwork):dummyContact,marsSampler?marsSampler:linearClamp}};
    SDL_BindGPUFragmentSamplers(pass,0,images,7);
    bindLightBlockers(pass);
}

static void bindSceneSky(SDL_GPUCommandBuffer *command,SDL_GPURenderPass *pass,int texture,int opticalPass);
// The same sky fragments are reused with an emission-only uniform and the
// existing depth-masked optical bloom pass.
bool drawSkyOptical(SDL_GPUCommandBuffer *command,SDL_GPURenderPass *pass,const Uniforms &camera,bool broad,bool lensMask) {
    auto eclipseArt=[&](const Image &art) {
        return camera.eclipseLight[0]>.5f&&(art.skyArtwork==SkyArtwork::Inferno||art.skyArtwork==SkyArtwork::BloodHell);
    };
    auto architecture=[&](const Image &art) {
        return !broad&&settings.dystopianLights&&settings.dystopianPower!=3&&dystopianProfileFor(art)!=0;
    };
    // Same angular envelope as solarOpticalGaze in sky.frag. Avoid the
    // expensive sky compositor when the source is outside the gaze cone.
    const float horizontal=std::cos(camera.outdoor[3]);
    const float gaze=camera.forward[0]*std::cos(camera.fx2[2])*horizontal+
        camera.forward[1]*std::sin(camera.fx2[2])*horizontal+camera.forward[2]*std::sin(camera.outdoor[3]);
    const bool solar=camera.equipmentVision[2]>0.f&&camera.fx2[3]>0.f&&gaze>.55f;
    auto eligible=[&](const Image &art){return lensMask||eclipseArt(art)||architecture(art)||solar;};
    bool visible=eligible(wallImage(skytexture));
    if(!visible)for(const auto &batch:transferredSkies)
        if(!batch.second.empty()&&eligible(wallImage(batch.first))){visible=true;break;}
    if(!visible)return false;
    pushWorldUniforms(command,camera);
    auto bind=[&](int texture) {
        const Image &art=wallImage(texture);
        if(lensMask){bindSceneSky(command,pass,texture,6);return;}
        if(eclipseArt(art)){bindSceneSky(command,pass,texture,broad?3:2);return;}
        if(solar){bindSceneSky(command,pass,texture,broad?5:4);return;}
        SkyUniforms u{};
        if(architecture(art))setDystopian(u,art,true);
        else u.dystopianPass[0]=1.f; // black depth-writing sky
        SDL_PushGPUFragmentUniformData(command,3,&u,sizeof(u));
        bindSkyImages(pass,art,gpu(art.texture),u.dystopianPass[1]>0.f,int(u.dystopian[0]));
    };
    SDL_BindGPUGraphicsPipeline(pass,skyBloomSurfacePipeline);
    if(!skyVertices.empty()){bind(skytexture);drawVertices(pass,skyVertices);}
    for(const auto &batch:transferredSkies)if(!batch.second.empty()){bind(batch.first);drawVertices(pass,batch.second);}
    SDL_BindGPUGraphicsPipeline(pass,skyBloomPipeline);
    bind(skytexture);SDL_DrawGPUPrimitives(pass,3,1,0,0);
    return true;
}

struct Arena { SDL_GPUBuffer *buffer=nullptr; Uint32 capacity=0; };
static Arena vertexArena,blockerArena,sectorArena;
struct ResidentVertices {Arena arena;std::vector<Vertex> snapshot;size_t count=0;unsigned revision=~0u,seen=0;uint64_t maskStamp=0;};
static std::unordered_map<uint64_t,ResidentVertices> residentVertices;
struct DrawSection {SDL_GPUBuffer* buffer;Uint32 offset,count;};
static std::unordered_map<const std::vector<Vertex>*,std::vector<DrawSection>> residentBindings;
static unsigned uploadSerial=0;
static SDL_GPUTransferBuffer *frameTransfer;
static Uint32 frameTransferCapacity;

struct VoxelBuffer {SDL_GPUBuffer *buffer=nullptr;Uint32 count=0;unsigned seen=0;};
static std::map<int,VoxelBuffer> voxelBuffers;
static size_t voxelBufferBytes=0;
static void uploadVoxels(SDL_GPUCommandBuffer *command) {
 size_t uploaded=0;
 std::set<int> active;
 for(const auto *list:{&voxelDraws,&voxelMirrorDraws})for(const auto &v:*list)active.insert(v.meshKey);
 for(int key:active)if(voxelBuffers.count(key))voxelBuffers.at(key).seen=uploadSerial;
 for(int key:active)if(!voxelBuffers.count(key)){
  auto vertices=voxelMesh(key);if(vertices.empty())continue;
  Uint32 bytes=Uint32(vertices.size()*sizeof(Vertex));
  while(voxelBufferBytes+bytes>128u*1024u*1024u){
   auto oldest=voxelBuffers.end();
   for(auto i=voxelBuffers.begin();i!=voxelBuffers.end();++i)if(!active.count(i->first)&&(oldest==voxelBuffers.end()||i->second.seen<oldest->second.seen))oldest=i;
   if(oldest==voxelBuffers.end())break;
   voxelBufferBytes-=size_t(oldest->second.count)*sizeof(Vertex);SDL_ReleaseGPUBuffer(device,oldest->second.buffer);voxelBuffers.erase(oldest);
  }
  SDL_GPUBufferCreateInfo bi={SDL_GPU_BUFFERUSAGE_VERTEX,bytes,0};
  auto buffer=SDL_CreateGPUBuffer(device,&bi);
  SDL_GPUTransferBufferCreateInfo ti={SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,bytes,0};
  auto transfer=SDL_CreateGPUTransferBuffer(device,&ti);
  if(!buffer||!transfer)I_Error((char*)"Voxel GPU allocation failed: %s",SDL_GetError());
  void *mapped=SDL_MapGPUTransferBuffer(device,transfer,false);
  if(!mapped)I_Error((char*)"Voxel upload mapping failed: %s",SDL_GetError());
  memcpy(mapped,vertices.data(),bytes);SDL_UnmapGPUTransferBuffer(device,transfer);
  auto copy=SDL_BeginGPUCopyPass(command);
  SDL_GPUTransferBufferLocation source={transfer,0};SDL_GPUBufferRegion target={buffer,0,bytes};
  SDL_UploadToGPUBuffer(copy,&source,&target,false);SDL_EndGPUCopyPass(copy);
  SDL_ReleaseGPUTransferBuffer(device,transfer);
  voxelBuffers.emplace(key,VoxelBuffer{buffer,Uint32(vertices.size()),uploadSerial});voxelBufferBytes+=bytes;uploaded+=bytes;
 }
 if(M_CheckParm((char*)"-profilevoxels"))fprintf(stderr,"Voxel GPU: %zu instances, %zu resident meshes, %zu bytes resident, %zu bytes uploaded\n",voxelDraws.size(),voxelBuffers.size(),voxelBufferBytes,uploaded);
}
void drawVoxels(SDL_GPUCommandBuffer *command,SDL_GPURenderPass *pass,const std::vector<VoxelInstance>&list,bool reflected,bool depth,bool emission,bool opticalGlow,bool lensMask){
 for(const auto &v:list){
  auto i=voxelBuffers.find(v.meshKey);if(i==voxelBuffers.end())continue;
  if(depth)bindImage(pass,images.at(v.imageKey).texture,nearestClamp);else bindSurface(command,pass,v.imageKey,emission?0:3,!emission,opticalGlow,lensMask);
  static_assert(sizeof(VoxelInstance)==104,"Voxel uniform layout");
  SDL_PushGPUVertexUniformData(command,reflected?2:1,v.origin,96);
  SDL_GPUBufferBinding binding={i->second.buffer,0};SDL_BindGPUVertexBuffers(pass,0,&binding,1);
  SDL_DrawGPUPrimitives(pass,i->second.count,1,0,0);
 }
}
// One copy pass uploads dynamic vertices, changed resident sections and light/sector data.
static void reserve(Arena &arena,Uint32 bytes,SDL_GPUBufferUsageFlags usage) {
    if(arena.buffer&&arena.capacity>=bytes)return;
    if(arena.buffer)SDL_ReleaseGPUBuffer(device,arena.buffer);
    arena.capacity=std::max<Uint32>(65536,bytes+bytes/2);
    SDL_GPUBufferCreateInfo info={usage,arena.capacity,0};
    arena.buffer=SDL_CreateGPUBuffer(device,&info);
    if(!arena.buffer)I_Error((char*)"Could not allocate GPU buffer: %s",SDL_GetError());
}
void uploadFrame(SDL_GPUCommandBuffer *command,const std::vector<const std::vector<Vertex>*> &transient,
                 const std::vector<std::array<float,4>> &sectors,const unsigned *palette,const std::vector<unsigned> &hud,
                 const std::vector<unsigned> &panel) {
    residentBindings.clear();++uploadSerial;uploadVoxels(command);Uint32 bytes=0;
    struct Pending {const Vertex* data;Uint32 size;SDL_GPUBuffer* buffer;Uint32 offset;};
    std::vector<Pending> pending,dynamic;
    Uint32 residentBytes=0;
    const bool reuse=!M_CheckParm((char*)"-nostaticuploads");
    auto place=[&](const std::vector<Vertex>& vertices){
        if(vertices.empty()||residentBindings.count(&vertices))return;
        auto& draws=residentBindings[&vertices];
        auto stream=[&](size_t first,size_t count){
            if(!count)return;Uint32 size=(Uint32)(count*sizeof(Vertex));
            if(profile.enabled) {
                if(&vertices==&mistVertices)profile.frame.mistUploadBytes+=size;
                if(&vertices==&shaftVertices)profile.frame.shaftUploadBytes+=size;
            }
            dynamic.push_back({vertices.data()+first,size,nullptr,bytes});draws.push_back({nullptr,bytes,(Uint32)count});
            bytes=(bytes+size+255)&~Uint32(255);
        };
        auto sections=vertexSections.find(&vertices);size_t cursor=0;
        if(reuse&&sections!=vertexSections.end())for(const auto& section:sections->second){
            if(section.first<cursor||section.first+section.count>vertices.size())continue;
            stream(cursor,section.first-cursor);
            const Vertex* data=vertices.data()+section.first;Uint32 size=(Uint32)(section.count*sizeof(Vertex));
            auto& cached=residentVertices[section.id];cached.seen=uploadSerial;
            if(!cached.arena.buffer||cached.count!=section.count||cached.revision!=section.revision||cached.maskStamp!=section.maskStamp){
                reserve(cached.arena,size,SDL_GPU_BUFFERUSAGE_VERTEX);
                pending.push_back({data,size,cached.arena.buffer,residentBytes});
                residentBytes=(residentBytes+size+255)&~Uint32(255);
                cached.count=section.count;cached.revision=section.revision;cached.maskStamp=section.maskStamp;
                if(M_CheckParm((char*)"-verifyresidentuploads"))cached.snapshot.assign(data,data+section.count);
            }
            if(M_CheckParm((char*)"-verifyresidentuploads")&&(cached.snapshot.size()!=section.count||memcmp(cached.snapshot.data(),data,size)))I_Error((char*)"Resident geometry differs from current CPU geometry");
            draws.push_back({cached.arena.buffer,0,(Uint32)section.count});cursor=section.first+section.count;
        }
        stream(cursor,vertices.size()-cursor);
    };
    for(const auto *groups:{&batches,&shadowBatches,&decalBatches,&effectBatches,&effectAddBatches,&mirrorBatches})for(const auto &batch:*groups)place(batch.second);
    for(const auto &sky:transferredSkies)place(sky.second);
    for(const auto &batch:translucentWorld)place(batch.vertices);
    place(rubbleEmissionVertices);place(infernalEmissionVertices);place(mistVertices);place(shaftVertices);place(particleVertices);place(crestVertices);place(heatVertices);place(skyVertices);place(glassVertices);
    for(const auto *vertices:transient)place(*vertices);
    for(auto it=residentVertices.begin();it!=residentVertices.end();){
        if(it->second.seen!=uploadSerial){SDL_ReleaseGPUBuffer(device,it->second.arena.buffer);it=residentVertices.erase(it);}else ++it;
    }
    Uint32 blockerBytes=(Uint32)(lightWords.size()*sizeof(lightWords[0]));
    Uint32 sectorBytes=(Uint32)(sectors.size()*sizeof(sectors[0]));
    Uint32 vertexBytes=std::max<Uint32>(bytes,256);
    reserve(vertexArena,vertexBytes,SDL_GPU_BUFFERUSAGE_VERTEX);
    reserve(blockerArena,blockerBytes,SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ);
    reserve(sectorArena,sectorBytes,SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ);
    Uint32 residentOffset=vertexBytes+blockerBytes+sectorBytes;
    Uint32 imageOffset=residentOffset+residentBytes,hudBytes=(Uint32)(hud.size()*4);
    Uint32 panelBytes=(Uint32)(panel.size()*4),total=imageOffset+1024+hudBytes+panelBytes;
    if(!frameTransfer||frameTransferCapacity<total) {
        if(frameTransfer)SDL_ReleaseGPUTransferBuffer(device,frameTransfer);
        frameTransferCapacity=std::max<Uint32>(262144,total+total/2);
        SDL_GPUTransferBufferCreateInfo info={SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,frameTransferCapacity,0};
        frameTransfer=SDL_CreateGPUTransferBuffer(device,&info);
        if(!frameTransfer)I_Error((char*)"Could not allocate GPU frame upload: %s",SDL_GetError());
    }
    byte *mapped=(byte*)SDL_MapGPUTransferBuffer(device,frameTransfer,true);
    for(const auto& item:dynamic)memcpy(mapped+item.offset,item.data,item.size);
    memcpy(mapped+vertexBytes,lightWords.data(),blockerBytes);
    memcpy(mapped+vertexBytes+blockerBytes,sectors.data(),sectorBytes);
    for(const auto& item:pending)memcpy(mapped+residentOffset+item.offset,item.data,item.size);
    memcpy(mapped+imageOffset,palette,1024);
    memcpy(mapped+imageOffset+1024,hud.data(),hudBytes);
    if(panelBytes)memcpy(mapped+imageOffset+1024+hudBytes,panel.data(),panelBytes);
    SDL_UnmapGPUTransferBuffer(device,frameTransfer);
    SDL_GPUCopyPass *copy=SDL_BeginGPUCopyPass(command);
    auto send=[&](Uint32 offset,SDL_GPUBuffer *buffer,Uint32 size) {
        SDL_GPUTransferBufferLocation source={frameTransfer,offset};
        SDL_GPUBufferRegion target={buffer,0,size};
        SDL_UploadToGPUBuffer(copy,&source,&target,true);
    };
    if(bytes)send(0,vertexArena.buffer,bytes);
    for(const auto& item:pending)send(residentOffset+item.offset,item.buffer,item.size);
    send(vertexBytes,blockerArena.buffer,blockerBytes);
    send(vertexBytes+blockerBytes,sectorArena.buffer,sectorBytes);
    auto image=[&](Uint32 offset,SDL_GPUTexture *texture,Uint32 w,Uint32 h) {
        SDL_GPUTextureTransferInfo source={frameTransfer,offset,w,h};
        SDL_GPUTextureRegion target={};target.texture=texture;target.w=w;target.h=h;target.d=1;
        SDL_UploadToGPUTexture(copy,&source,&target,true);
    };
    image(imageOffset,paletteTexture,256,1);
    image(imageOffset+1024,hudTexture,SCREENWIDTH,SCREENHEIGHT*3);
    if(panelBytes)image(imageOffset+1024+hudBytes,settingsTexture,DOOM_SETTINGS_WIDTH,DOOM_SETTINGS_HEIGHT);
    SDL_EndGPUCopyPass(copy);
    if(M_CheckParm((char*)"-profileuploads")&&gametic%10==0){size_t kept=0;for(const auto& entry:residentVertices)kept+=entry.second.count*sizeof(Vertex);printf("UPLOAD tic %d dynamic %u changed %u resident %zu batches %zu\n",gametic,bytes,residentBytes,kept,pending.size());}
}
void drawVertices(SDL_GPURenderPass *pass,const std::vector<Vertex> &vertices) {
    if(vertices.empty())return;
    auto found=residentBindings.find(&vertices);if(found==residentBindings.end())return;
    for(const auto& section:found->second){
        SDL_GPUBufferBinding binding={section.buffer?section.buffer:vertexArena.buffer,section.offset};
        SDL_BindGPUVertexBuffers(pass,0,&binding,1);SDL_DrawGPUPrimitives(pass,section.count,1,0,0);
    }
}
void setView(SDL_GPURenderPass *pass,float x,float y,float w,float h,const SDL_Rect *scissor) {
    SDL_GPUViewport viewport={x,y,w,h,0,1};SDL_SetGPUViewport(pass,&viewport);
    SDL_Rect clip=scissor?*scissor:SDL_Rect{(int)x,(int)y,(int)w,(int)h};
    SDL_SetGPUScissor(pass,&clip);
}
// World fragment resources: image, palette, next frame, seams, contact,
// reflection, palette lookup, wall bake, flat light, caustic map and pattern,
// wall and flat light directions, the surface's screen glass frame, detail
// texture layers, the shore map; blockers and sector data;
// four uniform blocks.
// Bindings reset with every render pass, so each pass binds them again.
void bindWorld(SDL_GPURenderPass *pass,SDL_GPUTexture *reflection) {
    SDL_GPUTextureSamplerBinding samplers[]={
        {paletteTexture,nearestClamp},{seamTexture?gpu(seamTexture):dummySeam,nearestClamp},
        {contactTexture?gpu(contactTexture):dummyContact,linearClamp},{reflection?reflection:paletteTexture,linearClamp},
        {paletteLUT,nearestClamp},{wallBakeTexture?gpu(wallBakeTexture):dummyBakeArray,nearestClamp},
        {flatLightTexture?gpu(flatLightTexture):dummyBakeArray,nearestClamp},
        {causticTexture?gpu(causticTexture):dummyContact,linearClamp},{causticPattern?gpu(causticPattern):dummyContact,nearestClamp},
        {wallDirectionTexture?gpu(wallDirectionTexture):dummyBake,nearestClamp},{flatDirectionTexture?gpu(flatDirectionTexture):dummyBake,nearestClamp},
        {dummyBake,nearestClamp},{shoreTexture?gpu(shoreTexture):dummyContact,linearClamp},{dummyRelief,nearestClamp}};
    SDL_BindGPUFragmentSamplers(pass,1,&samplers[0],1);
    SDL_BindGPUFragmentSamplers(pass,3,&samplers[1],13);
    SDL_GPUBuffer *storage[]={blockerArena.buffer,sectorArena.buffer};
    SDL_BindGPUFragmentStorageBuffers(pass,0,storage,2);
}
// The bloom pass's glowing liquid edges: shore map, caustic pattern (holding
// the edge strip), sector heights and the camera.
void bindEmissionEdges(SDL_GPUCommandBuffer *command,SDL_GPURenderPass *pass,const Uniforms &camera) {
    SDL_GPUTextureSamplerBinding samplers[]={{shoreTexture?gpu(shoreTexture):dummyContact,linearClamp},
        {causticPattern?gpu(causticPattern):dummyContact,nearestClamp}};
    SDL_BindGPUFragmentSamplers(pass,3,samplers,2);
    SDL_BindGPUFragmentStorageBuffers(pass,0,&sectorArena.buffer,1);
    SDL_PushGPUFragmentUniformData(command,1,&camera,sizeof(camera));
}
void bindLightBlockers(SDL_GPURenderPass *pass) {SDL_BindGPUFragmentStorageBuffers(pass,0,&blockerArena.buffer,1);}
// Binds a batch texture with its next animation frame and crossfade amount;
// world passes also take its screen glass frame and bump relief.
void bindOpticalMasks(SDL_GPURenderPass *pass,const Image *image,const Image *next) {
    SDL_GPUTextureSamplerBinding masks[]={
        {image&&image->opticalMask?gpu(image->opticalMask):dummyBake,linearRepeat},
        {next&&next->opticalMask?gpu(next->opticalMask):dummyBake,linearRepeat}
    };
    SDL_BindGPUFragmentSamplers(pass,5,masks,2);
}
void bindSurface(SDL_GPUCommandBuffer *command,SDL_GPURenderPass *pass,int key,Uint32 blendSlot,bool world,bool opticalGlow,bool lensMask) {
    SurfaceBinding binding=surfaceBinding(key);
    SDL_GPUTextureSamplerBinding image={gpu(binding.image->texture),linearRepeat},next={gpu(binding.next->texture),linearRepeat};
    SDL_BindGPUFragmentSamplers(pass,0,&image,1);
    SDL_BindGPUFragmentSamplers(pass,2,&next,1);
    if(world) {
        if(settings.opticalGlow&&settings.emissive&&settings.opticalGlowIntensity>0.f) {
            prepareOpticalWallMask(*binding.image);
            if(binding.next!=binding.image)prepareOpticalWallMask(*binding.next);
        }
        SDL_GPUTextureSamplerBinding frame={binding.image->glassFrame?gpu(binding.image->glassFrame):dummyBake,nearestClamp};
        const unsigned kind=(unsigned(binding.frameMean[3])>>LM_KIND_SHIFT)&LM_KIND_MASK;
        // Only a recognized flat can reuse the absent glass-frame binding.
        // Do not disturb actual monitor/readout/wall-eye resources.
        if(kind&&!(kind&LM_FALL)&&key<0&&!binding.image->glassFrame&&!binding.image->wallEyes&&
            settings.liquidMaterialQuality>=2&&liquidMaterialSampler) {
            const auto &detail=liquidDetailMap(kind);
            if(detail) {
                frame={gpu(detail),liquidMaterialSampler};
                binding.frameMean[3]=float(unsigned(binding.frameMean[3])|LM_DETAIL_MAP);
            }
        }
        SDL_BindGPUFragmentSamplers(pass,13,&frame,1);
        SDL_GPUTextureSamplerBinding relief={binding.image->relief?gpu(binding.image->relief):dummyRelief,nearestClamp};
        SDL_BindGPUFragmentSamplers(pass,15,&relief,1);
    }
    // The crossfade, the weapon's surroundings (unused here), then the
    // liquid's frame and cycle averages.
    float blend[36]={binding.blend};
    if(!world) {
        // Emission Blend's existing scalar: bit 0 is pool halo, bits 1-4
        // carry the same liquid kind as the world pass. No ABI growth.
        const unsigned liquidKind=(unsigned(binding.frameMean[3])>>LM_KIND_SHIFT)&LM_KIND_MASK;
        blend[1]=float((binding.poolBloom?1u:0u)|(liquidKind<<1u));
        auto halo=[opticalGlow](const Image &im){
            return opticalGlow?opticalGlowMaterialWeight(im.lightMaterial,im.emissionCoverage,im.signalLED):
                opticalBloomWeight(im.lightMaterial,im.emissionCoverage,im.signalLED);
        };
        const float current=halo(*binding.image),nextHalo=halo(*binding.next);
        blend[3]=current+(nextHalo-current)*std::clamp(binding.blend,0.f,1.f);
        if(lensMask) {
            // A negative value is reserved for the fixture-only scratch pass.
            auto eligible=[](const Image &im){return lensWallEligibility(im)>0.f;};
            blend[3]=eligible(*binding.image)?-1.f:0.f;
            blend[7]=eligible(*binding.next)?1.f:0.f;
        }
    }
    blend[2]=binding.image->signalLED?1.f:0.f;
    if(opticalGlow) {
        if(lensMask){
            prepareOpticalWallMask(*binding.image);if(binding.next!=binding.image)prepareOpticalWallMask(*binding.next);
            SDL_GPUTextureSamplerBinding masks[]={
                {binding.image->lensWallMask?gpu(binding.image->lensWallMask):binding.image->opticalMask?gpu(binding.image->opticalMask):dummyBake,linearRepeat},
                {binding.next->lensWallMask?gpu(binding.next->lensWallMask):binding.next->opticalMask?gpu(binding.next->opticalMask):dummyBake,linearRepeat}};
            SDL_BindGPUFragmentSamplers(pass,5,masks,2);
            blend[4]=bool(binding.image->lensWallMask)||binding.image->opticalWallFiltered;
            blend[5]=bool(binding.next->lensWallMask)||binding.next->opticalWallFiltered;
            if(blend[4]&&!binding.image->lensWallMask&&!binding.image->opticalMask)blend[3]=0.f;
            if(blend[5]&&!binding.next->lensWallMask&&!binding.next->opticalMask)blend[7]=0.f;
        }else{
            bindOpticalMasks(pass,binding.image,binding.next);
            blend[4]=binding.image->opticalWallFiltered;
            blend[5]=binding.next->opticalWallFiltered;
        }
        blend[6]=binding.next->signalLED;
        SDL_PushGPUFragmentUniformData(command,blendSlot,blend,8*sizeof(float));
        return;
    }
    // World surfaces can use the weapon-only slot for the gameplay eye.
    std::copy(binding.wallEyeViewer.begin(),binding.wallEyeViewer.end(),blend+4);
    std::copy(binding.frameMean.begin(),binding.frameMean.end(),blend+28);
    std::copy(binding.cycleMean.begin(),binding.cycleMean.end(),blend+32);
    SDL_PushGPUFragmentUniformData(command,blendSlot,blend,world?sizeof(blend):4*sizeof(float));
}
void bindImage(SDL_GPURenderPass *pass,const GpuTextureRef &texture,SDL_GPUSampler *filter) {
    SDL_GPUTextureSamplerBinding binding={gpu(texture),filter};
    SDL_BindGPUFragmentSamplers(pass,0,&binding,1);
}
void pushWorldUniforms(SDL_GPUCommandBuffer *command,const Uniforms &view) {
    float noBlend[36]={};
    float noVoxel[24]={};SDL_PushGPUVertexUniformData(command,1,noVoxel,sizeof(noVoxel));SDL_PushGPUVertexUniformData(command,2,noVoxel,sizeof(noVoxel));
    SDL_PushGPUVertexUniformData(command,0,&view,sizeof(view));
    SDL_PushGPUFragmentUniformData(command,0,&view,sizeof(view));
    SDL_PushGPUFragmentUniformData(command,1,&gpuFlashes,sizeof(gpuFlashes));
    SDL_PushGPUFragmentUniformData(command,2,&fogLights,sizeof(fogLights));
    SDL_PushGPUFragmentUniformData(command,3,noBlend,sizeof(noBlend));
}
bool opaqueBatch(const std::pair<const int,std::vector<Vertex>> &batch) {
    return !batch.second.empty()&&!footprint::blendedBatch(batch.first)&&!(batch.second.front().mode&MODE_SPRITE)&&images.at(batch.first).opaque;
}
// The world drawn opaque-first, then sky surfaces into depth and the sky into
// uncovered pixels, then cutouts and sprites. Shared by the main view and the
// liquid reflection. With coverage and cutout pipelines, masked walls first
// write their depth, after the sky so their soft edges still blend over it,
// and then shade only where they are frontmost. Without sprites (glass
// probes), only the map itself.
static void bindSceneSky(SDL_GPUCommandBuffer *command,SDL_GPURenderPass *pass,int texture,int opticalPass=0) {
    // Milestone C: F4 sky mode, kept separate from the world Camera ABI and
    // world shader blend slot (the latter is restored by each bindSurface).
    // 0=off, 1=auto, 2=mountains, 3=ice, 4=inferno, 5=industrial.
    const int skyMode=resolvedSkyMode(settings.immersiveSky,gamemode==commercial,gameepisode,gamemap);

        const Image &skyArt=wallImage(texture);
        const SkyArtwork artwork=skyArt.skyArtwork;
        // The primary sky selects the global light. Transferred skies may
        // retain their artwork but cannot invent a second celestial direction.
        const bool eclipse=settings.sun&&isEclipse(activeCelestial)&&
            (artwork==SkyArtwork::Inferno||artwork==SkyArtwork::BloodHell);
        SDL_GPUTexture *depthArt=gpu(skyArt.texture);
        float depthMode=0.0f;
        const bool doom2Art=artwork==SkyArtwork::BrownClouds||artwork==SkyArtwork::BurningCity||artwork==SkyArtwork::BloodHell;
        const bool environment=settings.doom2DeepSky&&skyMode>=2;
        const SkyDepthScene *depthScene=nullptr;
        const SkyPaintedScenery *paintedScenery=nullptr;
        const SkyAtmosphereProfile *atmosphere=nullptr;
        bool deep=false;
        if(environment&&gamemode==commercial&&doom2Art) {
            if(artwork==SkyArtwork::BurningCity||artwork==SkyArtwork::BloodHell) {
                const auto &scene=skyDepthScene(skyArt);
                if(scene.atlas) {
                    depthScene=&scene;
                    depthArt=gpu(scene.atlas);
                    depthMode=artwork==SkyArtwork::BloodHell?4.0f:3.0f;
                    deep=true;
                    if(scene.farRadius>0.0f)atmosphere=skyAtmosphereProfile(skyArt);
                }
            } else atmosphere=skyAtmosphereProfile(skyArt);
            if(!deep&&!atmosphere)if(const auto &layers=skyDepthTexture(skyArt)) {
                depthArt=gpu(layers);
                depthMode=artwork==SkyArtwork::BurningCity?3.0f:artwork==SkyArtwork::BloodHell?4.0f:1.0f;
                deep=true;
            }
        } else if(environment&&gamemode!=commercial&&!doom2Art) {
            atmosphere=skyAtmosphereProfile(skyArt);
            if(artwork==SkyArtwork::ColdMountains) {
                const auto &scene=skyDepthScene(skyArt);
                if(scene.atlas&&scene.atmosphere) {
                    depthScene=&scene;
                    depthArt=gpu(scene.atlas);
                    atmosphere=scene.atmosphere;
                }
            }
            if(atmosphere&&!depthScene) {
                paintedScenery=skyPaintedScenery(skyArt);
                if(paintedScenery)depthArt=gpu(paintedScenery->texture);
            }
        }
        int clouds=deep&&depthMode>0.0f?(int)artwork:0;
        SkyUniforms uniforms{};
        uniforms.optical[0]=settings.celestialGlare?std::clamp(settings.solarDazzleIntensity*.01f,0.f,1.f):0.f;
        uniforms.optical[1]=atmosphericOpticsActive()?1.f:0.f;
        uniforms.optical[2]=atmosphericCloudCoverage();
        // Require the validated atmospheric background; do not paint stars
        // onto an unresolved stock/custom panorama or a transferred Hell sky.
        if(atmosphere) {
            uniforms.optical[3]=atmosphericNightStars(skyArt);
            uniforms.celestialOptions[0]=atmosphericTwilight(skyArt);
            const auto mars=marsSkyOptics(skyArt,dystopianProfileFor(skyArt)==3&&deimosHDReady());
            std::copy(mars.begin(),mars.end(),uniforms.celestialOptions.begin()+1);
        }
        auto *legacy=uniforms.legacy;
        legacy[0]=(float)skyMode;
        legacy[1]=skyArt.livingProfile==LS_SKY?(float)skyArt.livingVariant:0.0f;
        legacy[2]=eclipse?1.0f:0.0f;
        legacy[3]=depthMode;
        legacy[4]=(float)clouds;
        legacy[5]=deep?1.0f:0.0f;
        legacy[6]=activeCelestial==CelestialSource::BloodEclipse?1.f:0.f;
        // 1 is manual moon; 2+share is cycle moon. Negative carries eclipse corona
        // transmission. Slot 7 was std140 padding, not a new uniform block.
        const float lunarShare=atmosphericMoonShare();
        legacy[7]=eclipse?-(settings.eclipsePresentation>0?std::clamp(liveCelestialTransmission(),0.f,1.f):std::clamp(sunWeatherFactor,0.35f,1.f)):
            settings.sun&&activeCelestial==CelestialSource::Moon?1.f:doom_cycle::encodeCycleMoon(lunarShare);
        if(depthScene||atmosphere)std::copy(skyDepthOrigin.begin(),skyDepthOrigin.end(),legacy+8);
        if(depthScene) {
            legacy[11]=depthScene->firstRow;
            std::copy(depthScene->shells.begin(),depthScene->shells.end(),legacy+12);
        }
        if(atmosphere) {
            auto pack=[](const std::array<float,3> &color,float value) {
                return std::array<float,4>{color[0],color[1],color[2],value};
            };
            uniforms.horizon=pack(atmosphere->horizon,atmosphere->coverage);
            uniforms.zenith=pack(atmosphere->zenith,1.0f);
            uniforms.dark=pack(atmosphere->cloudDark,atmosphere->nearOpacity);
            uniforms.middle=pack(atmosphere->cloudMiddle,atmosphere->farOpacity);
            uniforms.light=pack(atmosphere->cloudLight,atmosphere->windSpeed);
            // Existing Clear/Dusk profiles already incorporate storm coverage.
            // Original cloudy profiles get a modest cloud-density lift.
            const float front=uniforms.optical[2];
            if(front>0.f&&!automaticCloudSky(skyArt)&&settings.doom2SkyVariant==0) {
                uniforms.horizon[3]=std::clamp(uniforms.horizon[3]+.25f*front,0.f,1.f);
                uniforms.dark[3]=std::clamp(uniforms.dark[3]+.18f*front,0.f,1.f);
                uniforms.middle[3]=std::clamp(uniforms.middle[3]+.14f*front,0.f,1.f);
            }
            // Only presentation interpolates the existing Dusk palette.
            // The validated clear reference, its ray direction and its cache
            // identity remain constant for the whole clock cycle.
            if(uniforms.celestialOptions[0]>0.f&&automaticCloudSky(skyArt)&&supportsCloudSkyPreset(atmosphere->kind)) {
                const auto dusk=brownSkyAtmosphere(*atmosphere,2,atmosphericSkyStorm());
                const float t=uniforms.celestialOptions[0];
                auto blend=[t](auto &target,const auto &color,float alpha) {
                    for(int i=0;i<3;++i)target[i]+=(color[i]-target[i])*t;
                    target[3]+=(alpha-target[3])*t;
                };
                blend(uniforms.horizon,dusk.horizon,dusk.coverage);
                blend(uniforms.zenith,dusk.zenith,1.f);
                blend(uniforms.dark,dusk.cloudDark,dusk.nearOpacity);
                blend(uniforms.middle,dusk.cloudMiddle,dusk.farOpacity);
                blend(uniforms.light,dusk.cloudLight,dusk.windSpeed);
            }
            if(artwork==SkyArtwork::BurningCity&&atmosphericRainActive()) {
                auto rainTint=[](auto &layer) {
                    const float luma=.299f*layer[0]+.587f*layer[1]+.114f*layer[2];
                    layer[0]=luma*.88f;layer[1]=luma*.98f;layer[2]=luma*1.10f;
                };
                rainTint(uniforms.dark);rainTint(uniforms.middle);rainTint(uniforms.light);
            }
            uniforms.projection={atmosphere->nearAltitude,atmosphere->nearScale,atmosphere->farScale,atmosphere->paintedSky};
            uniforms.wind={skyAtmosphereHeading[0],skyAtmosphereHeading[1],atmosphere->horizonFade,atmosphere->sceneryHaze};
            if(depthScene)uniforms.scenery={depthScene->farRadius,depthScene->farFirstRow,
                                           float(depthScene->style),depthScene->style==SkyDepthScene::Style::ShapedTerrain?
                                               depthScene->terrainExtinction:depthScene->backdropOpacity};
            if(paintedScenery)uniforms.scenery={0,paintedScenery->firstRow,0,1};
        }
        const bool suppressCityFire=artwork==SkyArtwork::BurningCity&&atmosphericRainActive();
        if(!suppressCityFire&&depthScene&&depthScene->mist)uniforms.fireSmoke=*depthScene->mist;
        else if(!suppressCityFire&&settings.skyFireSmoke&&(deep||atmosphere)) {
            if(const auto *effects=skyFireSmokeData(skyArt,uniforms.scenery[0]>0.f)) {
                uniforms.fireSmoke=*effects;
                std::copy(skyDepthOrigin.begin(),skyDepthOrigin.end(),legacy+8);
                uniforms.wind[0]=skyAtmosphereHeading[0];
                uniforms.wind[1]=skyAtmosphereHeading[1];
            }
        }
        setDystopian(uniforms,skyArt,false);
        uniforms.dystopianPass[0]=float(opticalPass);
        SDL_PushGPUFragmentUniformData(command,3,&uniforms,sizeof(uniforms));
        bindSkyImages(pass,skyArt,depthArt,uniforms.dystopianPass[1]>0.f,int(uniforms.dystopian[0]));
}

void drawWorld(SDL_GPUCommandBuffer *command,SDL_GPURenderPass *pass,SDL_GPUGraphicsPipeline *opaque,SDL_GPUGraphicsPipeline *skySurface,
               SDL_GPUGraphicsPipeline *sky,SDL_GPUGraphicsPipeline *world,SDL_GPUTexture *reflection,
               SDL_GPUGraphicsPipeline *coverage,SDL_GPUGraphicsPipeline *cutout,bool sprites) {
    SDL_BindGPUGraphicsPipeline(pass,opaque);bindWorld(pass,reflection);
    for(const auto &batch:batches) if(opaqueBatch(batch)) {bindSurface(command,pass,batch.first,3);drawVertices(pass,batch.second);}
    auto bindSky=[&](int texture){bindSceneSky(command,pass,texture);};
    if(!skyVertices.empty()) {
        SDL_BindGPUGraphicsPipeline(pass,skySurface);bindSky(skytexture);
        drawVertices(pass,skyVertices);
    }
    for(const auto &batch:transferredSkies)if(!batch.second.empty()){
        SDL_BindGPUGraphicsPipeline(pass,skySurface);bindSky(batch.first);drawVertices(pass,batch.second);
    }
    SDL_BindGPUGraphicsPipeline(pass,sky);
    bindSky(skytexture);
    SDL_DrawGPUPrimitives(pass,3,1,0,0);
    float skyBlendReset[36]={};
    SDL_PushGPUFragmentUniformData(command,3,skyBlendReset,sizeof(skyBlendReset));
    auto cutouts=[&](SDL_GPUGraphicsPipeline *pipeline) {
        SDL_BindGPUGraphicsPipeline(pass,pipeline);bindWorld(pass,reflection);
        for(const auto &batch:batches) {
            if(batch.second.empty()||footprint::blendedBatch(batch.first)||(batch.second.front().mode&MODE_SPRITE)||images.at(batch.first).opaque)continue;
            bindSurface(command,pass,batch.first,3);drawVertices(pass,batch.second);
        }
    };
    if(coverage&&cutout) {cutouts(coverage);cutouts(cutout);}
    else cutouts(world);
    if(sprites) {
        // Wet floor masks blend against the already shaded floor without writing depth.
        bool wetPipelineBound=false;
        for(int stage=0;stage<3;++stage) {
            const auto batch=batches.find(footprint::imageBase+stage);
            if(batch==batches.end()||batch->second.empty())continue;
            if(!wetPipelineBound) {
                SDL_BindGPUGraphicsPipeline(pass,world==reflectWorldPipeline?reflectTranslucentPipeline:translucentPipeline);
                bindWorld(pass,reflection);
                wetPipelineBound=true;
            }
            bindSurface(command,pass,batch->first,3);
            drawVertices(pass,batch->second);
        }
        SDL_BindGPUGraphicsPipeline(pass,world);bindWorld(pass,reflection);
    }
    for(const auto &batch:batches) {
        if(!sprites||batch.second.empty()||!(batch.second.front().mode&MODE_SPRITE))continue;
        bindSurface(command,pass,batch.first,3);drawVertices(pass,batch.second);
    }
    if(sprites)drawVoxels(command,pass,voxelDraws,world==reflectWorldPipeline);
    SDL_BindGPUGraphicsPipeline(pass,world==reflectWorldPipeline?reflectTranslucentPipeline:translucentPipeline);bindWorld(pass,reflection);
    for(const auto &batch:translucentWorld) {
        if(batch.vertices.empty()||(!sprites&&(batch.vertices.front().mode&MODE_SPRITE)))continue;
        bindSurface(command,pass,batch.texture,3);drawVertices(pass,batch.vertices);
    }
    float noBlend[36]={};SDL_PushGPUFragmentUniformData(command,3,noBlend,sizeof(noBlend));
}
void drawOverlays(SDL_GPUCommandBuffer *command,SDL_GPURenderPass *pass,const FrameView &view,
                  const std::vector<SpriteDraw> &weapons,const std::vector<Vertex> &hud,const std::vector<Vertex> &cross,bool depth) {
    SDL_Rect full={0,0,width,height};
    setView(pass,0,view.uiY,width,view.uiHeight,&full);
    if(worldPending&&!weapons.empty()) {
        SDL_BindGPUGraphicsPipeline(pass,depth?weaponPipeline:overlayWeaponPipeline);bindWorld(pass,nullptr);
        // No crossfade, then what the weapon sees around it.
        float blend[36]={};std::copy(weaponProbe,weaponProbe+24,blend+4);
        SDL_PushGPUFragmentUniformData(command,3,blend,sizeof(blend));
        for(const auto &draw:weapons) {
            SDL_BindGPUGraphicsPipeline(pass,draw.additive?(depth?weaponAddPipeline:overlayWeaponAddPipeline):(depth?weaponPipeline:overlayWeaponPipeline));
            SDL_GPUTextureSamplerBinding image[]={{gpu(draw.image->texture),linearRepeat},{paletteTexture,nearestClamp},{gpu(draw.image->texture),linearRepeat}};
            SDL_BindGPUFragmentSamplers(pass,0,image,3);drawVertices(pass,draw.vertices);
        }
    }
    setView(pass,0,view.uiY,width,view.uiHeight,&full);
    SDL_BindGPUGraphicsPipeline(pass,depth?hudPipeline:overlayHudPipeline);
    SDL_GPUTextureSamplerBinding hudImage={hudTexture,nearestClamp};
    SDL_BindGPUFragmentSamplers(pass,0,&hudImage,1);
    drawVertices(pass,hud);
    if(!cross.empty()) {
        setView(pass,view.worldX,view.worldY,view.worldW,view.worldH,&full);
        SDL_BindGPUGraphicsPipeline(pass,depth?solidPipeline:overlaySolidPipeline);drawVertices(pass,cross);
    }
}
void releaseFrameUploads() {
    for(auto &v:voxelBuffers)release(v.second.buffer,SDL_ReleaseGPUBuffer);voxelBuffers.clear();voxelBufferBytes=0;
    for(auto& entry:residentVertices)release(entry.second.arena.buffer,SDL_ReleaseGPUBuffer);
    residentVertices.clear();residentBindings.clear();uploadSerial=0;
    for(Arena *a:{&vertexArena,&blockerArena,&sectorArena}) {release(a->buffer,SDL_ReleaseGPUBuffer);a->capacity=0;}
    release(frameTransfer,SDL_ReleaseGPUTransferBuffer);frameTransferCapacity=0;
}
} // namespace gpu3d
