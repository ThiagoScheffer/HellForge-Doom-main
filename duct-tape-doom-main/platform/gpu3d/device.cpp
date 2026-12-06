/* The SDL_gpu device: creation and shutdown, samplers, the fixed textures,
   texture uploads, and the texture hooks the scene builds with (scene3d.h). */
#include "internal.h"
#include "../performance_trace.h"
#include "../scene3d/blood_contamination.generated.h"
#include "../scene3d/visor_art.generated.h"

namespace gpu3d {
SDL_GPUDevice *device;
SDL_GPUShaderFormat shaderFormat;
static SDL_GPUCommandBuffer *uploadCommand; // Texture uploads, submitted before the frame that uses them.
SDL_GPUTextureFormat depthFormat,swapchainFormat;
int maxSamples=1;bool forceSingleSample=false;
SDL_GPUSampler *linearRepeat,*linearClamp,*nearestClamp,*opticalSampler;
SDL_GPUSampler *dystopianSampler,*marsSampler,*liquidMaterialSampler;
SDL_GPUTexture *settingsTexture,*hudTexture,*paletteTexture,*paletteLUT,*dummySeam,*dummyContact,*dummyBake,*dummyBakeArray,*dummyRelief,*solidTexel,*visorAtlas;
static std::array<unsigned,256> paletteKey;
GpuTextureRef unifiedVisorArt;
static bool visorArtAttempted=false;
void ensureUnifiedVisorArt(){
    if(unifiedVisorArt||visorArtAttempted)return;
    visorArtAttempted=true;
    using namespace doom_visor_art;
    std::vector<unsigned char> bytes(pngSize);
    for(unsigned i=0;i<pngSize;i+=chunkSize)std::memcpy(bytes.data()+i,chunks[i/chunkSize],std::min(chunkSize,pngSize-i));
    SDL_IOStream *io=SDL_IOFromConstMem(bytes.data(),bytes.size());
    SDL_Surface *png=io?SDL_LoadPNG_IO(io,true):nullptr;
    SDL_Surface *rgba=png&&png->w==1537&&png->h==528?SDL_ConvertSurface(png,SDL_PIXELFORMAT_RGBA32):nullptr;
    SDL_DestroySurface(png);
    if(rgba){unifiedVisorArt=gpuCreateTexture(GpuFormat::RGBA8,rgba->w,rgba->h,rgba->pixels,rgba->pitch);SDL_DestroySurface(rgba);}
    if(!unifiedVisorArt)fprintf(stderr,"Visor frame unavailable; using clear glass and instruments.\n");
}
SDL_GPUTexture *createTexture(SDL_GPUTextureFormat format,int w,int h,SDL_GPUTextureUsageFlags usage,
                              SDL_GPUSampleCount samples,SDL_GPUTextureType type,int depth) {
    SDL_GPUTextureCreateInfo info={};
    info.type=type;info.format=format;info.usage=usage;info.width=(Uint32)w;info.height=(Uint32)h;
    info.layer_count_or_depth=(Uint32)depth;info.num_levels=1;info.sample_count=samples;
    return SDL_CreateGPUTexture(device,&info);
}
// Uploads go through their own command buffer so they can be recorded at any
// point, even while the frame is inside a render pass.
static bool upload(SDL_GPUTexture *texture,int w,int h,int depth,const void *pixels,Uint32 bytes,Uint32 pixelsPerRow,Uint32 layer=0,bool cycle=true) {
    SDL_GPUTransferBufferCreateInfo info={SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,bytes,0};
    SDL_GPUTransferBuffer *transfer=SDL_CreateGPUTransferBuffer(device,&info);
    if(!transfer)return false;
    void *mapped=SDL_MapGPUTransferBuffer(device,transfer,false);
    if(!mapped) {
        SDL_ReleaseGPUTransferBuffer(device,transfer);
        return false;
    }
    memcpy(mapped,pixels,bytes);
    SDL_UnmapGPUTransferBuffer(device,transfer);
    if(!uploadCommand)uploadCommand=SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUCopyPass *copy=uploadCommand?SDL_BeginGPUCopyPass(uploadCommand):nullptr;
    if(!copy) {
        SDL_ReleaseGPUTransferBuffer(device,transfer);
        return false;
    }
    SDL_GPUTextureTransferInfo source={transfer,0,pixelsPerRow,(Uint32)h};
    SDL_GPUTextureRegion target={};
    target.texture=texture;target.layer=layer;target.w=(Uint32)w;target.h=(Uint32)h;target.d=(Uint32)depth;
    SDL_UploadToGPUTexture(copy,&source,&target,cycle);
    SDL_EndGPUCopyPass(copy);
    SDL_ReleaseGPUTransferBuffer(device,transfer);
    return true;
}
void flushUploads() {
    if(uploadCommand&&!SDL_SubmitGPUCommandBuffer(uploadCommand))
        fprintf(stderr,"GPU upload failed: %s\n",SDL_GetError());
    uploadCommand=nullptr;
}
void updatePaletteLUT(const unsigned *palette) {
    if(paletteLUT&&std::equal(palette,palette+256,paletteKey.begin()))return;
    std::copy(palette,palette+256,paletteKey.begin());
    // Damage and pickup flashes step through the same few palettes, and each
    // table takes millions of color tests: keep every one met (Doom has 14;
    // a gamma change brings new ones, so the oldest go past a few dozen).
    static std::vector<std::pair<std::array<unsigned,256>,std::vector<unsigned>>> tables;
    auto found=std::find_if(tables.begin(),tables.end(),[&](const auto &t){return t.first==paletteKey;});
    if(found==tables.end()) {
        if(tables.size()>=32)tables.erase(tables.begin());
        tables.push_back({paletteKey,paletteLUTColors(palette)});
        found=tables.end()-1;
    }
    const std::vector<unsigned> &colors=found->second;
    if(!paletteLUT)paletteLUT=createTexture(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,32,32,SDL_GPU_TEXTUREUSAGE_SAMPLER,
        SDL_GPU_SAMPLECOUNT_1,SDL_GPU_TEXTURETYPE_3D,32);
    if(!paletteLUT)I_Error((char*)"Could not allocate palette lookup");
    if(!upload(paletteLUT,32,32,32,colors.data(),(Uint32)(colors.size()*4),32))
        I_Error((char*)"Could not upload the palette lookup: %s",SDL_GetError());
}
static SDL_GPUSampler *sampler(SDL_GPUFilter filter,SDL_GPUSamplerAddressMode address,bool mips=false) {
    SDL_GPUSamplerCreateInfo info={};
    info.min_filter=info.mag_filter=filter;
    info.mipmap_mode=mips?SDL_GPU_SAMPLERMIPMAPMODE_LINEAR:SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.max_lod=mips?16.f:0.f;
    info.address_mode_u=info.address_mode_v=info.address_mode_w=address;
    return SDL_CreateGPUSampler(device,&info);
}
} // namespace gpu3d

