#ifndef HELLFORGE_ACTOR_REGION_VISIBILITY_H
#define HELLFORGE_ACTOR_REGION_VISIBILITY_H
#include "region_visibility.h"
#include "sprite_frustum.h"
#include <vector>

namespace doom_actor_visibility {
// Reject only a strictly disjoint, finite artwork+shadow envelope. Contact
// and uncertain bounds are retained. Region geometry has already been
// validated by M2; this predicate alone does not prove occlusion.
inline bool outsideRegion(const doom_sprite_frustum::Bounds &actor,
                          const doom_region_visibility::Bounds &region) {
    if(!doom_sprite_frustum::valid(actor)||!doom_region_visibility::valid(region))return false;
    constexpr double slack=2.;
    return actor.high.x < double(region[0])-slack||actor.low.x > double(region[2])+slack||
           actor.high.y < double(region[1])-slack||actor.low.y > double(region[3])+slack;
}
// Retain original actor ordering and indices for later drawing and link
// resolution. Only the independent lighting dispatch is compacted.
template<class Jobs> void activeIndices(const Jobs &jobs,std::vector<int> &out) {
    out.clear();
    for(std::size_t i=0;i<jobs.size();++i)if(!jobs[i].culled)out.push_back(int(i));
}
}
#endif
