#ifndef HELLFORGE_ACTOR_PRESENTATION_JOBS_H
#define HELLFORGE_ACTOR_PRESENTATION_JOBS_H
#include <vector>
#include <cstddef>
namespace doom_actor_visibility {
// Copy only surviving presentation metadata into initialized lighting records.
// Preserve original order; the caller consumes the payloads in that order.
template<class Record,class Full> void packLighting(const std::vector<Record> &records,std::vector<Full> &out) {
    out.clear();
    for(const auto &record:records)if(!record.culled){
        out.emplace_back();
        static_cast<Record&>(out.back())=record;
    }
}
// Optional runtime check, independent of worker scheduling or draw callbacks.
template<class Record,class Full,class Equal> bool matchesLighting(const std::vector<Record> &records,const std::vector<Full> &out,Equal equal) {
    std::size_t at=0;
    for(const auto &record:records)if(!record.culled){
        if(at>=out.size()||!equal(record,static_cast<const Record&>(out[at])))return false;
        ++at;
    }
    return at==out.size();
}
}
#endif
