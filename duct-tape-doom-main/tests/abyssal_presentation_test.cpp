#include "../monsters/presentation.h"
#include <cassert>
#include <cstring>
#include <cstdio>
int main(){
    using namespace hf_monsters;
    unsigned count=0;
    for(const auto &f:frames){
        const auto *p=find(f.id,f.frame,f.rotation);
        assert(p==&f&&p->name&&std::strlen(p->name)>0);++count;
    }
    for(int id=0;id<6;++id)assert(!find(id,0,0));
    assert(!find(15,0,0)&&!find(6,20,0)&&!find(7,52,0)&&!find(6,0,8));
    assert(find(6,0,7)->flip&&std::strcmp(find(6,0,1)->name,find(6,0,7)->name)==0);
    for(int id=6;id<=14;++id)for(unsigned r=0;r<8;++r)assert(find(id,0,r));
    std::printf("%u native presentation lookups passed\n",count);
}
