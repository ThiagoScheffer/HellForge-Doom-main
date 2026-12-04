/* Included by weapon.cpp. Each registered module gets a separate texture bank,
   preserving resource namespaces and allowing missing packs to fail locally. */
static std::map<unsigned,std::unique_ptr<doommod::TextureBank>> wcfBanks;
static std::set<unsigned> wcfFailed;
static doommod::TextureBank *wcfBank(unsigned id){
    if(wcfFailed.count(id))return nullptr;
    auto old=wcfBanks.find(id);if(old!=wcfBanks.end())return old->second.get();
    const auto*d=P_WcfDefinition(id);char path[1024];
    if(!d||!P_WcfAssetPath(id,path,sizeof(path)))return nullptr;
    int pal=W_CheckNumForName((char*)"PLAYPAL");if(pal<0)return nullptr;
    try{
        auto bank=std::make_unique<doommod::TextureBank>((const byte*)W_CacheLumpNum(pal,PU_CACHE));
        bank->addArchive(path);
        for(const char*name:{d->idle,d->fire[0],d->fire[1],d->fire[2],d->pickup}){
            const auto&im=bank->image(name);
            if(im.width<=0||im.height<=0||im.pixels.empty())throw std::runtime_error("Required weapon frame missing");
        }
        auto *result=bank.get();wcfBanks.emplace(id,std::move(bank));return result;
    }catch(const std::exception&e){wcfFailed.insert(id);std::fprintf(stderr,"WCF: module %u unavailable: %s\n",id,e.what());return nullptr;}
}
uint32_t wcfAssetMask(){
    uint32_t mask=0;for(unsigned id=1;id<32;++id)if(P_WcfDefinition(id)&&wcfBank(id))mask|=UINT32_C(1)<<id;return mask;
}
Image *wcfImage(unsigned id,const char*name){
    const auto*d=P_WcfDefinition(id);auto*bank=wcfBank(id);if(!d||!bank||!name)return nullptr;
    const char*frames[]={d->idle,d->fire[0],d->fire[1],d->fire[2],d->pickup};
    for(int i=0;i<5;++i)if(std::strcmp(name,frames[i])==0){
        // Dedicated namespace; images are recreated after the GPU cache clears.
        const int key=-920000000-int(id)*16-i;
        auto found=images.find(key);if(found!=images.end())return &found->second;
        const auto&src=bank->image(name);
        return &images.emplace(key,upload(src.width,src.height,src.pixels.data(),src.left,src.top)).first->second;
    }return nullptr;
}