using namespace gpu3d;
GpuTexture::~GpuTexture() {if(texture&&device)SDL_ReleaseGPUTexture(device,texture);}
GpuTextureRef gpuCreateTexture(GpuFormat format,int w,int h,const void *pixels,int bytesPerRow,int levels) {
    SDL_GPUTextureFormat textureFormat=format==GpuFormat::R8?SDL_GPU_TEXTUREFORMAT_R8_UNORM:format==GpuFormat::RG8?SDL_GPU_TEXTUREFORMAT_R8G8_UNORM:
        format==GpuFormat::RGBA8?SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM;
    int pixelBytes=format==GpuFormat::R8?1:format==GpuFormat::RG8?2:format==GpuFormat::RGBA8?4:8;
    if(levels<=1) {
        SDL_GPUTexture *texture=createTexture(textureFormat,w,h,SDL_GPU_TEXTUREUSAGE_SAMPLER);
        if(!texture)return nullptr;
        if(!upload(texture,w,h,1,pixels,(Uint32)(bytesPerRow*h),(Uint32)(bytesPerRow/pixelBytes))) {
            SDL_ReleaseGPUTexture(device,texture);
            return nullptr;
        }
        return GpuTextureRef(new GpuTexture{texture});
    }
    SDL_GPUTextureCreateInfo info={};
    info.type=SDL_GPU_TEXTURETYPE_2D;info.format=textureFormat;info.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width=(Uint32)w;info.height=(Uint32)h;info.layer_count_or_depth=1;info.num_levels=(Uint32)levels;info.sample_count=SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUTexture *texture=SDL_CreateGPUTexture(device,&info);
    if(!texture)return nullptr;
    Uint32 bytes=0;
    for(int level=0;level<levels;++level)bytes+=(Uint32)(std::max(1,w>>level)*std::max(1,h>>level)*pixelBytes);
    SDL_GPUTransferBufferCreateInfo transferInfo={SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,bytes,0};
    SDL_GPUTransferBuffer *transfer=SDL_CreateGPUTransferBuffer(device,&transferInfo);
    if(!transfer) {SDL_ReleaseGPUTexture(device,texture);return nullptr;}
    void *mapped=SDL_MapGPUTransferBuffer(device,transfer,false);
    if(!mapped) {
        SDL_ReleaseGPUTransferBuffer(device,transfer);
        SDL_ReleaseGPUTexture(device,texture);
        return nullptr;
    }
    memcpy(mapped,pixels,bytes);
    SDL_UnmapGPUTransferBuffer(device,transfer);
    if(!uploadCommand)uploadCommand=SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUCopyPass *copy=uploadCommand?SDL_BeginGPUCopyPass(uploadCommand):nullptr;
    if(!copy) {
        SDL_ReleaseGPUTransferBuffer(device,transfer);
        SDL_ReleaseGPUTexture(device,texture);
        return nullptr;
    }
    Uint32 offset=0;
    for(int level=0;level<levels;++level) {
        Uint32 lw=(Uint32)std::max(1,w>>level),lh=(Uint32)std::max(1,h>>level);
        SDL_GPUTextureTransferInfo source={transfer,offset,lw,lh};
        SDL_GPUTextureRegion target={};
        target.texture=texture;target.mip_level=(Uint32)level;target.w=lw;target.h=lh;target.d=1;
        SDL_UploadToGPUTexture(copy,&source,&target,false);
        offset+=lw*lh*(Uint32)pixelBytes;
    }
    SDL_EndGPUCopyPass(copy);
    SDL_ReleaseGPUTransferBuffer(device,transfer);
    return GpuTextureRef(new GpuTexture{texture});
}
GpuTextureRef gpuCreateBakeTexture(int w,int h,const void *base,const void *celestial) {
    // Each upload addresses exactly one array layer. Cycling the second upload
    // could discard the first layer, so both uploads target the same resource.
    SDL_GPUTexture *texture=createTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,w,h,
        SDL_GPU_TEXTUREUSAGE_SAMPLER,SDL_GPU_SAMPLECOUNT_1,SDL_GPU_TEXTURETYPE_2D_ARRAY,celestial?2:1);
    if(!texture)return nullptr;
    GpuTextureRef result(new GpuTexture{texture});
    const Uint32 bytes=(Uint32)((size_t)w*h*4);
    if(!upload(texture,w,h,1,base,bytes,(Uint32)w,0,false)||
       (celestial&&!upload(texture,w,h,1,celestial,bytes,(Uint32)w,1,false)))return nullptr;
    return result;
}
bool gpuUpdateTexture(const GpuTextureRef &texture,GpuFormat format,const std::vector<std::array<int,4>> &rects,const void *pixels,int bytesPerRow,int layer) {
    if(!texture||!device||rects.empty())return false;
    int pixelBytes=format==GpuFormat::R8?1:format==GpuFormat::RG8?2:format==GpuFormat::RGBA8?4:8;
    Uint32 bytes=0;
    for(const auto &r:rects)bytes+=(Uint32)(r[2]*r[3]*pixelBytes);
    if(!bytes)return false;
    SDL_GPUTransferBufferCreateInfo info={SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,bytes,0};
    SDL_GPUTransferBuffer *transfer=SDL_CreateGPUTransferBuffer(device,&info);
    if(!transfer) {fprintf(stderr,"GPU upload failed: %s\n",SDL_GetError());return false;}
    byte *mapped=(byte*)SDL_MapGPUTransferBuffer(device,transfer,false);
    if(!mapped) {
        SDL_ReleaseGPUTransferBuffer(device,transfer);
        return false;
    }
    Uint32 offset=0;
    for(const auto &r:rects)for(int row=0;row<r[3];++row) {
        memcpy(mapped+offset,(const byte*)pixels+(size_t)(r[1]+row)*bytesPerRow+(size_t)r[0]*pixelBytes,(size_t)r[2]*pixelBytes);
        offset+=(Uint32)(r[2]*pixelBytes);
    }
    SDL_UnmapGPUTransferBuffer(device,transfer);
    if(!uploadCommand)uploadCommand=SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUCopyPass *copy=uploadCommand?SDL_BeginGPUCopyPass(uploadCommand):nullptr;
    if(!copy) {
        SDL_ReleaseGPUTransferBuffer(device,transfer);
        return false;
    }
    offset=0;
    for(const auto &r:rects) {
        if(r[2]<=0||r[3]<=0)continue;
        SDL_GPUTextureTransferInfo source={transfer,offset,(Uint32)r[2],(Uint32)r[3]};
        SDL_GPUTextureRegion target={};
        target.texture=texture->texture;target.layer=(Uint32)layer;target.x=(Uint32)r[0];target.y=(Uint32)r[1];target.w=(Uint32)r[2];target.h=(Uint32)r[3];target.d=1;
        // No cycling: the rest of the texture must keep its contents.
        SDL_UploadToGPUTexture(copy,&source,&target,false);
        offset+=(Uint32)(r[2]*r[3]*pixelBytes);
    }
    SDL_EndGPUCopyPass(copy);
    SDL_ReleaseGPUTransferBuffer(device,transfer);
    return true;
}
int gpuMaxSamples() {return maxSamples;}
bool platformReadMask(const char *path,int w,int h,std::vector<float> &values) {
    const size_t count=doom_material_light::maskSize(w,h);
    if(!count)return false;
    SDL_IOStream *stream=SDL_IOFromFile(path,"rb");
    if(!stream)return false;
    const byte signature[]={137,'P','N','G',13,10,26,10,0,0,0,13,'I','H','D','R'};
    byte header[24];
    const auto dimension=[&](int offset) {
        uint32_t value=0;
        for(int i=0;i<4;++i)value=(value<<8)|header[offset+i];
        return value;
    };
    if(SDL_ReadIO(stream,header,sizeof(header))!=sizeof(header)||memcmp(header,signature,sizeof(signature))||
        dimension(16)!=(uint32_t)w||dimension(20)!=(uint32_t)h||SDL_SeekIO(stream,0,SDL_IO_SEEK_SET)!=0) {
        SDL_CloseIO(stream);
        return false;
    }
    SDL_Surface *loaded=SDL_LoadPNG_IO(stream,true);
    SDL_Surface *surface=loaded&&loaded->w==w&&loaded->h==h?SDL_ConvertSurface(loaded,SDL_PIXELFORMAT_RGBA32):nullptr;
    SDL_DestroySurface(loaded);
    bool valid=surface&&surface->w==w&&surface->h==h;
    if(valid) {
        values.resize(count);
        for(int y=0;y<h;++y) {
            const byte *row=(const byte*)surface->pixels+(size_t)y*surface->pitch;
            for(int x=0;x<w;++x) {
                const byte *p=row+x*4;
                values[(size_t)y*w+x]=(p[0]+p[1]+p[2])/(3.0f*255.0f)*(p[3]/255.0f);
            }
        }
    }
    SDL_DestroySurface(surface);
    return valid;
}

