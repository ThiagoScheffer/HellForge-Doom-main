#ifndef HELLFORGE_WORLD_FRUSTUM_H
#define HELLFORGE_WORLD_FRUSTUM_H
#include "sprite_frustum.h"
#include <array>
#include <vector>
namespace doom_world_frustum {
using doom_sprite_frustum::Camera;
using doom_sprite_frustum::Vec;
// Project the camera's side half-spaces onto XY, eliminating height using
// nonnegative combinations. Every visible point satisfies these inequalities
// at ANY height: moving floors/doors and sky extensions need no stale Z bounds.
// The XY broad phase ignores height. Ordinary geometry can also be tested
// against the original side planes using its current bounds.
class Frustum {
    struct Plane {double x,y;};
    std::array<Plane,10> planes{};
    int count=0;
    Vec eye{};
    bool validProjection=false;
    std::array<Vec,4> spatialPlanes{};
    int spatialCount=0;
public:
    Frustum()=default;
    explicit Frustum(const Camera &c) {
        using namespace doom_sprite_frustum;
        if(!finite(c.eye)||!finite(c.right)||!finite(c.up)||!finite(c.forward)||
           !std::isfinite(c.horizontal)||!std::isfinite(c.vertical)||c.horizontal<=0||c.vertical<=0)return;
        validProjection=true;
        eye=c.eye;
        Vec sides[4];int k=0;
        for(int axis=0;axis<2;++axis)for(double sign:{-1.,1.}) {
            Vec a=axis?c.up:c.right;double scale=axis?c.vertical:c.horizontal;
            sides[k++]={c.forward.x+sign*a.x*scale,c.forward.y+sign*a.y*scale,c.forward.z+sign*a.z*scale};
        }
        for (Vec side : sides)
        {
            const double length=std::sqrt(dot(side,side));
            if (!std::isfinite(length) || length<=1e-12)
                continue;
            spatialPlanes[spatialCount++]={side.x/length,side.y/length,side.z/length};
        }
        auto add=[&](double x,double y) {
            double length=std::hypot(x,y);
            if(std::isfinite(length)&&length>1e-12&&count<(int)planes.size())planes[count++]={x/length,y/length};
        };
        for(int i=0;i<4;++i) {
            if(sides[i].z==0)add(sides[i].x,sides[i].y);
            for(int j=0;j<i;++j)if((sides[i].z<0&&sides[j].z>0)||(sides[i].z>0&&sides[j].z<0)) {
                double a=std::abs(sides[j].z),b=std::abs(sides[i].z);
                add(a*sides[i].x+b*sides[j].x,a*sides[i].y+b*sides[j].y);
            }
        }
    }
    bool valid() const noexcept {return validProjection;}
    int xyPlaneCount() const noexcept {return count;}
    int spatialPlaneCount() const noexcept {return spatialCount;}
    bool outside(const std::array<float,4> &bounds) const {
        for(float v:bounds)if(!std::isfinite(v))return false;
        if(bounds[0]>bounds[2]||bounds[1]>bounds[3])return false;
        for(int i=0;i<count;++i) {
            const auto &p=planes[i];
            double x=(p.x>=0?bounds[2]:bounds[0])-eye.x,y=(p.y>=0?bounds[3]:bounds[1])-eye.y;
            // A full world unit of slack protects clipping and float roundoff.
            if(p.x*x+p.y*y < -1)return true;
        }
        return false;
    }
    bool outside3D(const std::array<float,4> &bounds, float bottom, float top) const
    {
        const doom_sprite_frustum::Bounds box{{bounds[0],bounds[1],bottom},{bounds[2],bounds[3],top}};
        if (!doom_sprite_frustum::valid(box))
            return false;
        const Vec low{box.low.x-eye.x,box.low.y-eye.y,box.low.z-eye.z};
        const Vec high{box.high.x-eye.x,box.high.y-eye.y,box.high.z-eye.z};
        for (int i=0;i<spatialCount;++i)
        {
            const Vec n=spatialPlanes[i];
            const Vec support{n.x>=0?high.x:low.x,n.y>=0?high.y:low.y,n.z>=0?high.z:low.z};
            // Match the XY broad phase's one world unit of clipping slack.
            if (doom_sprite_frustum::dot(n,support)<-1)
                return true;
        }
        return false;
    }
};
// Exact broad-phase acceleration of the existing XY test. Bounds come from
// generated floor polygons, NOT the original BSP node boxes. Invalid bounds
// are never pruned in bulk. The output retains original subsector order.
class OrderedBoundsTree {
    using Box = std::array<float,4>;
    struct Node { Box bounds{}; int first=0,end=0,left=-1,right=-1; bool valid=false; };
    std::vector<Node> nodes;
    int size=0;
    static bool validBox(const Box &b) {
        for(float v:b) if(!std::isfinite(v)) return false;
        return b[0]<=b[2] && b[1]<=b[3];
    }
    static Box merge(const Box &a,const Box &b) {
        return {std::min(a[0],b[0]),std::min(a[1],b[1]),std::max(a[2],b[2]),std::max(a[3],b[3])};
    }
    int buildRange(const std::vector<Box> &boxes,int first,int end) {
        int index=int(nodes.size()); nodes.emplace_back();
        Node n; n.first=first;n.end=end;n.valid=true;
        if(end-first<=16) {
            n.bounds=boxes[first];
            for(int i=first;i<end;++i) {
                if(!validBox(boxes[i])) {n.valid=false;break;}
                n.bounds=merge(n.bounds,boxes[i]);
            }
        } else {
            int mid=first+(end-first)/2;
            n.left=buildRange(boxes,first,mid);n.right=buildRange(boxes,mid,end);
            const Node &a=nodes[n.left],&b=nodes[n.right];
            n.valid=a.valid&&b.valid;
            if(n.valid)n.bounds=merge(a.bounds,b.bounds);
        }
        nodes[index]=n;return index;
    }
public:
    struct Stats {unsigned nodeTests=0,leafTests=0,bulkRejected=0;};
    void clear(){nodes.clear();size=0;}
    void build(const std::vector<Box> &boxes) {
        clear();size=int(boxes.size());
        if(size>0)buildRange(boxes,0,size);
    }
    bool ready(int count) const {return count>0&&size==count&&!nodes.empty();}
    Stats select(const std::vector<Box> &boxes,const Frustum &f,std::vector<int> &out) const {
        out.clear();Stats stats;
        if(!ready(int(boxes.size()))) {
            for(int i=0;i<int(boxes.size());++i) {
                ++stats.leafTests;if(!f.outside(boxes[i]))out.push_back(i);
            }
            return stats;
        }
        selectNode(0,boxes,f,out,stats);return stats;
    }
private:
    void selectNode(int index,const std::vector<Box> &boxes,const Frustum &f,std::vector<int> &out,Stats &stats) const {
        const Node &n=nodes[index];++stats.nodeTests;
        if(n.valid&&f.outside(n.bounds)) {stats.bulkRejected+=unsigned(n.end-n.first);return;}
        if(n.left>=0) {selectNode(n.left,boxes,f,out,stats);selectNode(n.right,boxes,f,out,stats);return;}
        for(int i=n.first;i<n.end;++i) {++stats.leafTests;if(!f.outside(boxes[i]))out.push_back(i);}
    }
};
}
#endif
