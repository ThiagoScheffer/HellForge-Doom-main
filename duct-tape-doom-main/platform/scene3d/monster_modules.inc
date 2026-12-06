/* HELLFORGE external monster resource bank. Included by geometry.cpp.
 * Archives never enter the global WAD namespace or execute script definitions. */
static std::map<int,std::unique_ptr<doommod::TextureBank>> monsterModuleBanks;
static std::set<int> monsterModuleFailed;
static doommod::TextureBank *monsterModuleBank(int id){
    if(monsterModuleFailed.count(id))return nullptr;
    auto old=monsterModuleBanks.find(id);if(old!=monsterModuleBanks.end())return old->second.get();
    char path[1024];if(!P_AbyssalModuleAssetPath(id,path,sizeof path))return nullptr;
    const int pal=W_CheckNumForName((char*)"PLAYPAL");if(pal<0)return nullptr;
    try{
        auto bank=std::make_unique<doommod::TextureBank>((const byte*)W_CacheLumpNum(pal,PU_CACHE));
        bank->addArchive(path);unsigned frames=0;size_t bytes=0;std::set<std::string> unique;
        for(const auto &f:hf_monsters::frames)if(f.id==id){++frames;if(!unique.insert(f.name).second)continue;
            const auto &im=bank->image(f.name);
            if(im.width<=0||im.height<=0||im.width>512||im.height>512||
               im.left < -512||im.left>512||im.top < -512||im.top>512||
               im.pixels.size()!=size_t(im.width)*size_t(im.height)*2)
                throw std::runtime_error("Invalid required monster sprite");
            bytes+=im.pixels.size();if(bytes>16u*1024u*1024u)throw std::runtime_error("Monster sprite budget exceeded");
        }
        if(!frames)throw std::runtime_error("No registered monster frames");
        auto *result=bank.get();monsterModuleBanks.emplace(id,std::move(bank));
        std::fprintf(stderr,"Abyssal module %d: %zu sprites, %zu bytes loaded\n",id,unique.size(),bytes);return result;
    }catch(const std::exception &e){monsterModuleFailed.insert(id);std::fprintf(stderr,"Abyssal module %d disabled: %s\n",id,e.what());return nullptr;}
}
uint32_t monsterModuleAssetMask(){uint32_t mask=0;for(int id=ABYSSAL_MODULE_FIRST;id<=ABYSSAL_MODULE_LAST;++id)if(P_AbyssalModuleImplemented(id)&&monsterModuleBank(id))mask|=UINT32_C(1)<<id;return mask;}
static Image *monsterModuleImage(int id,int frame,unsigned rot,bool &flip,int &key){
    const auto *f=hf_monsters::find(id,frame,rot);auto *bank=monsterModuleBank(id);if(!f||!bank)return nullptr;
    // Reserve a distinct negative key range. Do not allocate GPU resources at load validation.
    const auto *canonical=f;
    for(unsigned r=0;r<rot;++r){const auto *candidate=hf_monsters::find(id,frame,r);
        if(candidate&&std::strcmp(candidate->name,f->name)==0){canonical=candidate;break;}}
    key=-940000000-id*512-frame*8-canonical->rotation;flip=f->flip;
    auto old=images.find(key);if(old!=images.end())return &old->second;
    const auto &im=bank->image(f->name);
    const auto *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    const auto mask=hf_module_glow::mask(id,frame,canonical->rotation,im.width,im.height,im.pixels.data(),pal);
    return &images.emplace(key,upload(im.width,im.height,im.pixels.data(),im.left,im.top,mask.empty()?nullptr:mask.data())).first->second;
}