// Mailbox presents the newest completed frame at refresh without tearing,
// instead of queuing old frames behind a missed FIFO refresh. Fall back to
// ordinary vsync on drivers without mailbox support.
static void configurePresentMode(SDL_Window *window,bool profiling) {
    SDL_GPUPresentMode mode=SDL_GPU_PRESENTMODE_VSYNC;
    if(profiling&&SDL_WindowSupportsGPUPresentMode(device,window,SDL_GPU_PRESENTMODE_IMMEDIATE))mode=SDL_GPU_PRESENTMODE_IMMEDIATE;
    else if(!M_CheckParm((char*)"-fifo-present")&&SDL_WindowSupportsGPUPresentMode(device,window,SDL_GPU_PRESENTMODE_MAILBOX))mode=SDL_GPU_PRESENTMODE_MAILBOX;
    if(!SDL_SetGPUSwapchainParameters(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,mode)&&mode!=SDL_GPU_PRESENTMODE_VSYNC) {
        mode=SDL_GPU_PRESENTMODE_VSYNC;SDL_SetGPUSwapchainParameters(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,mode);
    }
    fprintf(stderr,"GPU presentation: %s.\n",mode==SDL_GPU_PRESENTMODE_MAILBOX?"mailbox (tear-free)":mode==SDL_GPU_PRESENTMODE_IMMEDIATE?"immediate (profiler)":"FIFO vsync");
    if(!profiling)performance::identify(SDL_GetGPUDeviceDriver(device),
        SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device),SDL_PROP_GPU_DEVICE_NAME_STRING,nullptr),
        mode==SDL_GPU_PRESENTMODE_MAILBOX?"mailbox":mode==SDL_GPU_PRESENTMODE_IMMEDIATE?"immediate":"fifo",
        mode!=SDL_GPU_PRESENTMODE_IMMEDIATE);
}

