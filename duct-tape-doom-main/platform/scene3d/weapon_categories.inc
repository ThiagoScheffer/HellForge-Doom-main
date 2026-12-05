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
        if(d->poseCount>wcf::frameLimit-6||(d->poseCount&&!d->poses)||!d->idle||!d->pickup)throw std::runtime_error("Invalid module frame definition");
        for(unsigned i=0;i<6+d->poseCount;++i){
            const char*name=wcf::frameName(*d,i);if(!name)continue;
            const auto&im=bank->image(name);
            if(im.width<=0||im.height<=0||im.pixels.empty())throw std::runtime_error("Required weapon frame missing");
        }
        auto *result=bank.get();wcfBanks.emplace(id,std::move(bank));return result;
    }catch(const std::exception&e){wcfFailed.insert(id);std::fprintf(stderr,"WCF: module %u unavailable: %s\n",id,e.what());return nullptr;}
}
uint32_t wcfAssetMask(){
    uint32_t mask=0;for(unsigned id=1;id<32;++id)if(P_WcfDefinition(id)&&wcfBank(id))mask|=UINT32_C(1)<<id;return mask;
}
int wcfImageKey(unsigned id,const char*name){
    const auto*d=P_WcfDefinition(id);if(!d||!name)return 0;
    if(d->poseCount>wcf::frameLimit-6)return 0;
    for(unsigned i=0;i<6+d->poseCount;++i){const char*frame=wcf::frameName(*d,i);
        if(frame&&std::strcmp(name,frame)==0)return -920000000-int(id)*int(wcf::frameLimit)-int(i);
    }
    return 0;
}
Image *wcfImage(unsigned id,const char*name){
    const auto*d=P_WcfDefinition(id);auto*bank=wcfBank(id);if(!d||!bank||!name)return nullptr;
    const int key=wcfImageKey(id,name);
    if(key){
        // Dedicated namespace; images are recreated after the GPU cache clears.
        auto found=images.find(key);if(found!=images.end())return &found->second;
        const auto&src=bank->image(name);
        int frame=-1;for(int i=0;i<3;++i)if(d->fire[i]&&std::strcmp(name,d->fire[i])==0)frame=i;
        int pal=W_CheckNumForName((char*)"PLAYPAL");
        auto mask=pal>=0?wcf::flashMask(*d,frame,src.width,src.height,src.pixels.data(),(const byte*)W_CacheLumpNum(pal,PU_CACHE)):std::vector<uint8_t>{};
        if(id==8){
            // Original authored grayscale brightmaps, exact pixel dimensions.
            char path[1024];if(P_WcfAssetPath(id,path,sizeof(path)))try{
                doommod::Archive archive(path);std::string file="materials/wcf_masks/"+std::string(name)+".r8";
                if(archive.contains(file)){auto raw=archive.read(file);if(raw.size()==size_t(src.width)*src.height){mask=std::move(raw);for(size_t i=0;i<mask.size();++i)mask[i]=doom_wcf::nullEmission(mask[i],src.pixels[2*i+1],std::strcmp(name,d->pickup)!=0);}}
            }catch(const std::exception&){} // Optional emission data must never disable gameplay.
        }
        return &images.emplace(key,upload(src.width,src.height,src.pixels.data(),src.left,src.top,mask.empty()?nullptr:mask.data())).first->second;
    }return nullptr;
}
