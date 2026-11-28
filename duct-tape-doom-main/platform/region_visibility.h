#ifndef HELLFORGE_REGION_VISIBILITY_H
#define HELLFORGE_REGION_VISIBILITY_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <vector>

namespace doom_region_visibility {
using Bounds = std::array<float,4>;
struct Edge { int front, back; }; // -1 = no back sector
inline bool valid(const Bounds &b) {
    return std::all_of(b.begin(),b.end(),[](float v){return std::isfinite(v);}) && b[0]<=b[2] && b[1]<=b[3];
}
inline void include(Bounds &a,const Bounds &b) {
    for(int i=0;i<2;++i){a[i]=std::min(a[i],b[i]);a[i+2]=std::max(a[i+2],b[i+2]);}
}
inline bool overlaps(const Bounds &a,const Bounds &b) {
    // Unknown geometry must remain a candidate.
    return !valid(a)||!valid(b)||(a[0]<=b[2]+2 && a[2]>=b[0]-2 && a[1]<=b[3]+2 && a[3]>=b[1]-2);
}
// Static connectivity: deliberately treat EVERY two-sided connection as open.
// No door height, current texture, sound-block or walkability decision here.
class Topology {
    std::vector<int> parent;
    int root(int x) {while(parent[x]!=x){parent[x]=parent[parent[x]];x=parent[x];}return x;}
public:
    void clear(){parent.clear();}
    bool build(int count,const std::vector<Edge> &edges) {
        clear();if(count<=0)return false;
        parent.resize(count);std::iota(parent.begin(),parent.end(),0);
        for(auto e:edges){
            if(e.front<0||e.front>=count||e.back < -1||e.back>=count){clear();return false;}
            if(e.back>=0){int a=root(e.front),b=root(e.back);if(a!=b)parent[b]=a;}
        }
        for(int i=0;i<count;++i)parent[i]=root(i);
        return true;
    }
    int component(int sector) const {return sector>=0&&size_t(sector)<parent.size()?parent[sector]:-1;}
};
struct Selection {
    Bounds envelope{};
    std::vector<int> leaves,boundary;
    std::vector<char> walls;
    int sectors=0,componentLeaves=0,componentLines=0,retainedLines=0;
};
inline bool select(const Topology &topology,int sector,int sectorCount,
                   const std::vector<Edge> &edges,const std::vector<int> &owners,
                   const std::vector<Bounds> &flats,const std::vector<Bounds> &lines,Selection &out) {
    out={};const int component=topology.component(sector);
    if(component<0||edges.size()!=lines.size()||owners.size()!=flats.size())return false;
    for(int owner:owners)if(owner<0||owner>=sectorCount||topology.component(owner)<0)return false;
    bool hasBounds=false;
    auto add=[&](const Bounds &b){if(!valid(b))return;if(!hasBounds){out.envelope=b;hasBounds=true;}else include(out.envelope,b);};
    auto local=[&](int s){return s>=0&&topology.component(s)==component;};
    for(int i=0;i<sectorCount;++i)out.sectors+=local(i);
    for(size_t i=0;i<owners.size();++i)if(local(owners[i])){++out.componentLeaves;add(flats[i]);}
    for(size_t i=0;i<edges.size();++i)if(local(edges[i].front)||local(edges[i].back)){
        if(!valid(lines[i]))return false;
        ++out.componentLines;add(lines[i]);if(edges[i].back<0)out.boundary.push_back(int(i));
    }
    if(!hasBounds||out.boundary.empty()||!out.componentLeaves)return false;
    // Keep all geometry overlapping the envelope, even with another owner.
    // This is intentionally broader than the graph, e.g. for disjoint islands.
    for(size_t i=0;i<owners.size();++i)if(local(owners[i])||overlaps(flats[i],out.envelope))out.leaves.push_back(int(i));
    out.walls.resize(lines.size());
    for(size_t i=0;i<edges.size();++i){
        bool keep=local(edges[i].front)||local(edges[i].back)||overlaps(lines[i],out.envelope);
        out.walls[i]=keep;out.retainedLines+=keep;
    }
    return true;
}
}
#endif