int I_Render3DInit(SDL_Window *window) {
    bool debug=M_CheckParm((char*)"-gpudebug")!=0;
    // SDL picks Metal on macOS and Vulkan elsewhere; SDL_GPU_DRIVER overrides it.
    device=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV|SDL_GPU_SHADERFORMAT_MSL,debug,nullptr);
    if(!device) {fprintf(stderr,"GPU renderer unavailable: %s\n",SDL_GetError());return 0;}
    shaderFormat=(SDL_GetGPUShaderFormats(device)&SDL_GPU_SHADERFORMAT_SPIRV)?SDL_GPU_SHADERFORMAT_SPIRV:SDL_GPU_SHADERFORMAT_MSL;
    if(!SDL_ClaimWindowForGPUDevice(device,window)) {
        fprintf(stderr,"GPU renderer: %s\n",SDL_GetError());
        SDL_DestroyGPUDevice(device);device=nullptr;return 0;
    }
    configurePresentMode(window,false);
    swapchainFormat=SDL_GetGPUSwapchainTextureFormat(device,window);
    const auto sampled=SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER;
    depthFormat=SDL_GPUTextureSupportsFormat(device,SDL_GPU_TEXTUREFORMAT_D32_FLOAT,SDL_GPU_TEXTURETYPE_2D,sampled)?
        SDL_GPU_TEXTUREFORMAT_D32_FLOAT:SDL_GPU_TEXTUREFORMAT_D24_UNORM;
    for(auto [count,samples]:{std::pair{SDL_GPU_SAMPLECOUNT_8,8},{SDL_GPU_SAMPLECOUNT_4,4},{SDL_GPU_SAMPLECOUNT_2,2}})
        if(SDL_GPUTextureSupportsSampleCount(device,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,count)&&
           SDL_GPUTextureSupportsSampleCount(device,depthFormat,count)) {maxSamples=samples;break;}
    // -gpumsaa 1 keeps the single-sample path whatever the setting says.
    int msaa=M_CheckParm((char*)"-gpumsaa");
    forceSingleSample=msaa&&msaa+1<myargc&&atoi(myargv[msaa+1])==1;
    linearRepeat=sampler(SDL_GPU_FILTER_LINEAR,SDL_GPU_SAMPLERADDRESSMODE_REPEAT);
    liquidMaterialSampler=sampler(SDL_GPU_FILTER_LINEAR,SDL_GPU_SAMPLERADDRESSMODE_REPEAT,true);
    linearClamp=sampler(SDL_GPU_FILTER_LINEAR,SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
    nearestClamp=sampler(SDL_GPU_FILTER_NEAREST,SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
    // Optical presentation needs the full mip chain even with broad Glow off.
    opticalSampler=sampler(SDL_GPU_FILTER_LINEAR,SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,true);
    if(!opticalSampler)fprintf(stderr,"Optical effects: mip sampler unavailable; disabling optical halos.\n");
    dystopianSampler=sampler(SDL_GPU_FILTER_LINEAR,SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,true);
    if(!dystopianSampler)fprintf(stderr,"Dystopian Ambient: atlas sampler unavailable, using procedural scenery.\n");
    marsSampler=sampler(SDL_GPU_FILTER_LINEAR,SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,true);
    if(!marsSampler)fprintf(stderr,"Mars artwork: mip sampler unavailable; using linear base-level filtering.\n");
    if(!linearRepeat||!linearClamp||!nearestClamp||!createPipelines()) {I_Render3DShutdown();return 0;}
    hudTexture=createTexture(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,SCREENWIDTH,SCREENHEIGHT*3,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    settingsTexture=createTexture(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,DOOM_SETTINGS_WIDTH,DOOM_SETTINGS_HEIGHT,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    paletteTexture=createTexture(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,256,1,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    dummySeam=createTexture(SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM,1,1,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    dummyContact=createTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,1,1,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    dummyBake=createTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,1,1,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    dummyBakeArray=createTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,1,1,SDL_GPU_TEXTUREUSAGE_SAMPLER,
        SDL_GPU_SAMPLECOUNT_1,SDL_GPU_TEXTURETYPE_2D_ARRAY,1);
    dummyRelief=createTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,1,1,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    solidTexel=createTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,1,1,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if(!settingsTexture||!hudTexture||!paletteTexture||!dummySeam||!dummyContact||!dummyBake||!dummyBakeArray||!dummyRelief||!solidTexel) {I_Render3DShutdown();return 0;}
    std::array<byte,8> zero={};const byte covered[4]={0,255,0,255}; // Index 0, full coverage, no emission.
    const byte level[4]={128,128,0,255}; // No slope, no grain.
    if(!upload(dummySeam,1,1,1,zero.data(),8,1)||!upload(dummyContact,1,1,1,zero.data(),4,1)||
       !upload(dummyBake,1,1,1,zero.data(),4,1)||!upload(dummyBakeArray,1,1,1,zero.data(),4,1,0,false)||!upload(dummyRelief,1,1,1,level,4,1)||
       !upload(solidTexel,1,1,1,covered,4,1))
        I_Error((char*)"Could not upload the default GPU textures: %s",SDL_GetError());
    visorAtlas=createTexture(SDL_GPU_TEXTUREFORMAT_R8_UNORM,doom_bcont::atlasWidth,doom_bcont::atlasHeight,SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if(visorAtlas) {
        auto pixels=doom_bcont::atlas();
        if(!upload(visorAtlas,doom_bcont::atlasWidth,doom_bcont::atlasHeight,1,pixels.data(),Uint32(pixels.size()),doom_bcont::atlasWidth))release(visorAtlas);
    }
    if(!visorAtlas)fprintf(stderr,"Visor: BCONT atlas unavailable; using Classic contamination.\n");
    buildCloudTexture();
    flushUploads();
    sceneInit(window);
    applySettings();
    applySampleCount();
    applyPerformanceTraceSettings();
    fprintf(stderr,"GPU renderer: %s; up to %dx MSAA, native pixels, widescreen and depth-tested 3D.\n",
        SDL_GetGPUDeviceDriver(device),maxSamples);
    return 1;
}
void I_Render3DShutdown(void) {
    performance::shutdown();
    if(device)SDL_WaitForGPUIdle(device);
    sceneShutdown();
    unifiedVisorArt.reset();visorArtAttempted=false;
    flushUploads();
    releaseTargets();releaseReflection();width=height=0;
    for(SDL_GPUTexture **t:{&settingsTexture,&hudTexture,&paletteTexture,&paletteLUT,&dummySeam,&dummyContact,&dummyBake,&dummyBakeArray,&dummyRelief,&solidTexel,&visorAtlas})release(*t);
    releasePipelines();
    for(SDL_GPUSampler **s:{&linearRepeat,&linearClamp,&nearestClamp,&opticalSampler,&dystopianSampler,&marsSampler,&liquidMaterialSampler})release(*s,SDL_ReleaseGPUSampler);
    releaseFrameUploads();releaseLoading();
    if(device) {
        if(gameWindow)SDL_ReleaseWindowFromGPUDevice(device,gameWindow);
        SDL_DestroyGPUDevice(device);
    }
    device=nullptr;
}
void I_Render3DProfile(int enabled,unsigned skip) {
    profile.skip=enabled?skip:0;
    if(profile.enabled==(enabled!=0)||!device)return;
    if(settings.performanceTrace)performance::boundary(SDL_GetTicksNS(),enabled?"benchmark_started":"benchmark_ended");
    performance::suspendEngine(enabled!=0);
    profile.enabled=enabled!=0;
    configurePresentMode(gameWindow,profile.enabled);
}
