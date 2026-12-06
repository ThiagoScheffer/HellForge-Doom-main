#include "../monster_profile.h"
#include "../abyssal_module_emission.h"
/* The visible world each frame: leaf visibility, walls, flats and things
   batched per texture. */
#include "internal.h"
#include "../mod_textures.h"
#include <memory>
#include <cstring>
#include <stdexcept>
#include "../../monsters/presentation.h"
#include "../../linuxdoom-1.10/p_special_items.h"
#include "../reactive_decoration_rules.h"
#include "../corpse_decomposition.h"
#include "../performance_trace.h"
#include "../decoration_ambience_rules.h"
#include "../sprite_mouth_stock.h"
#include "frame_workers.h"
#include "../sprite_frustum.h"
#include "../sprite_visibility.h"
#include "../world_frustum.h"
#include "../region_visibility.h"
#include "../actor_region_visibility.h"
#include "../actor_presentation_jobs.h"
#include <type_traits>
#include "p_digwall.h"
#include "p_solid.h"
#include "../../../scene.h"
#include "../../../map_world.h"
#include "../../../skin_partition.h"
extern "C" int director_view_active;
extern const lab::Scene *SV_Scene();
extern const lab::MapWorld *SV_MapWorld();
extern float SV_DoorRenderZ(float fraction);

namespace doom3d
{
#include "monster_modules.inc"
static float floorOverhang(const mobj_t*,int,const Image&);
    void reportStaticSamples();
    void drawHellfireGlow(const Uniforms &camera,lab::Vec at,float width,float height,
                          float roll,const std::array<float,3> &color,float alpha,
                          bool additive,bool floorAligned);
    static doom_world_frustum::Frustum worldFrustum;
    static bool cullWorld=false;
    static doom_world_frustum::OrderedBoundsTree smartFloorTree;
    static std::vector<int> smartFloorCandidates;
    static doom_region_visibility::Topology regionTopology;
    static doom_region_visibility::Selection regionSelection;
    static std::vector<doom_region_visibility::Edge> regionEdges;
    static std::vector<int> regionOwners, regionFlatCandidates;
    static unsigned regionLevel=~0u;
    static int regionComponent=-1;
    static bool regionValid=false,regionSelected=false;
    static const char *regionInitReason="topology_unavailable";
    void worldVisibilityShutdown() {
        regionTopology.clear();regionSelection={};regionEdges.clear();regionOwners.clear();regionFlatCandidates.clear();
        regionLevel=~0u;regionComponent=-1;regionValid=regionSelected=false;regionInitReason="topology_unavailable";
        smartFloorTree.clear();
        smartFloorCandidates.clear();
    }
    static performance::Visibility *traceVisibility=nullptr;
    static unsigned processedLeaves=0,rejectedLeaves=0,processedLines=0,rejectedLines=0;

    bool customGunPuff(const mobj_t *puff);
    void quad(std::vector<Vertex> &out, Vertex a, Vertex b, Vertex c, Vertex d)
    {
        out.insert(out.end(), {a, b, c, a, c, d});
    }
#include "dig_mesh.inc"
#include "dig_wall_mesh.inc"
#include "dig_flat_mesh.inc"
#include "solid_mesh.inc"
#include "solid_map_mesh.inc"
    static void addWall(const line_t &line, int side, Point a, Point b, float bottom, float top, int tex, float anchor, float light, bool facing, int span)
    {
        wallLights(line, side, a, b, bottom, top, tex, anchor, span);
        if (!facing)
            return;
        if (top <= bottom)
            return;
        if (tex <= 0)
        {
            // Some classic maps omit a required upper/lower texture and rely on
            // software flat filling. Seal that solid span with its backing flat.
            const sector_t *back = side ? line.frontsector : line.backsector;
            if (!back || (span != 1 && span != 2))
                return;
            int flat = span == 1 ? back->ceilingpic : back->floorpic;
            if (flat == skyflatnum)
                return;
            tex = -1 - (firstflat + flattranslation[flat]);
            lumpImage(-1 - tex, true);
        }
        else
        {
            tex = texturetranslation[tex];
            wallImage(tex);
        }
        // Span heights are the ones used below to emit vertices. Emitter
        // collection above also runs for spans outside the camera.
        if (cullWorld && worldFrustum.outside3D(wallBounds[&line - lines], bottom, top))
        {
            if(traceVisibility)++traceVisibility->rejectedWalls;
            return;
        }
        bool translucent = false;
#ifdef DOOM_BOOM_SECTORS
        translucent = span == 3 && line.tranlump && tex >= 0;
        if (translucent)
            tex = translucentWallImage(tex);
#endif
        const Image &material = tex < 0 ? lumpImage(-1 - tex, true) : wallImage(tex);
        float u = units(sides[line.sidenum[side]].textureoffset), len = std::hypot(b.x - a.x, b.y - a.y);
        if (addExcavatedWall(line, side, span, a, b, bottom, top, tex, anchor, light))
            return;
        std::vector<Vertex> *destination = &batches[tex];
        if (translucent)
        {
            float x = (a.x + b.x) * 0.5f - surfaceEye[0], y = (a.y + b.y) * 0.5f - surfaceEye[1];
            translucentWorld.push_back({tex, x * x + y * y, {}});
            destination = &translucentWorld.back().vertices;
        }
        auto &out = *destination;
        unsigned mode = sectorMode(sides[line.sidenum[side]].sector);
        if (material.leaded && settings.emissive)
            mode |= MODE_STAINED_GLASS;
        size_t first = out.size();
        Vertex corners[4] = {{a.x, a.y, top, u, anchor - top, light, mode}, {b.x, b.y, top, u + len, anchor - top, light, mode}, {b.x, b.y, bottom, u + len, anchor - bottom, light, mode}, {a.x, a.y, bottom, u, anchor - bottom, light, mode}};
        // Wall coordinates restart on every line, so each section seeds its own tiles.
        unsigned seed = (unsigned)(&line - lines) * 8u + (unsigned)side * 4u + (unsigned)span + 1u;
        if (!addBrokenWall(out, line, side, span, material, a, b, bottom, top, u, anchor, light, mode, seed))
        {
            for (int n = 0; n < 4; ++n)
            {
                bakeWallCoordinates(line, side, n == 1 || n == 2 ? len : 0, corners[n], true);
                corners[n].statics = seed;
            }
            quad(out, corners[0], corners[1], corners[2], corners[3]);
        }
        if(traceVisibility)traceVisibility->walls+=int((out.size()-first)/3);
        lampGlow(out, first, sides[line.sidenum[side]].sector, wallImage(tex));
    }
    // The mirrored pass draws the world a second time, so it runs only while a
    // reflective floor can be on screen. Doom's own visibility answers that: the
    // BSP front to back from the eye, one-sided walls and closed doors covering
    // the view angles behind them until the whole view is covered. Walls are full
    // height and the sky hides what lies past it, so the map's plan is enough; a
    // closed door under a sky ceiling still counts as open, since sky ceilings
    // rise above their walls (skyTop). Angles run from the view direction.
    struct ViewCover
    {
        std::vector<std::pair<float, float>> spans; // Sorted, merged.
        // A span from lo across width radians, split where it wraps past behind.
        template <class F>
        static bool parts(float lo, float width, F &&f)
        {
            float hi = lo + width;
            if (hi <= doomPi)
                return f(lo, hi);
            return f(lo, (float)doomPi) && f((float)-doomPi, hi - 2 * (float)doomPi);
        }
        bool hidden(float lo, float width) const
        {
            return parts(lo, width, [&](float a, float b)
                         {
            for(const auto &s:spans) if(s.first<=a&&s.second>=b) return true;
            return false; });
        }
        void cover(float lo, float width)
        {
            parts(lo, width, [&](float a, float b)
                  {
            spans.push_back({a,b});std::sort(spans.begin(),spans.end());
            size_t count=0;
            for(size_t i=0;i<spans.size();++i) {
                auto s=spans[i];
                if(count&&s.first<=spans[count-1].second)spans[count-1].second=std::max(spans[count-1].second,s.second);
                else spans[count++]=s;
            }
            spans.resize(count);return true; });
        }
        bool full() const { return spans.size() == 1 && spans[0].first <= -doomPi && spans[0].second >= doomPi; }
    };
    // Which of the candidate leaves the eye can see (visible[leaf] set).
    struct BspVisibilityStats { unsigned nodes=0,leaves=0; };
    static void visibleLeaves(const Uniforms &camera, const std::vector<char> &candidate, std::vector<char> &visible, bool mapLines = false, BspVisibilityStats *stats = nullptr)
    {
        float ex = camera.eye[0], ey = camera.eye[1];
        float yaw = std::atan2(camera.right[0], -camera.right[1]);
        auto relative = [&](float x, float y)
        { return std::remainder(std::atan2(y - ey, x - ex) - yaw, 2 * (float)doomPi); };
        // Looking up or down widens the view's footprint on the map: the frustum's
        // corners lean back toward the eye, and once its lower or upper edge passes
        // straight down or up the footprint is the whole circle.
        float tanH = 1 / camera.projection[0], tanV = 1 / camera.projection[1];
        float flat = std::hypot(camera.forward[0], camera.forward[1]), reach = flat - tanV * std::abs(camera.forward[2]);
        float half = reach > 0.05f ? std::min((float)doomPi, std::atan2(tanH, reach) + 0.05f) : (float)doomPi;
        static ViewCover view;
        view.spans.clear();
        if (half < doomPi)
        {
            view.spans = {{-(float)doomPi, -half}, {half, (float)doomPi}};
        }
        // A convex shape's angles from the eye, a little wider so a wall's end
        // never quite hides a floor running up to it; false when the eye is inside.
        auto extent = [&](const Point *points, size_t count, float &lo, float &width)
        {
            float base = relative(points[0].x, points[0].y), low = 0, high = 0;
            for (size_t i = 1; i < count; ++i)
            {
                float d = std::remainder(relative(points[i].x, points[i].y) - base, 2 * (float)doomPi);
                low = std::min(low, d);
                high = std::max(high, d);
            }
            if (high - low >= doomPi - 0.01f)
                return false;
            lo = std::remainder(base + low - 0.01f, 2 * (float)doomPi);
            width = high - low + 0.02f;
            return true;
        };
        auto seen = [&](const Point *points, size_t count)
        {
            float lo, width;
            return !extent(points, count, lo, width) || !view.hidden(lo, width);
        };
        std::function<void(unsigned)> walk = [&](unsigned node)
        {
            if (view.full())
                return;
            if (node & NF_SUBSECTOR)
            {
                unsigned leaf = node & ~NF_SUBSECTOR;
                if (leaf >= (unsigned)numsubsectors)
                    return;
                if(stats)++stats->leaves;
                const auto &poly = floors[leaf];
                if (!candidate.empty() && candidate[leaf] && poly.size() >= 3 && seen(poly.data(), poly.size()))
                    visible[leaf] = 1;
                const subsector_t &sub = subsectors[leaf];
                for (int i = 0; i < sub.numlines; ++i)
                {
                    const seg_t &seg = segs[sub.firstline + i];
                    const sector_t *front = seg.frontsector, *back = seg.backsector;
                    bool solid = !back || (front->ceilingpic != skyflatnum && back->ceilingpic != skyflatnum &&
                                           (ceilZ(back) <= floorZ(front) || floorZ(back) >= ceilZ(front)));
                    float a1 = relative(units(seg.v1->x), units(seg.v1->y)), a2 = relative(units(seg.v2->x), units(seg.v2->y));
                    float span = std::remainder(a1 - a2, 2 * (float)doomPi);
                    if (span > 0)
                    {
                        if (mapLines && !view.hidden(a2, span))
                            seg.linedef->flags |= ML_MAPPED;
                        if (solid && !P_GlobalDigBreachFace(int(seg.linedef - lines), seg.sidedef == &sides[seg.linedef->sidenum[0]] ? 0 : 1))
                            view.cover(a2, span);
                    }
                }
                return;
            }
            if (node >= (unsigned)numnodes)
                return;
            if(stats)++stats->nodes;
            const node_t &n = nodes[node];
            float px = ex - units(n.x), py = ey - units(n.y);
            int side = units(n.dy) * px - units(n.dx) * py > 0 ? 0 : 1;
            walk(n.children[side]);
            // The far side only if some of its box is still in view.
            const fixed_t *box = n.bbox[side ^ 1];
            Point corners[4] = {{units(box[BOXLEFT]), units(box[BOXTOP])}, {units(box[BOXRIGHT]), units(box[BOXTOP])}, {units(box[BOXRIGHT]), units(box[BOXBOTTOM])}, {units(box[BOXLEFT]), units(box[BOXBOTTOM])}};
            bool inside = ex >= corners[0].x && ex <= corners[1].x && ey >= corners[2].y && ey <= corners[0].y;
            if (inside || seen(corners, 4))
                walk(n.children[side ^ 1]);
        };
        walk(numnodes ? unsigned(numnodes - 1) : unsigned(NF_SUBSECTOR));
    }
    // The nearest reflective liquid below the eye that it can see sets this
    // frame's mirror plane (visibleLeaves).
    static void findReflection(const Uniforms &camera)
    {
        reflectionActive = false;
        if (!settings.reflections || (profile.skip & I_RENDER3D_SKIP_REFLECTIONS) || camera.effects[2] != 0)
            return;
        static std::vector<char> candidate, visible;
        static std::vector<std::pair<float, int>> near;
        near.clear();
        for (int i = 0; i < numsectors; ++i)
        {
            if (!sectorMist[i].reflective || sectors[i].floorpic == skyflatnum)
                continue;
            float z = floorZ(&sectors[i]);
            if (camera.eye[2] < z + 1)
                continue;
            for (int leaf : sectorFloors[i])
            {
                const auto &b = floorBounds[leaf];
                float dx = std::max({b[0] - camera.eye[0], 0.0f, camera.eye[0] - b[2]}), dy = std::max({b[1] - camera.eye[1], 0.0f, camera.eye[1] - b[3]});
                float d = std::hypot(dx, dy);
                if (d < 1024)
                    near.push_back({d, leaf});
            }
        }
        if (!near.empty())
        {
            candidate.assign(numsubsectors, 0);
            visible.assign(numsubsectors, 0);
            for (const auto &n : near)
                candidate[n.second] = 1;
            visibleLeaves(camera, candidate, visible);
            float nearest = 1024;
            for (const auto &[d, leaf] : near)
                if (visible[leaf] && d < nearest)
                {
                    nearest = d;
                    reflectionPlane = floorZ(subsectors[leaf].sector);
                    reflectionActive = true;
                }
        }
    }
    // Vanilla draws sky wherever a sky flat would be, hiding everything past
    // it; sky ceilings and the open band above a lower sky neighbor therefore
    // go into depth with the sky shader. A sky ceiling rises to the tallest
    // sprite in its sector, with sky walls along its edges up to that height,
    // so trees and monsters still stand out against a low sky. skyTops gives
    // each sector's sky height.
    static const std::vector<float> &skyTops(float fraction,bool showTreeStrike)
    {
        static std::vector<float> skyTop;
        skyTop.resize(numsectors);
        for (int i = 0; i < numsectors; ++i)
        {
            skyTop[i] = ceilZ(&sectors[i]);
            if (sectors[i].ceilingpic != skyflatnum)
                continue;
            for (const mobj_t *thing = sectors[i].thinglist; thing; thing = thing->snext)
            {
                if (thing->sprite < 0 || thing->sprite >= numsprites)
                    continue;
                const auto &sprite = sprites[thing->sprite];
                int frame = thing->frame & FF_FRAMEMASK;
                if (frame >= sprite.numframes)
                    continue;
                const auto &sf = sprite.spriteframes[frame];
                float x, y, z;
                interpolatedPosition(*thing, fraction, x, y, z);
                for (int r = 0; r < (sf.rotate ? 8 : 1); ++r)
                    skyTop[i] = std::max(skyTop[i], z + units(spritetopoffset[sf.lump[r]]) + 1);
            }
        }
        if(showTreeStrike)extendTreeStrikeSky(skyTop);
        return skyTop;
    }
    // Experimental regional rejection: no dependence on the angular BSP mask.
    // Every two-sided line remains open in the graph, even closed doors.
    // Retain the whole connected component and all overlapping XY geometry.
    static const char *selectRegion(const Uniforms &camera, const std::vector<float> &skyTop)
    {
        if (regionLevel!=r_levelserial) {
            regionLevel=r_levelserial;regionComponent=-1;regionValid=regionSelected=false;regionInitReason="topology_unavailable";
            regionEdges.clear();regionOwners.clear();regionTopology.clear();regionSelection={};
            regionEdges.reserve(numlines);regionOwners.reserve(numsubsectors);
            // A Boom height transfer can change the effective visual enclosure.
#ifdef DOOM_BOOM_SECTORS
            for(int i=0;i<numsectors;++i)if(sectors[i].heightsec>=0)return regionInitReason="height_transfer";
#endif
            for(int i=0;i<numlines;++i) {
                const auto &line=lines[i];
                if(!line.frontsector||line.sidenum[0]<0||sides[line.sidenum[0]].sector!=line.frontsector||
                    (line.backsector!=nullptr)!=(line.sidenum[1]>=0)||
                    (line.backsector&&sides[line.sidenum[1]].sector!=line.backsector))return regionInitReason="line_topology";
                regionEdges.push_back({int(line.frontsector-sectors),line.backsector?int(line.backsector-sectors):-1});
            }
            for(int i=0;i<numsubsectors;++i) {
                if(!subsectors[i].sector)return regionInitReason="leaf_owner";
                regionOwners.push_back(int(subsectors[i].sector-sectors));
            }
            regionValid=regionTopology.build(numsectors,regionEdges);
        }
        if(!regionValid)return regionInitReason;
        const float x=camera.eye[0],y=camera.eye[1],z=camera.eye[2];
        if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>=32760||std::abs(y)>=32760)
            return "camera_invalid";
        const auto *leaf=R_PointInSubsector(fixed_t(x*FRACUNIT),fixed_t(y*FRACUNIT));
        if(!leaf||!leaf->sector)return "camera_leaf";
        const int owner=int(leaf->sector-sectors),index=int(leaf-subsectors);
        if(index<0||index>=numsubsectors||owner<0||owner>=numsectors||floors[index].size()<3)return "camera_leaf";
        // BSP point queries can return a leaf even when the camera is in void.
        // Check the actual generated convex floor polygon; fail on ambiguity.
        const auto &poly=floors[index];bool positive=false,negative=false;
        for(size_t i=0;i<poly.size();++i){
            const auto &a=poly[i],&b=poly[(i+1)%poly.size()];
            double side=double(b.x-a.x)*(y-a.y)-double(b.y-a.y)*(x-a.x);
            positive|=side>0.01;negative|=side< -0.01;
        }
        if(positive==negative)return "camera_outside";
        const float slack=std::max(2.0f,camera.projection[2]+1.0f);
        if(z<=floorZ(leaf->sector)+slack||z>=skyTop[owner]-slack)return "camera_height";
        const int component=regionTopology.component(owner);
        if(component!=regionComponent){
            regionComponent=component;
            regionSelected=doom_region_visibility::select(regionTopology,owner,numsectors,regionEdges,regionOwners,
                floorBounds,wallBounds,regionSelection);
        }
        if(!regionSelected)return "region_unavailable";
        if(regionSelection.leaves.size()>=size_t(numsubsectors)&&regionSelection.retainedLines>=numlines)return "whole_map";
        // Bound per-frame boundary validation overhead; large connected maps
        // remain on the existing culling path.
        if(regionSelection.boundary.size()>2048)return "boundary_budget";
        // Require a closed, oriented one-sided boundary and opaque current
        // textures. Do not load textures merely to make culling possible.
        // Validate heights/materials every frame (switches and moving sectors).
        std::map<std::pair<fixed_t,fixed_t>,int> endpoints;
        for(int i:regionSelection.boundary){
            const auto &line=lines[i];const auto *front=line.frontsector;
            int tex=sides[line.sidenum[0]].midtexture;
            if(tex<=0||tex>=numtextures||floorZ(front)>=ceilZ(front))return "boundary_span";
            const auto image=images.find(texturetranslation[tex]);
            if(image==images.end()||!image->second.opaque)return "boundary_material";
            if(front->floorpic==skyflatnum)return "sky_floor";
            const auto *a=line.v1,*b=line.v2;
            ++endpoints[{a->x,a->y}];--endpoints[{b->x,b->y}];
            const double ax=units(a->x),ay=units(a->y),dx=units(b->x)-ax,dy=units(b->y)-ay;
            const double length2=dx*dx+dy*dy;
            if(length2<=0)return "boundary_degenerate";
            const double t=std::clamp(((x-ax)*dx+(y-ay)*dy)/length2,0.,1.);
            if(std::hypot(x-ax-t*dx,y-ay-t*dy)<=slack)return "camera_boundary";
        }
        for(const auto &e:endpoints)if(e.second)return "boundary_open";
        regionFlatCandidates.clear();
        for(int i:regionSelection.leaves)if(!worldFrustum.outside(floorBounds[i]))regionFlatCandidates.push_back(i);
        return "ready";
    }
    static std::vector<Vertex> &skyOutput(const sector_t *sector)
    {
#ifdef DOOM_BOOM_SECTORS
        if (sector->skyline)
        {
            const line_t &line = lines[std::abs(sector->skyline) - 1];
            int texture = texturetranslation[sides[line.sidenum[0]].toptexture];
            wallImage(texture);
            return transferredSkies[texture];
        }
#endif
        return skyVertices;
    }
    // Floors and ceilings, batched per flat; sky flats go into skyVertices.
    static void flatGeometry(const std::vector<float> &skyTop, const std::vector<int> *selected = nullptr)
    {
        // The ordered candidate list is exactly the original XY frustum result.
        // Preserve diagnostic definitions and all downstream geometry ordering.
        const int count=selected?int(selected->size()):numsubsectors;
        if(selected) {
            processedLeaves+=unsigned(numsubsectors-count);
            rejectedLeaves+=unsigned(numsubsectors-count);
        }
        for (int item = 0; item < count; ++item)
        {
            const int i=selected?(*selected)[item]:item;
            ++processedLeaves;
            if(!selected&&cullWorld&&worldFrustum.outside(floorBounds[i])) {++rejectedLeaves;continue;}
            const auto &poly = floors[i];
            if (poly.size() < 3)
                continue;
            const sector_t *sector = subsectors[i].sector;
#ifdef DOOM_BOOM_SECTORS
            sector_t boomCopy;
            const sector_t *visual = P_BoomRenderSector(const_cast<sector_t *>(sector), &boomCopy, 0);
#else
            const sector_t *visual = sector;
#endif
            if (digMeshEnabled() && sector->tag == 19001)
                continue;
            int support = P_GlobalDigBreachSupportRoom(int(sector - sectors));
            for (int ceiling = 0; ceiling < 2; ++ceiling)
            {
                // A destroyed closed slab needs a roof at the exposed room's
                // ceiling, not its original coincident floor/ceiling plane.
                int flat = ceiling ? (support >= 0 ? sectors[support].ceilingpic : visual->ceilingpic) : support >= 0 ? sectors[support].floorpic
                                                                                                                      : visual->floorpic;
                if (flat == skyflatnum)
                {
                    float z = ceiling ? skyTop[sector - sectors] : floorZ(sector);
                    for (size_t n = 1; n + 1 < poly.size(); ++n)
                        for (Point p : {poly[0], poly[n], poly[n + 1]})
                            skyOutput(sector).push_back({p.x, p.y, z});
                    continue;
                }
                float z = visual == sector ? sectorHeight(sector, ceiling) : units(ceiling ? visual->ceilingheight : visual->floorheight);
                // Sky faces use their extended heights above. Only test
                // ordinary flats with the height this frame will submit.
                if (cullWorld && support < 0 && worldFrustum.outside3D(floorBounds[i], z, z))
                {
                    if(traceVisibility)++(ceiling?traceVisibility->rejectedCeilings:traceVisibility->rejectedFloors);
                    continue;
                }
                int lump = firstflat + flattranslation[flat];
                lumpImage(lump, true);
                const sector_t *lit = support >= 0 ? &sectors[support] : sector;
#ifdef DOOM_BOOM_SECTORS
                int lightSector = ceiling ? visual->ceilinglightsec : visual->floorlightsec;
                if (lightSector >= 0)
                    lit = &sectors[lightSector];
#endif
                float light = lighting(lit);
                if (ceiling && support >= 0)
                {
                    float floor = floorZ(sector);
                    P_GlobalDigBreachRoomBounds(int(sector - sectors), &floor, &z);
                }
                // MODE_MIRROR_FLOOR: this floor samples the mirrored pass.
                unsigned mirror = reflectionActive && !ceiling && sectorMist[sector - sectors].reflective && std::abs(z - reflectionPlane) < 0.5f ? MODE_MIRROR_FLOOR : 0;
                if (!ceiling && sectorMist[sector - sectors].liquid)
                    mirror |= MODE_LIQUID;

                if (addExcavatedFlat(i, ceiling, -1 - lump, z, light, mirror | sectorMode(sector)))
                    continue;
                auto &out = batches[-1 - lump];
                size_t first = out.size();
                if (!addBrokenFlat(out, i, int(sector - sectors), ceiling, lumpImage(lump, true), z, light, mirror | sectorMode(sector)))
                    for (size_t n = 1; n + 1 < poly.size(); ++n)
                        for (Point p : {poly[0], poly[n], poly[n + 1]})
                            out.push_back({p.x, p.y, z, p.x, -p.y, light, mirror | sectorMode(sector)});
#ifdef DOOM_BOOM_SECTORS
                float ox = units(ceiling ? visual->ceiling_xoffs : visual->floor_xoffs), oy = units(ceiling ? visual->ceiling_yoffs : visual->floor_yoffs);
                for (size_t n = first; n < out.size(); n++)
                {
                    out[n].u += ox;
                    out[n].v += oy;
                }
#endif
                if(traceVisibility)(ceiling?traceVisibility->ceilings:traceVisibility->floors)+=int((out.size()-first)/3);
                lampGlow(out, first, sector, lumpImage(lump, true));
            }
        }
    }
    // The renderer and its attached effects use the same texel anchor and
    // clipping for one-sided, pegged and masked wall sections.
    static bool mappedWallTexture(const line_t &line,const side_t &side,const sector_t *back,int part,
                                  float floor,float ceil,float bf,float bc,WallSpan &span)
    {
        switch(part)
        {
        case 0:
            span.bottom=floor;span.top=ceil;span.texture=side.midtexture;
            span.anchor=span.texture&&(line.flags&ML_DONTPEGBOTTOM)?
                floor+units(textureheight[span.texture]):ceil;
            break;
        case 1:
            if(bc>=ceil||(side.sector->ceilingpic==skyflatnum&&back->ceilingpic==skyflatnum))return false;
            span.bottom=std::max(bc,floor);span.top=ceil;span.texture=side.toptexture;
            span.anchor=(line.flags&ML_DONTPEGTOP)?ceil:bc+(span.texture?units(textureheight[span.texture]):0);
            break;
        case 2:
            if(bf<=floor)return false;
            span.bottom=floor;span.top=std::min(bf,ceil);span.texture=side.bottomtexture;
            span.anchor=(line.flags&ML_DONTPEGBOTTOM)?ceil:bf;
            break;
        case 3:
        {
            if(!side.midtexture)return false;
            span.texture=side.midtexture;
            const float low=std::max(floor,bf),high=std::min(ceil,bc);
            int width,height;
            R_TextureDimensions(texturetranslation[span.texture],&width,&height);
            span.anchor=((line.flags&ML_DONTPEGBOTTOM)?low+height:high)+units(side.rowoffset);
            span.bottom=std::max(low,span.anchor-height);
            span.top=std::min(high,span.anchor);
            return true;
        }
        default:return false;
        }
        span.anchor+=units(side.rowoffset);
        return true;
    }

    bool wallAmbienceSpan(const WallHit &hit,WallSpan &span,bool simulation)
    {
        if(hit.line<0||hit.line>=numlines||hit.side<0||hit.side>1)return false;
        const line_t &line=lines[hit.line];
        if(line.sidenum[hit.side]<0)return false;
        const side_t &side=sides[line.sidenum[hit.side]];
        const sector_t *front=side.sector,*back=hit.side?line.frontsector:line.backsector;
        if((back==nullptr)!=(hit.section==0))return false;
        if(digMeshEnabled()&&((front->tag==19001)||(back&&back->tag==19001)))return false;
        float damage[4];
        if(P_GlobalDigEnabled()&&P_GlobalDigBounds(hit.line,hit.side,damage))return false;
#ifdef DOOM_BOOM_SECTORS
        if(hit.section==3&&line.tranlump)return false;
#endif
        auto heights=[&](const sector_t *sector,int facing,float &floor,float &ceil) {
            (void)facing;
            floor=simulation?units(sector->floorheight):floorZ(sector);
            ceil=simulation?units(sector->ceilingheight):ceilZ(sector);
#ifdef DOOM_BOOM_SECTORS
            sector_t fake;
            if(P_BoomRenderSector(const_cast<sector_t*>(sector),&fake,facing)!=sector) {
                floor=units(fake.floorheight);ceil=units(fake.ceilingheight);
            }
#endif
        };
        float floor,ceil,bf=0,bc=0;
        heights(front,0,floor,ceil);
        if(back)heights(back,1,bf,bc);
        else P_GlobalDigBreachRoomBounds(int(front-sectors),&floor,&ceil);
        if(!mappedWallTexture(line,side,back,hit.section,floor,ceil,bf,bc,span)||
           span.texture<=0||span.top<=span.bottom)return false;
        span.texture=texturetranslation[span.texture];
        if(span.texture<=0||span.texture==skytexture)return false;
        const vertex_t *a=hit.side?line.v2:line.v1,*b=hit.side?line.v1:line.v2;
        span.a={units(a->x),units(a->y)};span.b={units(b->x),units(b->y)};
        return true;
    }

    // The upper, lower, middle and one-sided wall sections of every line side,
    // and sky walls along the edges of sky ceilings.
    // allSides: also wall sides facing away from the eye, for frames that
    // capture glass probes from elsewhere.
    static void wallGeometry(const Uniforms &camera, const std::vector<float> &skyTop, bool allSides, const std::vector<char> *regionWalls=nullptr)
    {
        auto skyWall = [](const sector_t *sector, Point a, Point b, float bottom, float top)
        {
            if (top <= bottom)
                return;
            for (const Vertex &v : {Vertex{a.x, a.y, bottom}, Vertex{b.x, b.y, bottom}, Vertex{b.x, b.y, top},
                                    Vertex{a.x, a.y, bottom}, Vertex{b.x, b.y, top}, Vertex{a.x, a.y, top}})
                skyOutput(sector).push_back(v);
        };
        for (int i = 0; i < numlines; ++i)
        {
            ++processedLines;
            bool rejected=(regionWalls&&!(*regionWalls)[i])||(cullWorld&&worldFrustum.outside(wallBounds[i]));
            if(rejected)++rejectedLines;
            const line_t &line = lines[i];
            if (digMeshEnabled() && ((line.frontsector && line.frontsector->tag == 19001) || (line.backsector && line.backsector->tag == 19001)))
                continue;
            for (int side = 0; side < 2; ++side)
            {
                if (line.sidenum[side] < 0)
                    continue;
                const side_t &s = sides[line.sidenum[side]];
                trackWallLightMaterial(line.sidenum[side],s);
                const sector_t *front = s.sector, *back = side ? line.frontsector : line.backsector;
                Point a = {units((side ? line.v2 : line.v1)->x), units((side ? line.v2 : line.v1)->y)};
                Point b = {units((side ? line.v1 : line.v2)->x), units((side ? line.v1 : line.v2)->y)};
                // Keep span/light collection, including emitters outside the view.
                // addWall exits after wallLights, before generating vertices.
                bool facing = !rejected&&(allSides || (b.x - a.x) * (camera.eye[1] - a.y) - (b.y - a.y) * (camera.eye[0] - a.x) <= 0);
                if (!facing && P_GlobalDigEnabled())
                {
                    float damage[4];
                    facing = P_GlobalDigBounds(i, side, damage) != 0;
                }
                float floor = floorZ(front), ceil = ceilZ(front), light = lighting(front);
#ifdef DOOM_BOOM_SECTORS
                sector_t boomFront, boomBack;
                const sector_t *vf = P_BoomRenderSector(const_cast<sector_t *>(front), &boomFront, 0);
                const sector_t *vb = back ? P_BoomRenderSector(const_cast<sector_t *>(back), &boomBack, 1) : nullptr;
                if (vf != front)
                {
                    floor = units(vf->floorheight);
                    ceil = units(vf->ceilingheight);
                }
#endif
                if (std::abs(b.y - a.y) < 0.01)
                    light = std::max(0.1f, light - 0.04f);
                if (std::abs(b.x - a.x) < 0.01)
                    light = std::min(1.0f, light + 0.04f);
                float bf = back ? floorZ(back) : 0, bc = back ? ceilZ(back) : 0;
#ifdef DOOM_BOOM_SECTORS
                if (back && vb != back)
                {
                    bf = units(vb->floorheight);
                    bc = units(vb->ceilingheight);
                }
#endif
                if (!back)
                    P_GlobalDigBreachRoomBounds(int(front - sectors), &floor, &ceil);
                for(int part=back?1:0;part<=(back?3:0);++part)
                {
                    WallSpan span;
                    if(mappedWallTexture(line,s,back,part,floor,ceil,bf,bc,span))
                        addWall(line,side,a,b,span.bottom,span.top,span.texture,span.anchor,light,facing,part);
                }
                if (!rejected&&front->ceilingpic == skyflatnum)
                    skyWall(front, a, b, back && back->ceilingpic == skyflatnum ? std::max(skyTop[back - sectors], floor) : ceil, skyTop[front - sectors]);
            }
        }
    }
    struct Caster
    {
        const mobj_t *thing;
        const Image *image;
        int lump;
        bool flip;
        float x, y, z, distance;
        RagdollCard card{};
        float roll=0,pivot=0,pivotDown=0;
    };
    // The rotation of a sprite seen from (dx,dy) away, for a thing facing angle.
    static unsigned spriteRotation(float dx, float dy, angle_t facing)
    {
        angle_t angle = (angle_t)(int64_t)(atan2(dy, dx) * (4294967296.0 / (2 * doomPi)));
        return (angle - facing + (unsigned)(ANG45 / 2) * 9) >> 29;
    }
    // The classic flashlight goes to beam in the shaders' 1/8 steps.
    // Actors can also collect the lights above their feet that cast shadows.
    static void dynamicThingLight(float x, float y, float z, std::array<float, 3> &pulse, std::array<float, 3> &beam,
                                  ShadowLights *shadowLights = nullptr, const mobj_t *thing = nullptr, float feet = 0)
    {
        for (unsigned n = 0; n < flashes.count; ++n)
        {
            if (fogOnly[n])
                continue;
            float contribution = flashAt(x, y, z, flashes.lights[n]);
            if (settings.classicFlashlight && doom_flash_handheld(&flashes.lights[n]))
            {
                float stepped = std::floor(std::min(contribution, 1.0f) * 8 + 0.5f) / 8;
                for (int c = 0; c < 3; ++c)
                    beam[c] += stepped * flashes.lights[n].color[c];
            }
            else
            {
                // Static lights reach sprites through the baked light at their feet.
                float dynamic = contribution * (1 - (bakedLightsActive ? flashes.lights[n].baked : 0));
                for (int c = 0; c < 3; ++c)
                    pulse[c] += dynamic * flashes.lights[n].color[c];
            }
            const bool bounce = lightKinds[n] == I_RENDER3D_LIGHT_FLASHLIGHT && flashes.lights[n].direction[3] <= 0;
            if (shadowLights && !bounce && lightSources[n] != thing && flashes.lights[n].position[2] > feet + 8)
            {
                const Flash &f = flashes.lights[n];
                shadowLights->add({f.position[0], f.position[1], f.position[2], contribution});
            }
        }
    }
    static float spriteAmbientAt(float x, float y, float z, const sector_t *sector, float light)
    {
        return sunLightAt(x, y, z, sector, flowLightAt(x, y, sector, seamLightAt(x, y, sector, light)));
    }
    static void addSpriteLight(std::array<float, 3> &pulse, const std::array<float, 3> &baked,
                               const std::array<float, 3> &beam, float ambient)
    {
        for (int c = 0; c < 3; ++c)
        {
            pulse[c] += baked[c];
            pulse[c] += beam[c] * std::max(0.0f, 1.2f - ambient - pulse[c]);
        }
    }
    SpriteLighting spriteLightingAt(float x, float y, float z, const sector_t *sector)
    {
        const float ambient = sector ? spriteAmbientAt(x, y, z, sector, lighting(sector)) : 0.5f;
        StaticSample statics;
        const auto baked = sector ? bakedLightAt(x, y, z, sector, &statics) : std::array<float, 3>{};
        std::array<float, 3> pulse{}, beam{};
        dynamicThingLight(x, y, z, pulse, beam);
        addSpriteLight(pulse, baked, beam, ambient);
        return {ambient, pulse, packedLampTint(statics, ambient),
                sector ? sunVisibilityAt(x,y,z,sector) : 0.0f,
                sector ? sunCloudTransmissionAt(x,y,z) : 1.0f};
    }
    std::array<float, 3> spriteIllumination(const SpriteLighting &light, const Uniforms &camera)
    {
        std::array<float, 3> result;
        for (int c = 0; c < 3; ++c)
        {
            const float tint = ((light.lampTint >> (8 * c)) & 255u) / 255.f;
            const float directSun=light.sunVisibility*light.sunCloudTransmission*camera.sun[3]*globalSunDirectScale;
            result[c] = camera.effects[2] == 0
                ? std::clamp(light.ambient * tint + light.pulse[c] + camera.flashlightTint[c] + camera.sun[c]*directSun, 0.f, 2.2f)
                : 1.f;
        }
        return result;
    }
    // Immutable scene inputs, independent output per actor. No image-cache or
    // geometry mutation occurs in the workers.
    struct ActorPresentation
    {
        mobj_t *thing;
        int sector;
        float x, y, z;
        bool mirrored, culled = false, regionCulled = false;
    };
    struct ThingLighting : ActorPresentation
    {
        std::array<float, 3> pulse{}, beam{}, baked{};
        float sunVisibility=0;
        float sunCloudTransmission=1.0f;
        ShadowLights shadows;
        StaticSample statics;
    };
    static void lightThing(ThingLighting &v)
    {
        if (v.culled)
            return;
        MP_AUTO(MP_SPRITE_LIGHT);
        v.pulse = {};
        v.beam = {};
        v.shadows = {};
        v.statics = {};
        const float centerZ = v.z + units(v.thing->height) * 0.5f;
        v.sunVisibility=sunVisibilityAt(v.x,v.y,centerZ,&sectors[v.sector]);
        v.sunCloudTransmission=sunCloudTransmissionAt(v.x,v.y,centerZ);
        dynamicThingLight(v.x, v.y, centerZ, v.pulse, v.beam, &v.shadows, v.thing, v.z);
        v.baked = bakedLightAt(v.x, v.y, centerZ, &sectors[v.sector], &v.statics);
        staticShadows(v.statics, v.z, v.shadows);
    }
    struct FilterArtwork
    {
        int width = 0, height = 0, left = 0, top = 0;
        bool read = false, valid = false;
    };
    static std::vector<FilterArtwork> filterArtwork;
    static std::vector<byte> filterPatch;
    static SpriteVisibilityStats filterStats{};
    void spriteFilteringShutdown()
    {
        filterArtwork.clear();
        filterPatch.clear();
        filterStats = {};
    }
    static const FilterArtwork *filterDimensions(int lump)
    {
        int index = lump - firstspritelump;
        if (index < 0 || index >= numspritelumps)
            return nullptr;
        if (filterArtwork.size() != (size_t)numspritelumps)
            filterArtwork.resize(numspritelumps);
        auto &a = filterArtwork[index];
        if (!a.read)
        {
            a.read = true;
            int bytes = W_LumpLength(lump);
            // Read without adding zone-cache allocations ahead of the original
            // draw order. Oversized/uncertain resources keep the original path.
            if (bytes >= 8 && bytes <= 32 * 1024 * 1024)
            {
                filterPatch.resize(bytes);
                W_ReadLump(lump, filterPatch.data());
                const patch_t *p = (const patch_t *)filterPatch.data();
                a.width = SHORT(p->width);
                a.height = SHORT(p->height);
                a.left = SHORT(p->leftoffset);
                a.top = SHORT(p->topoffset);
                a.valid = a.width > 0 && a.height > 0 && a.width <= 8192 && a.height <= 8192 && 8 + (size_t)a.width * 4 <= (size_t)bytes;
            }
        }
        return a.valid ? &a : nullptr;
    }
    static bool filterThing(const ActorPresentation &item, const Uniforms &camera, float fraction,
                            doom_sprite_frustum::Bounds *eligibleBounds=nullptr, bool liquidRegionProbe=false)
    {
        auto keep = [](int reason)
        {++filterStats.fallback[reason];return false; };
        const mobj_t *thing = item.thing;
        int moduleFrame=0;if(P_AbyssalModuleFrame(thing,&moduleFrame))return keep(SVF_OTHER);
        if (settings.ps2Style || thing->player || thing->health <= 0 || !(thing->flags & MF_COUNTKILL) ||
            (thing->flags & (MF_CORPSE | MF_MISSILE)) || !thing->subsector || !thing->info)
            return keep(SVF_OTHER);
        if (voxelMonster(*thing))
            return keep(SVF_VOXEL);
        BodyPose pose{};
        DeathView death = {thing->sprite, thing->frame, thing->angle, false, 1, 0, {}};
        if (bodyPose(*thing, fraction, pose) || (settings.deathDirector && deathView(*thing, fraction, death)))
            return keep(SVF_POSE);
        WoundSpot spot;
        if (woundSpots(thing, &spot, 1))
            return keep(SVF_WOUND);
        if ((size_t)item.sector >= sectorMist.size())
            return keep(SVF_LIQUID);
        const bool liquid=sectorMist[item.sector].liquid;
        // Liquid collars are emitted only within 1024 units. Keep that entire
        // range plus a numerical margin; do not broaden ordinary frustum culling.
        if(liquid&&(!liquidRegionProbe||!eligibleBounds||
           !std::isfinite(item.x)||!std::isfinite(item.y)||
           !std::isfinite(camera.eye[0])||!std::isfinite(camera.eye[1])||
           std::hypot(item.x-camera.eye[0],item.y-camera.eye[1])<1026.f))
            return keep(SVF_LIQUID);
        if (!prepareCriticalSurface)
            return keep(liquid?SVF_LIQUID:SVF_OTHER);
        const auto &sf = sprites[thing->sprite].spriteframes[thing->frame & FF_FRAMEMASK];
        unsigned rotation = sf.rotate ? spriteRotation(units(thing->x) - camera.eye[0], units(thing->y) - camera.eye[1], thing->angle) : 0u;
        const auto *art = filterDimensions(firstspritelump + sf.lump[rotation]);
        if (!art)
            return keep(liquid?SVF_LIQUID:SVF_ARTWORK);
        using namespace doom_sprite_frustum;
        float floor = floorZ(&sectors[item.sector]), ceiling = ceilZ(&sectors[item.sector]);
        Camera view{{camera.eye[0], camera.eye[1], camera.eye[2]},
                    {camera.right[0], camera.right[1], camera.right[2]},
                    {camera.up[0], camera.up[1], camera.up[2]},
                    {camera.forward[0], camera.forward[1], camera.forward[2]},
                    camera.projection[0],
                    camera.projection[1],
                    camera.projection[2]};
        Bounds bounds = artwork(item.x, item.y, item.z, art->width, art->height, art->left, art->top, view.right, floor, ceiling, sectors[item.sector].ceilingpic != skyflatnum);
        double reach = shadowReach();
        // Shadow vertices include distance-dependent decal lift. Bound its maximum
        // over the entire horizontal footprint, not just at the actor centre.
        double far = std::hypot(item.x - camera.eye[0], item.y - camera.eye[1]) + 2 * reach;
        include(bounds, {{item.x - reach, item.y - reach, floor - 1.}, {item.x + reach, item.y + reach, floor + 2 * (.15 + far * .0004) + 1}});
        if (!valid(bounds) || !finite(view.eye) || !std::isfinite(floor) || !std::isfinite(ceiling))
            return keep(liquid?SVF_LIQUID:SVF_INVALID);
        if (eligibleBounds) *eligibleBounds=bounds;
        // Footclip changes Z only. The region predicate uses XY, and the
        // shadow envelope is unchanged. No new liquid frustum decisions.
        if(liquid)return keep(SVF_LIQUID);
        ++filterStats.eligible;
        if (!outside(bounds, view))
            return false;
        ++filterStats.rejected;
        return true;
    }
    // Things standing in a liquid sink in a little, like Heretic's
    // footclip (the floor hides their feet; small pickups only a
    // little), and thick liquids wrap a wobbling collar of goo around
    // them. Pools are often several sectors at one height, so every
    // liquid floor counts, not only pits. Returns how far the sprite sinks.
    static float sinkInLiquid(const mobj_t *thing, int i, const Image &image, float x, float y, const Uniforms &camera, bool collar = true, bool down = false)
    {
        if (!settings.splashes || (size_t)i >= sectorMist.size() || !sectorMist[i].liquid || (!down && thing->z > sectors[i].floorheight) ||
            (thing->flags & (MF_MISSILE | MF_NOBLOCKMAP | MF_FLOAT)) || sectors[i].floorpic == skyflatnum)
            return 0;
        if (collar && sectorMist[i].thick && !(thing->flags & MF_SPECIAL) && std::hypot(x - camera.eye[0], y - camera.eye[1]) < 1024)
        {
            float r = units(thing->radius) * 0.55f;
            int tic = leveltime / 4;
            uint32_t seed = (uint32_t)(uintptr_t)thing;
            auto color = gooColor(i, seed, x, y, floorZ(&sectors[i]), camera);
            for (int k = 0; k < 6; ++k)
            {
                float angle = (k + hashUnit(k, tic, seed) * 0.5f) * doomPi / 3, wobble = r * (0.9f + 0.25f * hashUnit(k, tic, seed ^ 3u));
                pixelBlock(particleVertices, camera, x + std::cos(angle) * wobble, y + std::sin(angle) * wobble, floorZ(&sectors[i]) + 0.2f, 2.0f, 0.6f, color, true, &color);
            }
        }
        return std::min(8.0f, image.height * 0.35f);
    }
    static bool filteredWoundView(const ActorPresentation &v, const Uniforms &camera, bool optimize)
    {
        // Preserve the original image-cache allocation order and surface semantics,
        // including off-camera cosmetic impacts; skip only lighting/drawing work.
        const mobj_t *thing = v.thing;
        int moduleFrame=0;if(P_AbyssalModuleFrame(thing,&moduleFrame))return true;
        const auto &sf = sprites[thing->sprite].spriteframes[thing->frame & FF_FRAMEMASK];
        unsigned rotation = sf.rotate ? spriteRotation(units(thing->x) - camera.eye[0], units(thing->y) - camera.eye[1], thing->angle) : 0u;
        Image &image = lumpImage(firstspritelump + sf.lump[rotation], false);
        // Preserve image-cache accesses even when woundView would do nothing.
        if(optimize&&!woundViewRequired(thing))return true;
        float top = v.z + image.top, bottom = top - image.height, floor = floorZ(&sectors[v.sector]), ceiling = ceilZ(&sectors[v.sector]);
        float shift = std::max(0.f, floor - bottom);
        if (sectors[v.sector].ceilingpic != skyflatnum && ceiling - floor >= image.height)
            shift = std::min(shift, ceiling - top);
        top += shift;
        bottom += shift;
        const float fittedFeet=top-image.top;
        // New regional liquid rejections must retain the same footclip as
        // addThing's unposed living-monster emit path. No collar is generated
        // here: eligibility retained all actors inside the collar range.
        const float sink=v.regionCulled&&(size_t)v.sector<sectorMist.size()&&sectorMist[v.sector].liquid?
            sinkInLiquid(thing,v.sector,image,v.x,v.y,camera,false):0.f;
        top-=sink;bottom-=sink;
        woundView(thing, players[displayplayer].mo, image, sf.flip[rotation], v.x, v.y, fittedFeet-sink, top, bottom, camera.right[0], camera.right[1], nullptr, (int)rotation);
        return false;
    }
    void criticalSurface(mobj_t *thing, mobj_t *viewer)
    {
        if (!thing || !viewer || !thing->subsector || corpseReaction(thing) || P_HazardAcidCorpse(thing) || thing->sprite < 0 || thing->sprite >= numsprites)
            return;
        const auto &sprite = sprites[thing->sprite];
        int frame = thing->frame & FF_FRAMEMASK;
        if (frame >= sprite.numframes)
            return;
        const auto &sf = sprite.spriteframes[frame];
        unsigned rotation = sf.rotate ? spriteRotation(units(thing->x - viewer->x), units(thing->y - viewer->y), thing->angle) : 0u;
        const Image &image = lumpImage(firstspritelump + sf.lump[rotation], false);
        float x = units(thing->x), y = units(thing->y), z = units(thing->z);
        BodyPose pose{};
        bool posed = bodyPose(*thing, 1, pose);
        if (posed)
            z += pose.lift;
        int i = (int)(thing->subsector->sector - sectors);
        float top = z + image.top, bottom = top - image.height;
        float floor = floorZ(&sectors[i]), ceiling = ceilZ(&sectors[i]);
        float shift = std::max(0.f, floor - bottom);
        if (sectors[i].ceilingpic != skyflatnum && ceiling - floor >= image.height)
            shift = std::min(shift, ceiling - top);
        top += shift;
        bottom += shift;
        Uniforms camera{};
        camera.eye[0] = units(viewer->x);
        camera.eye[1] = units(viewer->y);
        float sink = sinkInLiquid(thing, i, image, x, y, camera, false);
        float yaw = (float)(viewer->angle * (2 * doomPi / 4294967296.0));
        woundView(thing, viewer, image, sf.flip[rotation], x, y, top - image.top - sink, top - sink, bottom - sink,
                  std::sin(yaw), -std::cos(yaw), posed ? &pose : nullptr, (int)rotation);
    }
    // The glass mirror's view (glassMirrorActive) for the sprites drawn into it:
    // the mirrored eye, and the right of an ordinary camera there. The mirror
    // pass's own axes are reflected, which already flips its whole image left
    // to right, so sprites are laid out as that unflipped camera sees them, the
    // reflected right reversed; otherwise they turn the wrong way in the glass.
    struct MirrorView
    {
        float eye[2], right[2];
    };
    static bool visibleEyeInjuryActive(mobj_t *actor)
    {
        return settings.accelerated && settings.enhancedWeakPoints && settings.eyeInjuries &&
               settings.visibleEyeInjuries && actor->health > 0 && !actor->player &&
               (actor->type == MT_HEAD || actor->type == MT_PAIN) && P_WeakpointBlind(actor);
    }

#include "demon_immersion.inc"

    // One thing in sector i: its shadows, light, liquid footclip and sprite
    // quad. Things the flashlight beam can outline join casters. With mirror,
    // also its quad for the glass mirror (mirrorBatches), from the same light:
    // seen from the mirrored eye, so its frame shows the side facing the glass,
    // and facing the mirrored camera. The player's own sprite gets only that one.
    static unsigned spectralAuraCount=0;
    static void addThing(mobj_t *thing, int i, const Uniforms &camera, float fraction, const Flash *beam, std::vector<Caster> &casters,
                         const MirrorView *mirror, const ThingLighting &lit)
    {
        const int proton=P_ProtonState(thing);
        const bool protonHeld=P_ProtonHeld(thing)!=0;
        const float protonCrush=P_ProtonProgress(thing);
        bool self = thing == players[displayplayer].mo && !director_view_active;
        if ((self && !mirror) || thing->sprite < 0 || thing->sprite >= numsprites)
            return;
        const float nullDissolve=P_WcfEnergyDissolve(thing);
        int moduleFrame=0;const int moduleId=P_AbyssalModuleFrame(thing,&moduleFrame);
        if(moduleId){
            if(nullDissolve>=1.f)return;
            const auto *reaction=corpseReaction(thing);if(reaction&&reaction->complete())return;
            float x,y,z;interpolatedPosition(*thing,fraction,x,y,z);
            const bool shot=moduleFrame>=32;
            const bool bright=shot||(thing->frame&FF_FULLBRIGHT);
            float ambient=bright?1.f:spriteAmbientAt(x,y,z+units(thing->height)*.5f,&sectors[i],lighting(&sectors[i]));
            auto pulse=lit.pulse;if(!bright)addSpriteLight(pulse,lit.baked,lit.beam,ambient);else pulse={};
            const float emerging=std::clamp(float(P_AbyssalModuleEmergence(thing))/TICRATE,0.f,1.f);
            const bool moduleGlow=settings.emissive&&settings.abyssalVisuals&&(shot||thing->health>0);
            if(moduleGlow&&!shot&&moduleId==ABYSSAL_FLESHWIZARD)ambient=std::max(ambient,.38f);
            if(!shot&&moduleId==ABYSSAL_BLOT&&emerging>0.f){const auto yaw=thing->angle>>ANGLETOFINESHIFT;x-=units(finecosine[yaw])*24.f*emerging;y-=units(finesine[yaw])*24.f*emerging;}
            const int ghostAge=P_AbyssalGhostMeltAge(thing);
            const float ghostMelt=ghostAge>=0?std::clamp(float(ghostAge)/ACID_DISSOLVE_TICS,0.f,1.f):0.f;
            const float consumed=std::max(reaction?std::clamp(reaction->progress,0.f,1.f):0.f,ghostMelt*.78f);
            auto moduleCard=[&](std::map<int,std::vector<Vertex>>&out,const float*eye,const float*right){
                const unsigned rot=spriteRotation(x-eye[0],y-eye[1],thing->angle);
                bool flip=false;int key=0;Image *art=monsterModuleImage(moduleId,moduleFrame,rot,flip,key);
                const bool ghostResidue=ghostAge>=ACID_DISSOLVE_TICS;
                if(ghostResidue){art=dissolvedCorpseImage(key);flip=false;if(!art)return true;}
                if(!art)return false;
                // Original art uses native pixel coordinates. Fit living collision vertically
                // where possible, while preserving the supplied offsets and proportions.
                float scale=shot?(moduleId==ABYSSAL_AZAZEL?.65f:1.f):1.f;
                if(!shot&&thing->health>0&&art->height>0){
                    if(moduleId>=ABYSSAL_BLOOD_GHOST)scale=std::min(scale,units(thing->height)/float(art->height));
                    scale=std::min(scale,std::max(0.1f,(ceilZ(&sectors[i])-floorZ(&sectors[i]))/float(art->height)));
                }
                const float offset=flip?float(art->width-art->left):float(art->left);
                float l=-offset*scale,r=l+art->width*scale,t=z+art->top*scale,b=t-art->height*scale;
                if(!shot){const float shift=std::max(0.f,floorZ(&sectors[i])-b);t+=shift;b+=shift;
                    if(ghostAge>=0){b=units(thing->floorz)+.5f;t=b+art->height*scale;}
                    if(!ghostResidue)t=b+(t-b)*(1.f-consumed)*(1.f-.9f*emerging);}
                unsigned mode=MODE_SPRITE;
                if(!shot&&thing->health>0)mode|=MODE_SPECTRAL_MONSTER;
                if(moduleGlow&&!ghostResidue&&!art->emission.empty())mode|=MODE_MODULE_EMISSION;
                const unsigned tint=bright?0xffffffffu:packedLampTint(lit.statics,ambient);
                auto vert=[&](float d,float zz,float u,float vv){Vertex v{x+right[0]*d,y+right[1]*d,zz,u,vv,ambient,mode};
                    v.red=pulse[0];v.green=pulse[1];v.blue=pulse[2];v.lampTint=tint;
                    if(mode&MODE_MODULE_EMISSION)v.statics=hf_module_glow::tint(moduleId);
                    if(nullDissolve>0.f){v.sunU=-3.f;v.sunV=nullDissolve;}return v;};
                const float u0=flip?float(art->width):0.f,u1=flip?0.f:float(art->width);
                quad(out[key],vert(l,t,u0,0),vert(r,t,u1,0),vert(r,b,u1,float(art->height)),vert(l,b,u0,float(art->height)));
                // Use the existing depth-tested silhouette halo. The main view
                // only; reflected sprite pixels still retain their emission.
                if(&out==&batches&&!self&&moduleGlow&&!shot&&hf_module_glow::aura(moduleId)&&
                   spectralAuraCount<32&&art->width>0&&art->height>0){
                    ++spectralAuraCount;constexpr float pad=6.f;
                    const float dx=pad*(r-l)/art->width,dz=pad*(t-b)/art->height;
                    const bool wizard=moduleId==ABYSSAL_FLESHWIZARD;
                    const auto auraVertex=[&](float across,float height,float u,float v){
                        Vertex q{x+right[0]*across-camera.forward[0]*.12f,y+right[1]*across-camera.forward[1]*.12f,height,u,v,wizard?.58f:.72f,MODE_SPECTRAL_AURA};
                        q.red=wizard?.66f:.52f;q.green=wizard?.66f:.015f;q.blue=wizard?.66f:.035f;
                        q.sunU=float(art->width);q.sunV=float(art->height);return q;
                    };
                    const float ul=flip?art->width+pad:-pad,ur=flip?-pad:art->width+pad;
                    quad(effectBatches[-1-key],auraVertex(l-dx,t+dz,ul,-pad),auraVertex(r+dx,t+dz,ur,-pad),
                         auraVertex(r+dx,b-dz,ur,art->height+pad),auraVertex(l-dx,b-dz,ul,art->height+pad));
                }
                return true;
            };
            bool rendered=false;if(!self)rendered=moduleCard(batches,camera.eye,camera.right);
            if(mirror)rendered=moduleCard(mirrorBatches,mirror->eye,mirror->right)||rendered;
            if(rendered)return; // ordinary host art remains an emergency fallback.
        }
        if(nullDissolve>0.f){
            if(nullDissolve>=1.f)return;
            const auto &spr=sprites[thing->sprite];const int f=thing->frame&FF_FRAMEMASK;
            if(f>=spr.numframes)return;const auto &sf=spr.spriteframes[f];
            const float x=units(thing->x),y=units(thing->y),z=units(thing->z);
            auto dissolveCard=[&](std::map<int,std::vector<Vertex>>&out,const float*eye,const float*right){
                unsigned rot=sf.rotate?spriteRotation(x-eye[0],y-eye[1],thing->angle):0u;
                int lump=firstspritelump+sf.lump[rot];auto&im=lumpImage(lump,false);
                float l=-float(im.left),r=l+im.width,t=z+im.top,b=t-im.height;
                auto v=[&](float d,float zz,float u,float vv){Vertex q{x+right[0]*d,y+right[1]*d,zz,u,vv,1.f,MODE_SPRITE};q.sunU=-3.f;q.sunV=nullDissolve;return q;};
                float u0=sf.flip[rot]?float(im.width):0.f,u1=sf.flip[rot]?0.f:float(im.width);
                quad(out[-1-lump],v(l,t,u0,0),v(r,t,u1,0),v(r,b,u1,float(im.height)),v(l,b,u0,float(im.height)));
            };
            if(!self)dissolveCard(batches,camera.eye,camera.right);
            if(mirror)dissolveCard(mirrorBatches,mirror->eye,mirror->right);
            return;
        }
        if (customGunPuff(thing) || liquidProjectileHidden(thing))
            return;
        // Reflected/voxel presentation retains the existing sprite/model path.
        if (!mirror && monsterProjectileVisual(*thing, camera, fraction))
            return;
        const auto *reaction=corpseReaction(thing);
        if(reaction&&reaction->complete())return;
        const float consumed=reaction?reaction->progress:0.f;
        const bool contactAcid=reaction&&reaction->medium==corpse_environment::Medium::Acid;
        const bool contactLava=reaction&&reaction->medium==corpse_environment::Medium::Lava;
        const bool acidCorpse=!reaction&&P_HazardAcidCorpse(thing);
        const bool lavaCorpse=!reaction&&P_HazardLavaCorpse(thing);
        wcf_arc_body arcMark{};
        const bool arcThermal=settings.gunImpacts&&P_WcfArcBody(thing,&arcMark);
        const bool arcGib=arcThermal&&arcMark.gib;
        const bool charred=lavaCorpse||P_CombatCharred(thing)||P_HellfireCharred(thing)||(arcGib&&arcMark.age>=4*TICRATE);
        const bool thermalBody=hellfireBodyMeltActive(thing);
        const int decay= !reaction && !self && !thing->player && !charred && !acidCorpse
            ? corpseDecayStage(thing) : 0;
        int putridKey=0;
        Image *putrid=nullptr;
        if(decay==doom_decay::putridStage) {
            const auto lifetime=corpseLifetime(thing);
            const bool green=(hash32(uint32_t(lifetime)^uint32_t(lifetime>>32))&1u)!=0;
            putrid=putridCorpseImage(thing->type,green,putridKey);
        }
        DeathView death = {thing->sprite, thing->frame, thing->angle, false, 1, 0, {}};
        bool directed = !self && !acidCorpse && !arcGib && deathView(*thing, fraction, death);
        if(reaction&&!death.ragdoll) {
            death.fall={};
            death.bend=0.f;
            death.settle=0.f;
        }
        if (death.sprite < 0 || death.sprite >= numsprites)
            return;
        const bool reactiveRemnant=!self&&!directed&&reactiveDecorationDestroyed(thing);
        if(reactiveRemnant)death.frame=reactiveDecorationRenderFrame(*thing); // Preserve native terminal floor frame.
        const auto &sprite = sprites[death.sprite];
        int frame = death.frame & FF_FRAMEMASK;
        if (frame >= sprite.numframes)
            return;
        const auto &sf = sprite.spriteframes[frame];
        auto rotationFrom = [&](const float *eye)
        { return sf.rotate && !death.fall.active ? spriteRotation(units(thing->x) - eye[0], units(thing->y) - eye[1], death.facing) : 0u; };
        auto flipped = [&](unsigned seen)
        { return !putrid && ((bool)sf.flip[seen] != death.mirror); };
        unsigned rotation = rotationFrom(camera.eye);
        int lump = firstspritelump + sf.lump[rotation];
        Image &image = lumpImage(lump, false);
        int remnantKey=-1-lump;
        Image *remnant=reactiveRemnant?reactiveDecorationImage(*thing,lump,remnantKey):nullptr;
        float x, y, z;
        interpolatedPosition(*thing, fraction, x, y, z);
        // A ragdoll is lit, sunk and grounded where its body lies, not where the corpse slid to: thrown
        // across a light's edge or down steps, it was lit as where it died.
        bool dollDown = false;
        if (death.ragdoll)
        {
            dollDown = ragdollWhere(*death.ragdoll, fraction, x, y, z);
            i = (int)(R_PointInSubsector((fixed_t)(x * FRACUNIT), (fixed_t)(y * FRACUNIT))->sector - sectors);
            if(putrid) {
                CorpseRestLocation rest;
                if(ragdollRestLocation(thing,rest)==CorpseRestState::Resting) {
                    x=rest.x;y=rest.y;i=rest.sector;z=floorZ(&sectors[i]);
                }
            }
        }
        // Hit flinches and death jolts (body_motion.cpp): drawn in strips, a hop lifts the body.
        // A directed death scales the jolt by its phase and adds the landing's settle.
        BodyPose pose;
        bool posed = !protonHeld && !putrid && !reaction && !self && !acidCorpse && !death.fall.active && (thing->flags & MF_COUNTKILL) && bodyPose(*thing, fraction, pose);
        if (directed && !reaction && !putrid)
        {
            if (!posed)
                pose = {};
            for (int k = 0; k < 2; ++k)
            {
                pose.lean[k] *= death.bend;
                pose.whip[k] *= death.bend;
            }
            pose.squash *= death.bend;
            pose.flatten = death.settle;
            posed = posed || death.settle > 0;
        }
        if (posed)
            z += pose.lift;
        const bool ragdoll = !putrid && death.ragdoll != nullptr;
        RagdollCard putridShadow{};
        if(putrid) {
            putridShadow.top=z+putrid->height;
            putridShadow.half=putrid->width*.5f;
            putridShadow.u1=putrid->width;putridShadow.v1=putrid->height;
        }
        const auto &shadowImage=putrid?*putrid:remnant?*remnant:image;
        const int shadowLump=putrid?-1-putridKey:remnant?-1-remnantKey:lump;
        const auto *shadowCard=putrid?&putridShadow:nullptr;
        const size_t casterIndex=casters.size();
        // Pickups use a neutral contact patch instead of the enemy's
        // projected silhouette. Reuse already computed local illumination.
        if (!self && !reaction && !ragdoll && (thing->flags & MF_SPECIAL)) {
            const float localLight=std::max({lit.baked[0],lit.baked[1],lit.baked[2],
                lit.beam[0],lit.beam[1],lit.beam[2],lit.pulse[0],lit.pulse[1],lit.pulse[2],
                lit.sunVisibility*lit.sunCloudTransmission*camera.sun[3]});
            addPickupContactShadow(*thing,image,x,y,z,camera,localLight);
        }
        const bool castsShadow=!reaction&&!self&&!acidCorpse&&!ragdoll&&camera.effects[2]==0;
        const bool pickupShadow=settings.itemShadows&&settings.itemShadowStrength>0.f&&projectedPickupShadow(*thing);
        const auto sunShadow=celestialSpriteShadow(x,y,z,lit.sunVisibility*lit.sunCloudTransmission*camera.sun[3]);
        if(castsShadow) {
            addEnemyShadow(*thing, shadowImage, shadowLump, flipped(rotation), x, y, z, camera, nullptr, false, shadowCard);
            if(sunShadow.strength>.025f)
                addEnemyShadow(*thing,shadowImage,shadowLump,flipped(rotation),x,y,z,camera,&sunShadow,false,shadowCard,true);
        }
        const bool solidCaster=!(thing->flags&(MF_MISSILE|MF_NOBLOCKMAP|MF_SPECIAL))&&
            (thing->flags&(MF_SOLID|MF_SHOOTABLE))&&!(death.frame&FF_FULLBRIGHT);
        if (!putrid&&castsShadow&&beam&&(solidCaster||pickupShadow))
            casters.push_back({thing, remnant?remnant:&image, remnant?-1-remnantKey:lump,
                (bool)flipped(rotation), x, y, z, std::hypot(x - camera.eye[0], y - camera.eye[1])});
        auto pulse = lit.pulse, beamLight = lit.beam, baked = lit.baked;
        const auto &shadowLights = lit.shadows;
        const auto &statics = lit.statics;
        if(castsShadow) {
            if(pickupShadow) {
                const ShadowLight *strongest=nullptr;
                for(const auto &source:shadowLights.lights) {
                    if(thing->sprite==SPR_BON1&&image.accentMaskKey&&
                       std::hypot(source.x-x,source.y-y,source.z-z)>=64.f)continue;
                    if(source.strength>.025f&&(!strongest||source.strength>strongest->strength))strongest=&source;
                }
                if(strongest)
                    addEnemyShadow(*thing,shadowImage,shadowLump,flipped(rotation),x,y,z,camera,strongest,false,shadowCard);
            } else for (const auto &light : shadowLights.lights)
                if(light.strength>.025f)
                    addEnemyShadow(*thing, shadowImage, shadowLump, flipped(rotation), x, y, z, camera, &light, false, shadowCard);
        }
        float light = lighting(&sectors[i], death.frame & FF_FULLBRIGHT);
        unsigned mode = MODE_SPRITE | (thing->flags & MF_SHADOW ? MODE_FUZZ : 0);
        // Per-pixel lighting from silhouette normals (flipped with a mirrored frame, below).
        // The translucent vial uses the point-sampled sprite lighting payload.
        if (settings.detail && !(death.frame & FF_FULLBRIGHT) &&
            !(image.accentMaskKey&&thing->sprite==SPR_BON1))
            mode |= MODE_RELIT;
        // Airborne blood shines like the floor blood (needs the normals of MODE_RELIT).
        if (settings.bloodShine && Game_ThingRole(thing->type) == GAME_THING_BLOOD && (mode & MODE_RELIT))
            mode |= MODE_WET_SPRITE;
        const bool eyeInjured = visibleEyeInjuryActive(thing) && !death.ragdoll &&
            !P_CombatCharred(thing) &&
            ((thing->type == MT_HEAD && death.sprite == SPR_HEAD) ||
             (thing->type == MT_PAIN && death.sprite == SPR_PAIN));
        if (settings.glowingEyes && (thing->flags & MF_COUNTKILL) && thing->health > 0 && !eyeInjured)
            mode |= MODE_GLOWING_EYES;
        if (!(death.frame & FF_FULLBRIGHT))
            light = spriteAmbientAt(x, y, z + units(thing->height) * 0.5f, &sectors[i], light);
        // MODE_SOFT: effect sprites (shots, puffs, fogs) dither out at floors
        // and ceilings and draw in front of walls within half their width.
        const int abyssalProfile=settings.abyssalVisuals?P_AbyssalVisualProfile(thing):0;
        const bool ghoulArt=abyssalProfile>=2&&abyssalProfile<=3&&settings.ghoulLighting;
        const bool bloodyArt=abyssalProfile>=4&&abyssalProfile<=5&&settings.bloodySoulLighting;
        const bool indexedArt=abyssalProfile>=6&&abyssalProfile<=10&&
            ((abyssalProfile==7||abyssalProfile==9)?settings.demonMarineLighting:settings.hellRevenantLighting);
        // Variant bits overlap the sector payload of soft sprites. Keep marked
        // FIRE/TFOG artwork depth-tested on the hard sprite path instead.
        bool soft = !ghoulArt && !bloodyArt && !indexedArt && settings.softSprites && ((thing->flags & MF_MISSILE) || ((thing->flags & MF_NOBLOCKMAP) && (thing->flags & MF_NOGRAVITY)));
        if (soft)
            mode |= MODE_SOFT | sectorMode(&sectors[i]);
        else if (!self && !thing->player && thing->health>0 && ((thing->flags&MF_COUNTKILL)||thing->type==MT_SKULL||thing->type==MT_SHADOWS) && (!(thing->flags&MF_SHADOW)||thing->type==MT_SHADOWS)) {
            mode |= MODE_SPECTRAL_MONSTER;
            if(camera.equipmentVision[0]>1.5f&&P_BiologicalEffectsAllowed(thing)&&P_WeakpointBleeding(thing))mode|=MODE_SPECTRAL_BLEED;
        }
        if(!soft&&settings.emissive&&monsterHandFire(*thing,death.sprite,death.frame))
            mode|=MODE_MONSTER_HAND_FIRE;
        const bool abyssalSprite=!soft&&(abyssalProfile==1||ghoulArt||bloodyArt||indexedArt);
        if(abyssalSprite) {
            if(indexedArt){mode|=MODE_ABYSSAL_INDEXED|(unsigned(abyssalProfile-5)<<MODE_ABYSSAL_PROFILE_SHIFT);mode&=~MODE_GLOWING_EYES;}
            else if(abyssalProfile==1)mode|=MODE_ABYSSAL_SOUL;
            else if(bloodyArt){mode|=abyssalProfile==4?MODE_ABYSSAL_BLOODY:MODE_ABYSSAL_BLOOD_SHOT;mode&=~MODE_GLOWING_EYES;}
            else {
                mode|=abyssalProfile==3?MODE_ABYSSAL_PORTAL:thing->type==MT_FIRE?MODE_ABYSSAL_CRIMSON:MODE_ABYSSAL_GHOUL;
                mode&=~MODE_GLOWING_EYES;
            }
        }
        if (thing->flags & MF_SPECIAL)
        {
            // Keep supplies readable; reserve bloom for light-emitting pickups.
            float phase = (float)((uintptr_t)thing % 997) * 0.37f;
            light = std::max(light, 0.5f + 0.08f * std::sin(gameSeconds() * 3.0f + phase));
            if (glowingPickup(thing->sprite))
                mode |= MODE_PICKUP;
        }
        // Emissive WAD frames keep their original white cores and artwork;
        // their light still illuminates surrounding surfaces and other sprites.
        // Detail sprites light themselves per pixel from the light mask, so
        // their tint carries only the baked light. With bake-only lights they
        // shape it by where it comes from (statics).
        // The classic beam lifts toward BEAM_CEILING (lighting.glsl), never past it, as in world.frag.
        if (mode & MODE_RELIT)
            pulse = baked;
        else
            addSpriteLight(pulse, baked, beamLight, light);
        // Detail sprites apply the same sunlight per pixel from their
        // silhouette normals in sprite_light.glsl. Flat sprites have no
        // usable normal map, so give them a bounded exposure contribution.
        if (!(mode & MODE_RELIT) && !(death.frame & FF_FULLBRIGHT)) {
            const float directSun=lit.sunVisibility*lit.sunCloudTransmission*camera.sun[3]*globalSunDirectScale;
            for(int c=0;c<3;++c)pulse[c]+=camera.sun[c]*directSun;
        }
        unsigned packedStatics = 0;
        float towards = std::sqrt(statics.towards[0] * statics.towards[0] + statics.towards[1] * statics.towards[1] + statics.towards[2] * statics.towards[2]);
        if (bakeOnlyActive && (mode & MODE_RELIT) && statics.amount > 0 && towards > 1e-6f)
        {
            for (int c = 0; c < 3; ++c)
                packedStatics |= (unsigned)std::lround((statics.towards[c] / towards * 0.5f + 0.5f) * 255) << (8 * c);
            packedStatics |= (unsigned)std::lround(std::clamp(towards / statics.amount, 0.0f, 1.0f) * 255) << 24;
        }
        if (death.frame & FF_FULLBRIGHT)
            pulse = {};
        unsigned tint = death.frame & FF_FULLBRIGHT ? 0xFFFFFFFFu : packedLampTint(statics, light);
        // Sprite lampTint alpha is unused by the sprite emission path; carry
        // the cached height-aware sun visibility for per-pixel relit shading.
        const float spriteSunVisibility=(death.frame & FF_FULLBRIGHT)?0.0f:lit.sunVisibility;
        tint=(tint&0x00FFFFFFu)|((unsigned)std::lround(std::clamp(spriteSunVisibility,0.0f,1.0f)*255.0f)<<24);
        // MODE_GROUNDED: grounding darkens the feet of things that rest on the floor.
        // Sprites have no sun map, so vSun carries strength and height above floor.
        float lift = units(thing->z - thing->floorz) + (posed ? pose.lift : 0), grounding = 1 - lift / 32;
        bool grounded = settings.detail && grounding > 0 && !(death.frame & FF_FULLBRIGHT) && !soft && Game_ThingRole(thing->type) != GAME_THING_BLOOD &&
                        !(thing->flags & (MF_SHADOW | MF_MISSILE | MF_SPAWNCEILING));
        // The quad for one view: that view's frame, facing along its right.
        auto emit = [&](std::map<int, std::vector<Vertex>> &out, unsigned seen, float rx, float ry, bool collar)
        {
            const unsigned pickupModule=P_WcfPickupVariant(thing);
            const auto*pickupDef=P_WcfDefinition(pickupModule);
            Image*pickupArt=pickupDef?wcfImage(pickupModule,pickupDef->pickup):nullptr;
            if (!pickupArt && !proton && !protonHeld && !abyssalSprite && !arcThermal && !putrid && !reactiveRemnant && !acidCorpse && !lavaCorpse && !death.ragdoll &&
                drawVoxel(out, *thing, death.sprite, death.frame, death.facing, x, y, z, light, baked, packedStatics, tint, camera)) {
                // Voxel substitution bypasses the sprite-texture path entirely.
                // Report it explicitly instead of falsely diagnosing missing age data.
                if(M_CheckParm((char*)"-decaydebug")) {
                    const int voxelDecayStage=corpseDecayStage(thing);
                    static int lastVoxelDiagnostic=-1;
                    if(voxelDecayStage && (lastVoxelDiagnostic<0||leveltime-lastVoxelDiagnostic>=10*TICRATE)) {
                        lastVoxelDiagnostic=leveltime;
                        std::fprintf(stderr,"HELLFORGE DECAY: VOXEL-SKIP actor=%d stage=%d (sprite recolor not supported on voxel models)\n",
                                     int(thing->type),voxelDecayStage);
                    }
                }
                return;
            }
            int lump = firstspritelump + sf.lump[seen], spriteKey = -1 - lump;
            int bloodTint = thing->type == MT_BLOOD ? (thing->flags & MF_TRANSLATION) >> MF_TRANSSHIFT : 0;
            Image &artwork = bloodTint ? bloodSpriteImage(lump, bloodTint, spriteKey) : lumpImage(lump, false);
            fp_projectile_t plasma{};
            const bool charged=p_fluid_plasma_fx&&(thing->sprite==SPR_PLSS||thing->sprite==SPR_PLSE)&&
                P_FluidPlasmaProjectile(thing,&plasma);
            Image &sourceImage=proton?protonCellImage(artwork,proton==PT_ARMING&&(leveltime/7)%2?6:proton,spriteKey):bloodyArt&&abyssalProfile==4?bloodySoulImage(lump,artwork,spriteKey):charged?plasmaEnergyImage(artwork,plasma.profile,spriteKey):P_DropItemsHellfire(thing)&&P_HellfireEnabled()?plasmaEnergyImage(artwork,FP_THERMAL,spriteKey):artwork;
            const bool oilRupture=thing->type==MT_MISC77&&thing->sprite==SPR_BEXP&&thing->state==&states[S_BEXP5]&&
                thing->health==0&&(thing->flags&MF_NOBLOOD);
            Image &baseImage = charred ? charredImage(sourceImage,spriteKey,spriteKey) :
                (thing->player||oilRupture) ? playerColourImage(sourceImage,spriteKey,(thing->flags&MF_TRANSLATION)>>MF_TRANSSHIFT,spriteKey) :
                sourceImage;
            // Keep the unmodified art authoritative for silhouette, pose, wound attachment
            // and hole-mask matching; only the sampled GPU texture changes with health.
            doom_pixel_fx::FireVisual fire;
            Image &treeImage = !self && !directed && !sf.rotate && settings.stormPixelFire &&
                infernoTreeFireVisual(thing,fire)
                ? burningWoodImage(baseImage,spriteKey,static_cast<unsigned>(fire.stage),fire.frame,spriteKey)
                : !self && infernoTreeCharred(thing) ? charredImage(baseImage,spriteKey,spriteKey) : baseImage;
            Image &skinImage = (&treeImage==&baseImage && !self && !death.ragdoll && settings.monsterSkinDamage && thing->health>0 && thing->info &&
                                !charred && !thermalBody && !P_HellfireRemaining(thing) && !thing->player && P_BiologicalEffectsAllowed(thing))
                ? monsterSkinImage(thing->type,lump,baseImage,thing->health,thing->info->spawnhealth,spriteKey)
                : treeImage;
            // Terminal-state eligibility and age come from the corpse tracker.
            // Conventional WAD variants are shared. A baked ragdoll updates
            // its own card while keeping the shape used by lighting and shadows.
            const int readyDecayStage = std::min(decay,doom_decay::putridStage-1);
            const int decayStage = !putrid && readyDecayStage && !death.ragdoll && death.sprite==thing->sprite
                ? readyDecayStage : 0;
            const int decayFamily=corpseDecayFamily(thing->type);
            const DecorationArt *art=!self&&!directed&&!sf.rotate?decorationArt(*thing,lump):nullptr;
            Image &eyeImage = eyeInjured
                ? monsterEyeInjuryImage(thing->type, lump, sourceImage, skinImage, spriteKey)
                : skinImage;
            Image &uncoatedImage=decayStage ? corpseDecayImage(lump,skinImage,decayStage,decayFamily,spriteKey) :
                art ? decorationStain(*art,skinImage,spriteKey) : eyeImage;
            Image *reactive=remnant;
            if(reactive)spriteKey=remnantKey;
            else if(!self&&!directed&&!sf.rotate)reactive=reactiveDecorationImage(*thing,lump,spriteKey);
            Image *residue=acidCorpse&&P_HazardDissolved(thing)?dissolvedCorpseImage(spriteKey):nullptr;
            if((acidCorpse||contactAcid)&&!residue)spriteKey=-1-lump;
            if(putrid)spriteKey=putridKey;
            Image &image=pickupArt?*pickupArt:putrid?*putrid:reactive?*reactive:residue?*residue:(acidCorpse||contactAcid)&&!death.ragdoll?acidCorpseImage(lump,sourceImage,spriteKey):
                acidCoatedImage(thing,uncoatedImage,spriteKey,camera.eye[0],camera.eye[1],flipped(seen),
                                uncoatedImage.eyeDamageMask.empty() ? nullptr : &sourceImage);
            if(pickupArt)spriteKey=wcfImageKey(pickupModule,pickupDef->pickup);
            // A traceable renderer hand-off is essential: isolated rule tests
            // cannot prove that the real game selects the new GPU texture.
            if(decay && (!death.ragdoll||putrid) && M_CheckParm((char*)"-decaydebug")) {
                static int lastRenderDiagnostic=-1;
                if(lastRenderDiagnostic<0||leveltime-lastRenderDiagnostic>=10*TICRATE) {
                    lastRenderDiagnostic=leveltime;
                    std::fprintf(stderr,"HELLFORGE DECAY: RENDER actor=%d stage=%d applied=%d actorSprite=%d drawnSprite=%d actorFrame=%d drawnFrame=%d fall=%d ragdoll=%d textureKey=%d\n",
                                 int(thing->type),decay,int(putrid||(decayStage!=0 && &uncoatedImage!=&skinImage)),
                                 int(thing->sprite),int(death.sprite),int(thing->frame&FF_FRAMEMASK),
                                 int(death.frame&FF_FRAMEMASK),int(death.fall.active),int(death.ragdoll!=nullptr),spriteKey);
                }
            }
            float left = -(float)image.left, right = left + image.width, top = z + image.top, bottom = top - image.height;
            if(protonCrush>0.f){
                float keep=std::max(.06f,1.f-protonCrush*protonCrush*.94f);
                float cx=(left+right)*.5f,cz=(top+bottom)*.5f;
                left=cx+(left-cx)*keep;right=cx+(right-cx)*keep;top=cz+(top-cz)*keep;bottom=cz+(bottom-cz)*keep;
            }
            if (charged) {
                // Keep a point-blank impact readable without filling the view.
                // Scale only the billboard around its center.
                const float distance=std::hypot(x-camera.eye[0],y-camera.eye[1],z-camera.eye[2]);
                const float nearScale=std::clamp(distance/64.f,.26f,1.f);
                const float scale=nearScale*(plasma.profile==FP_ION?.75f:.9f);
                const float centerX=(left+right)*.5f,centerZ=(top+bottom)*.5f;
                left=centerX+(left-centerX)*scale;right=centerX+(right-centerX)*scale;
                top=centerZ+(top-centerZ)*scale;bottom=centerZ+(bottom-centerZ)*scale;
            }
            // The living monster floor-fit below already corrects any art overhang.
            // Do not apply floorOverhang() again to the same sprite.
            const bool floorFittedMonster = (thing->flags & MF_COUNTKILL) && thing->health > 0;
            if (floorFittedMonster)
            {
                float floor = floorZ(&sectors[i]), ceiling = ceilZ(&sectors[i]);
                float shift = std::max(0.f, floor - bottom);
                if (sectors[i].ceilingpic != skyflatnum && ceiling - floor >= image.height)
                    shift = std::min(shift, ceiling - top);
                top += shift;
                bottom += shift;
            }
            float fittedFeet = top - image.top;
            if (!putrid && death.fall.active && !death.fall.rig)
            {
                // A fall's drawing set down on the floor, lifted, pressed flat.
                float keep = 1 - death.fall.flatten;
                top = z + (image.top - death.fall.ground) * keep + death.fall.lift;
                bottom = z + (image.top - image.height - death.fall.ground) * keep + death.fall.lift;
            }
            // float sink=!ragdoll?sinkInLiquid(thing,i,image,x,y,camera,collar):dollDown?sinkInLiquid(thing,i,image,x,y,camera,collar,true):0;top-=sink;bottom-=sink;
            float sink = acidCorpse ? 0.f : !ragdoll ? sinkInLiquid(thing, i, image, x, y, camera, collar) : dollDown ? sinkInLiquid(thing, i, image, x, y, camera, collar, true)
                                                                                                   : 0;
            if (!acidCorpse && !ragdoll && !death.fall.active && sink == 0 && !floorFittedMonster)
                sink = -floorOverhang(thing, i, image); // fallback for other sprite types
            top -= sink;
            bottom -= sink;
            if(putrid) {
                left=-image.width*.5f;right=-left;
                bottom=z-sink+.5f;top=bottom+image.height;
            }
            if(acidCorpse) {
                if(residue) {
                    const float scale=thing->type==MT_SERGEANT?1.3f:
                        (thing->type==MT_BRUISER||thing->type==MT_KNIGHT)?1.5f:1.f;
                    left=-image.width*scale*.5f;
                    right=-left;
                    bottom=units(thing->floorz)+.5f;
                    top=bottom+image.height*scale;
                } else {
                    const float t=float(P_HazardDeathAge(thing))/ACID_DISSOLVE_TICS;
                    const float collapse=t*t*(3.f-2.f*t);
                    bottom=std::max(bottom,std::min(z,units(thing->floorz))+.5f);
                    top=bottom+image.height*(1.f-.78f*collapse);
                }
            }

            if(reaction&&!ragdoll)top=bottom+(top-bottom)*(1.f-consumed);
            float pivotDown=0;
            const float reactionRoll=reactive?reactiveDecorationRoll(*thing,fraction):0.f;
            const auto *rollArt=art?art:(reactionRoll!=0?validatedDecorationArt(*thing,lump,frame):nullptr);
            const float ambientRoll=art?decorationRoll(*thing,*art,fraction,rx,ry,top,ceilZ(&sectors[i]),pivotDown):0.f;
            if(!art&&rollArt)pivotDown=std::max(0.f,top-ceilZ(&sectors[i]));
            const float maxRoll=reactive?doom_reactive_decor::rollLimit:.05236f;
            const float roll=std::clamp(ambientRoll+reactionRoll,-maxRoll,maxRoll);
            const float pivot=rollArt?decorationPivot(*rollArt,image,flipped(seen)):0.f;

            const bool flipImage=!residue&&flipped(seen);
            float u0 = flipImage ? image.width : 0, u1 = flipImage ? 0 : image.width;
            unsigned m = mode | ((mode & MODE_RELIT) && flipImage ? MODE_FLIPPED : 0);
            if(!bloodyArt&&settings.opticalGlow&&settings.emissive&&settings.opticalGlowIntensity>0.f&&camera.effects[2]==0&&
               !charred&&!reactive&&!residue&&!putrid&&!death.ragdoll&&!acidCorpse&&!contactAcid&&!oilRupture) {
                const bool treeFire=fire.ember>0.f&& &image==&treeImage&&burningWoodEmbers(spriteKey);
                const bool rocket=death.sprite==SPR_MISL&&(death.frame&FF_FRAMEMASK)==0;
                if((treeFire||(proton&&proton!=PT_SPENT)||opticalSpriteSource(*thing,death.sprite,death.frame))&&
                   prepareOpticalSpriteMask(image,nullptr,rocket))
                    m|=MODE_OPTICAL_GLOW_SOURCE;
            }
            const float flareWeight=(&out==&batches&&!self&&!soft&&!bloodyArt&&!charred&&!reactive&&!residue&&!putrid&&!ragdoll&&!posed&&!death.fall.rig&&!acidCorpse&&!contactAcid&&!oilRupture)?lensSpriteWeight(*thing,death.sprite):0.f;
            if(flareWeight>0.f&&prepareOpticalSpriteMask(image)&&image.lensAnchor.weight>0.f)m|=MODE_LENS_SOURCE;
            if (!putrid && collar && !self && !acidCorpse && !ragdoll)
                woundView(thing, players[displayplayer].mo, baseImage, flipped(seen), x, y, fittedFeet - sink, top, bottom, rx, ry, posed ? &pose : nullptr, (int)seen);
            // Wound holes (wounds.cpp): texels shot through, and their rims.
            std::vector<byte> holes;
            bool wounded = !protonHeld && !putrid && !reaction && !self && !acidCorpse && !ragdoll && woundMask(*thing, baseImage, flipped(seen), rx, ry, holes);
            const std::vector<byte> *cut = wounded ? &holes : nullptr;
            if(wounded)m&=~MODE_LENS_SOURCE;
            auto finish = [&](std::vector<Vertex> &batch, size_t from)
            {
                for (size_t n = from; n < batch.size(); ++n)
                {
                    batch[n].red = pulse[0];
                    batch[n].green = pulse[1];
                    batch[n].blue = pulse[2];
                    batch[n].statics = packedStatics;
                    batch[n].lampTint = tint;
                    if(protonHeld){const float flash=.25f+.35f*std::pow(.5f+.5f*std::sin(gameSeconds()*17.f),6.f)+protonCrush*.3f;batch[n].light=std::max(batch[n].light,.85f);batch[n].red+=flash;batch[n].green+=flash*.58f;batch[n].blue+=flash*.3f;}
                    if(ragdoll&&P_CombatCharred(thing)){batch[n].light*=.22f;batch[n].red=batch[n].green=batch[n].blue=0;batch[n].lampTint=(batch[n].lampTint&0xFF000000u)|0x00383838u;}
                    if(contactLava) {
                        const float charAmount=std::min(1.f,consumed*2.f);
                        batch[n].light*=1.f-.76f*charAmount;
                        batch[n].red*=1.f-charAmount;
                        batch[n].green*=1.f-charAmount;
                        batch[n].blue*=1.f-charAmount;
                    }
                    if (grounded)
                    {
                        batch[n].mode |= MODE_GROUNDED;
                        batch[n].sunU = grounding;
                        batch[n].sunV = batch[n].z - z + lift;
                    }
                    if (soft)
                        batch[n].sunU = std::clamp(image.width * 0.5f, 8.0f, 64.0f);
                }
            };
            if(collar&&fire.ember>0.f && &image==&treeImage&&camera.effects[2]==0) {
                if(const auto *embers=burningWoodEmbers(spriteKey)) {
                    for(const auto &ember:*embers) {
                        if(ember.x<0)break;
                        const float pixel=ember.x+.5f;
                        float across=left+(flipImage?image.width-pixel:pixel);
                        float down=(ember.y+.5f)*(top-bottom)/image.height;
                        if(roll!=0) {
                            const doom_decor::SpriteRoll rotation{pivot,pivotDown,std::sin(roll),std::cos(roll)};
                            rotation.apply(across,down);
                        }
                        const lab::Vec at={x+rx*across-camera.forward[0]*.60f,
                            y+ry*across-camera.forward[1]*.60f,top-down};
                        drawHellfireGlow(camera,at,1.35f,1.65f,0.f,
                                        {1.f,.43f,.10f},fire.ember*.72f,true,false);
                    }
                }
            }
            RagdollCard card;
            if (ragdoll)
            {
                // A ragdoll: its virtual camera's picture on an upright card (ragdoll.cpp), already mirrored.
                if (ragdollCard(*death.ragdoll, fraction, sink, camera.eye, nullptr, card, readyDecayStage, decayFamily))
                {
                    auto &batch = out[card.key];
                    size_t from = batch.size();
                    unsigned cm = m & ~MODE_FLIPPED;
                    float l = -card.half, r = card.half, t = card.top, b = card.top - card.size, s = (float)card.size;
                    if(reaction)t=b+(t-b)*(1.f-consumed);
                    quad(batch, {card.x + rx * l, card.y + ry * l, t, 0, 0, light, cm}, {card.x + rx * r, card.y + ry * r, t, s, 0, light, cm},
                         {card.x + rx * r, card.y + ry * r, b, s, s, light, cm}, {card.x + rx * l, card.y + ry * l, b, 0, s, light, cm});
                    finish(batch, from);
                    if (collar && !reaction&&camera.effects[2]==0)
                    {
                        const Image &shadow = images.at(card.key);
                        int shadowLump = -1 - card.key; // the shadow renderer resolves images by -1-lump
                        addEnemyShadow(*thing, shadow, shadowLump, false, card.x, card.y, z, camera, nullptr, false, &card);
                        const float centerZ=card.top-(card.v0+card.v1)*.5f;
                        const auto *sector=R_PointInSubsector((fixed_t)(card.x*FRACUNIT),(fixed_t)(card.y*FRACUNIT))->sector;
                        const auto sun=celestialSpriteShadow(card.x,card.y,z,sunVisibilityAt(card.x,card.y,centerZ,sector)*
                            sunCloudTransmissionAt(card.x,card.y,centerZ)*camera.sun[3]);
                        if(sun.strength>.025f)
                            addEnemyShadow(*thing,shadow,shadowLump,false,card.x,card.y,z,camera,&sun,false,&card,true);
                        for (const auto &nearLight : shadowLights.lights)
                            if (nearLight.strength > 0.025f)
                                addEnemyShadow(*thing, shadow, shadowLump, false, card.x, card.y, z, camera, &nearLight, false, &card);
                        if (beam && !(thing->flags & (MF_MISSILE | MF_NOBLOCKMAP | MF_SPECIAL)) && (thing->flags & (MF_SOLID | MF_SHOOTABLE)) && !(death.frame & FF_FULLBRIGHT))
                            casters.push_back({thing, &shadow, shadowLump, false, card.x, card.y, z, std::hypot(card.x - camera.eye[0], card.y - camera.eye[1]), card});
                    }
                    return;
                }
                // A first card can wait for admission. Draw the actor's current death frame
                // at its normal position until a generated card is available.
                const int fallbackFrame=thing->frame&FF_FRAMEMASK;
                if(thing->sprite>=0&&thing->sprite<numsprites&&fallbackFrame<sprites[thing->sprite].numframes) {
                    const auto &fallback=sprites[thing->sprite].spriteframes[fallbackFrame];
                    float fx,fy,fz;
                    interpolatedPosition(*thing,fraction,fx,fy,fz);
                    const float *eye=collar||!mirror?camera.eye:mirror->eye;
                    const unsigned facing=fallback.rotate?spriteRotation(fx-eye[0],fy-eye[1],thing->angle):0u;
                    const int fallbackLump=firstspritelump+fallback.lump[facing];
                    const Image &art=lumpImage(fallbackLump,false);
                    if(art.width<=0||art.height<=0)return;
                    const bool flip=fallback.flip[facing];
                    const float l=-float(art.left),r=l+art.width,b=fz+art.top-sink-art.height;
                    const float t=b+art.height*(1.f-consumed);
                    auto &batch=out[-1-fallbackLump];
                    const size_t from=batch.size();
                    const unsigned fm=(m&~MODE_FLIPPED)|((m&MODE_RELIT)&&flip?MODE_FLIPPED:0);
                    const float u=flip?float(art.width):0,v=flip?0:float(art.width);
                    quad(batch,{fx+rx*l,fy+ry*l,t,u,0,light,fm},{fx+rx*r,fy+ry*r,t,v,0,light,fm},
                         {fx+rx*r,fy+ry*r,b,v,float(art.height),light,fm},{fx+rx*l,fy+ry*l,b,u,float(art.height),light,fm});
                    finish(batch,from);
                    if(collar&&!reaction&&camera.effects[2]==0) {
                        addEnemyShadow(*thing,art,fallbackLump,flip,fx,fy,fz,camera);
                        if(sunShadow.strength>.025f)
                            addEnemyShadow(*thing,art,fallbackLump,flip,fx,fy,fz,camera,&sunShadow,false,nullptr,true);
                    }
                }
                return;
            }
            const auto accent=image.accentMaskKey?spriteAccent(lump):SpriteAccent::None;
            const bool vial=accent==SpriteAccent::Vial;
            std::vector<Vertex> *destination;
            if(vial&&collar) {
                const float dx=x-camera.eye[0],dy=y-camera.eye[1];
                translucentWorld.push_back({spriteKey,dx*dx+dy*dy,{}});
                destination=&translucentWorld.back().vertices;
            }
            else destination=&out[spriteKey];
            auto &vertices=*destination;
            size_t first = vertices.size();
            const BloodSourceScope woundTint(wounded?monsterBloodTint(thing):0);
            if (!putrid && death.fall.rig)
                fallQuads(vertices, {0, 0, 0, 0, 0, light, m}, death.fall, x, y, z - sink, rx, ry, flipped(seen), cut);
            else if (posed)
                bodyQuads(vertices, pose, {0, 0, 0, 0, 0, light, m}, x, y, fittedFeet - sink, rx, ry, left, right, image.top, image.height, u0, u1, cut);
            else if (wounded)
                woundedQuads(vertices, {0, 0, 0, 0, 0, light, m}, image, holes, x, y, top, rx, ry, flipped(seen), (top - bottom) / image.height);
            else
                quad(vertices, {x + rx * left, y + ry * left, top, u0, 0, light, m}, {x + rx * right, y + ry * right, top, u1, 0, light, m},
                     {x + rx * right, y + ry * right, bottom, u1, (float)image.height, light, m}, {x + rx * left, y + ry * left, bottom, u0, (float)image.height, light, m});
            // Reusable depth-tested silhouette aura, separate from optical emission.
            if(collar&&camera.equipmentVision[0]>1.5f&&thing->type==MT_SHADOWS&&thing->health>0&&
               !self&&!posed&&!wounded&&!ragdoll&&!death.fall.active&&roll==0.f&&spectralAuraCount<32&&
               image.width>0&&image.height>0) {
                ++spectralAuraCount;
                constexpr float pad=6.f;
                const float ux=pad*(right-left)/image.width,uz=pad*(top-bottom)/image.height;
                auto vertex=[&](float across,float height,float u,float v){
                    Vertex q{x+rx*across-camera.forward[0]*.12f,y+ry*across-camera.forward[1]*.12f,height,
                             u,v,.70f,MODE_SPECTRAL_AURA};
                    q.red=.95f;q.green=.075f;q.blue=.13f;q.sunU=float(image.width);q.sunV=float(image.height);return q;
                };
                const float ul=flipImage?image.width+pad:-pad,ur=flipImage?-pad:image.width+pad;
                quad(effectBatches[-1-spriteKey],vertex(left-ux,top+uz,ul,-pad),vertex(right+ux,top+uz,ur,-pad),
                     vertex(right+ux,bottom-uz,ur,image.height+pad),vertex(left-ux,bottom-uz,ul,image.height+pad));
            }
            if(roll!=0)
            {
                const doom_decor::SpriteRoll rotation{pivot,pivotDown,std::sin(roll),std::cos(roll)};
                for(size_t n=first;n<vertices.size();++n)
                {
                    Vertex &v=vertices[n];
                    const float across=(v.x-x)*rx+(v.y-y)*ry;
                    float rotated=across,down=top-v.z;
                    rotation.apply(rotated,down);
                    v.x+=rx*(rotated-across);
                    v.y+=ry*(rotated-across);
                    v.z=top-down;
                }
                if(collar&&casterIndex<casters.size())
                {
                    auto &caster=casters[casterIndex];
                    caster.z=top-image.top;
                    caster.roll=roll;caster.pivot=pivot;caster.pivotDown=pivotDown;
                }
            }
            if((m&MODE_LENS_SOURCE)&&!wounded&&vertices.size()>=first+6) {
                const float across=left+(right-left)*(flipImage?1.f-image.lensAnchor.u/image.width:image.lensAnchor.u/image.width);
                float a=across,d=(top-bottom)*image.lensAnchor.v/image.height;
                if(roll!=0.f){const doom_decor::SpriteRoll rotation{pivot,pivotDown,std::sin(roll),std::cos(roll)};rotation.apply(a,d);}
                recordLensSprite(*thing,death.sprite,{x+rx*a,y+ry*a,top-d},flareWeight);
            }
            if(art&&collar)
                queueDecorationCritter(*thing,*art,baseImage,x,y,top,rx,ry,roll,pivotDown,flipped(seen));
            if(collar&&settings.decorationAmbience&&camera.effects[2]==0&&
               thing->type==MT_MISC48&&death.sprite==SPR_ELEC&&frame==0&&
               image.width==38&&image.height==128&&image.pixels.size()==38u*128u*2u) {
                const uint32_t seed=hash32(uint32_t(thing->x)^hash32(uint32_t(thing->y)));
                const unsigned tick=unsigned(leveltime)+seed%72u;
                const unsigned age=tick%72u;
                if(age<5u) {
                    // Short runs of pale cable pixels on the stock ELECA0 patch.
                    static constexpr int cables[][3][2]={
                        {{14,27},{14,28},{14,29}},{{24,38},{23,39},{23,40}},
                        {{21,56},{21,57},{21,58}},{{15,83},{14,84},{15,85}}
                    };
                    const auto &cable=cables[hash32(seed^tick/72u)%4u];
                    for(const auto &point:cable) {
                        const auto texel=2u*(38u*point[1]+point[0]);
                        if(!image.pixels[texel+1]||image.pixels[texel]<80||image.pixels[texel]>92)continue;
                        const float pixel=point[0]+.5f;
                        const float across=left+(flipImage?image.width-pixel:pixel);
                        const float height=top-(point[1]+.5f)*(top-bottom)/image.height;
                        drawHellfireGlow(camera,{x+rx*across-camera.forward[0]*.45f,
                            y+ry*across-camera.forward[1]*.45f,height-camera.forward[2]*.45f},
                            .65f,.8f,0.f,{.53f,.79f,1.f},.80f*(1.f-(age+fraction)/5.f),true,false);
                    }
                }
            }
            if (!putrid && demonImmersionEnabled && collar && !self && !reaction &&
                !death.fall.active && !death.fall.rig && !posed && !wounded && roll == 0.f)
                drawDemonImmersion(*thing, lump, sourceImage, image, &sectors[i], camera, fraction,
                                   x, y, left, right, top, bottom, rx, ry, flipImage);
            finish(vertices, first);
            if(collar&&accent!=SpriteAccent::None&&!reactive&&!charred&&camera.effects[2]==0) {
                auto gleam=spriteAccentLight(accent,fraction);
                if(vial) {
                    const float centerZ=(top+bottom)*.5f;
                    float close=0.f;
                    for(unsigned n=0;n<flashes.count;++n) {
                        const auto &f=flashes.lights[n];
                        if(fogOnly[n]||lightSources[n]==thing)continue;
                        const float distance=std::hypot(x-f.position[0],y-f.position[1],centerZ-f.position[2]);
                        if(distance<64.f)close=std::max(close,flashAt(x,y,centerZ,f)*(1.f-distance/64.f));
                    }
                    for(const auto &f:shadowLights.lights) {
                        const float distance=std::hypot(x-f.x,y-f.y,centerZ-f.z);
                        if(distance<64.f)close=std::max(close,f.strength*(1.f-distance/64.f));
                    }
                    gleam.strength=.45f*std::min(close,1.f);
                }
                if(gleam.strength>.015f&&(vial||settings.emissive)) {
                    auto &overlay=effectAddBatches[-1-image.accentMaskKey];
                    for(size_t n=first;n<vertices.size();++n) {
                        Vertex v=vertices[n];
                        v.x-=camera.forward[0]*.12f;
                        v.y-=camera.forward[1]*.12f;
                        v.z-=camera.forward[2]*.12f;
                        v.mode=0;v.light=gleam.strength;
                        v.red=gleam.color[0];v.green=gleam.color[1];v.blue=gleam.color[2];
                        overlay.push_back(v);
                    }
                }
            }
            if(collar&&thermalBody&&!self&&!ragdoll&&!reaction&&!acidCorpse&&!putrid&&!(thing->flags&MF_SHADOW))
                drawHellfireBodyMelt(thing,camera,image,spriteKey,flipImage,rx,ry,vertices,first);
        };
        if (!self)
            emit(batches, rotation, camera.right[0], camera.right[1], true);
        if (mirror)
            emit(mirrorBatches, rotationFrom(mirror->eye), mirror->right[0], mirror->right[1], false);
    }

    // Many WAD frames hang a few pixels lower than their foot line (top
    // offset past the image height). The software renderer drew those rows
    // over the floor; the depth buffer hides them, so things on solid ground
    // stand on it instead: lifted by that overhang, at most 16 (larger ones
    // are drawn that way on purpose). Liquids keep their sinking above.

    static float floorOverhang(const mobj_t *thing, int i, const Image &image)
    {
        if (thing->z > thing->floorz || (thing->flags & (MF_MISSILE | MF_SPAWNCEILING | MF_NOGRAVITY)) || image.top >= image.height)
            return 0;
        if ((size_t)i < sectorMist.size() && sectorMist[i].liquid)
            return 0;
        return std::min(16.0f, (float)(image.height - image.top));
    }

    float decorationSpriteTop(const mobj_t &thing,const Image &image)
    {
        const int i=int(thing.subsector->sector-sectors);
        const float sink=sinkInLiquid(&thing,i,image,0,0,Uniforms{},false);
        return units(thing.z)+image.top+(sink==0?floorOverhang(&thing,i,image):-sink);
    }

    // The player's own shadow: the player sprite as seen from the strongest
    // light above (not the flashlight or the player's own shots), or from
    // the sun where the player stands in it.
    static void playerShadow(const Uniforms &camera, float fraction)
    {
        mobj_t *self = players[displayplayer].mo;
        if (!(settings.playerShadow && camera.effects[2] == 0 && self && self->sprite >= 0 && self->sprite < numsprites))
            return;
        float x, y, z;
        interpolatedPosition(*self, fraction, x, y, z);
        ShadowLights lights;
        for (unsigned n = 0; n < flashes.count; ++n)
        {
            const Flash &f = flashes.lights[n];
            if (fogOnly[n] || lightSources[n] == self || lightKinds[n] == I_RENDER3D_LIGHT_FLASHLIGHT || f.position[2] <= z + 8)
                continue;
            float amount = flashAt(x, y, z + 28, f);
            lights.add({f.position[0], f.position[1], f.position[2], amount});
        }
        if (bakeOnlyActive || gridLightActive())
        {
            StaticSample statics;
            bakedLightAt(x, y, z + 28, self->subsector->sector, &statics);
            staticShadows(statics, z, lights);
        }
        bool found = std::any_of(lights.lights.begin(), lights.lights.end(), [](const auto &light)
                                 { return light.strength > 0.025f; });
        if (!found && settings.sun && sunLevel > 0 && liveCelestialTransmission()>0 && !contactCells.empty())
        {
            int cx = std::clamp((int)std::floor((x - mapOrigin[0]) / mapCell), 0, mapWidth - 1), cy = std::clamp((int)std::floor((y - mapOrigin[1]) / mapCell), 0, mapHeight - 1);
            float visible = contactCells[4 * ((size_t)cy * mapWidth + cx) + 2] / 255.0f;
            if (visible > 0.5f)
                lights.add({x+sunDirection[0]*1000, y+sunDirection[1]*1000, z+sunDirection[2]*1000,
                    0.6f*visible*celestialProfile(activeCelestial,settings.eclipsePresentation,settings.eclipseWorldIntensity).energy*celestialDaylightScale*liveCelestialTransmission()*sunCloudTransmissionAt(x,y,z)});
        }
        int frame = self->frame & FF_FRAMEMASK;
        if (frame < sprites[self->sprite].numframes)
            for (const auto &light : lights.lights)
                if (light.strength > 0.025f)
                {
                    const auto &sf = sprites[self->sprite].spriteframes[frame];
                    unsigned rotation = sf.rotate ? spriteRotation(light.x - x, light.y - y, self->angle) : 0;
                    int lump = firstspritelump + sf.lump[rotation];
                    addEnemyShadow(*self, lumpImage(lump, false), lump, sf.flip[rotation], x, y, z, camera, &light, true);
                }
    }
    // M3: only ordinary, pristine, rotating living stock monster types are
    // considered. Reuse the existing artwork+shadow envelope and all its
    // eligibility checks. Never use collision radius as an artwork bound.
    static bool regionalActorEligible(const ActorPresentation &item,float fraction)
    {
        auto *thing=item.thing;
        int moduleFrame=0;if(P_AbyssalModuleFrame(thing,&moduleFrame))return false;
        const int component=regionTopology.component(item.sector);
        if(component<0||component==regionComponent)return false;
        if(!thing->info||!(thing->info->flags&MF_COUNTKILL)||thing->health!=thing->info->spawnhealth||
           (thing->flags&(MF_SPECIAL|MF_NOBLOCKMAP|MF_SPAWNCEILING))||
           (P_CombatCharred(thing)||P_HellfireCharred(thing)||hellfireBodyMeltActive(thing))||P_HazardAcidCorpse(thing)||P_HazardLavaCorpse(thing)||visibleEyeInjuryActive(thing))return false;
        switch(thing->type){
        case MT_POSSESSED:case MT_SHOTGUY:case MT_CHAINGUY:case MT_TROOP:
        case MT_SERGEANT:case MT_SHADOWS:case MT_BRUISER:case MT_KNIGHT:
        case MT_HEAD:case MT_CYBORG:case MT_SPIDER:case MT_BABY:
        case MT_UNDEAD:case MT_PAIN:case MT_FATSO:break;
        default:return false; // Includes Arch-vile: retain its overlay path.
        }
        const auto &sf=sprites[thing->sprite].spriteframes[thing->frame&FF_FRAMEMASK];
        if(!sf.rotate)return false; // No decorative/nonrotating artwork path.
        WoundSpot spot;
        if(woundSpots(thing,&spot,1,true))return false;
        DeathView death={thing->sprite,thing->frame,thing->angle,false,1,0,{}};
        if(deathView(*thing,fraction,death)||death.fall.active||death.ragdoll)return false;
        return true;
    }
    // M3.1c: narrow non-monster allowlist. Keep all unknown, biological,
    // model, liquid, and special presentation paths. Only XY is used by
    // outsideRegion; the radial artwork envelope covers every billboard yaw.
    enum class RegionalProp { None, Pickup, Decoration };
    static RegionalProp regionalPropKind(const ActorPresentation &item)
    {
        const auto *thing=item.thing;
        if(settings.ps2Style||!thing||!thing->info||!thing->subsector||thing->player||thing->health<=0||
           thing->health!=thing->info->spawnhealth||thing->info->doomednum<=0||
           ((thing->flags|thing->info->flags)&(MF_COUNTKILL|MF_CORPSE|MF_MISSILE|MF_SHOOTABLE|MF_SPAWNCEILING|MF_NOBLOCKMAP|MF_NOGRAVITY|MF_FLOAT|MF_SHADOW))||
           Game_ThingRole(thing->type)==GAME_THING_UNCOUNTED_MONSTER)return RegionalProp::None;
        // A stock pickup sprite family, not a monster or a special projectile
        // temporarily using a pickup frame. Emissive pickups stay on the old path.
        const int spawn=thing->info->spawnstate;
        if(spawn<=0||spawn>=NUMSTATES||states[spawn].sprite!=thing->sprite)return RegionalProp::None;
        if((thing->flags&MF_SPECIAL)&&(thing->info->flags&MF_SPECIAL)){
            if(!glowingPickup(thing->sprite)&&thing->sprite>=SPR_BON1&&thing->sprite<=SPR_SGN2)
                return RegionalProp::Pickup;
            return RegionalProp::None;
        }
        if((thing->flags|thing->info->flags)&MF_SPECIAL)return RegionalProp::None;
        // Only non-biological stock columns, stalagmite and tech pillar.
        // Lamps/torches and other effect emitters await dedicated verification.
        switch(thing->type){
        case MT_MISC32:case MT_MISC33:case MT_MISC34:case MT_MISC35:case MT_MISC36:
        case MT_MISC47:case MT_MISC48:break;
        default:return RegionalProp::None;
        }
        switch(thing->sprite){
        case SPR_COL1:case SPR_COL2:case SPR_COL3:case SPR_COL4:case SPR_COL6:
        case SPR_SMIT:case SPR_ELEC:return RegionalProp::Decoration;
        default:return RegionalProp::None;
        }
    }
    static bool regionalPropCandidate(const ActorPresentation &item,const Uniforms &camera,float fraction,
                                      const doom_region_visibility::Bounds &envelope)
    {
        auto *thing=item.thing;
        const int component=regionTopology.component(item.sector);
        if(component<0||component==regionComponent||item.sector<0||size_t(item.sector)>=sectorMist.size()||
           sectorMist[item.sector].liquid||!std::isfinite(item.x)||!std::isfinite(item.y)||!std::isfinite(item.z)||
           !std::isfinite(camera.eye[0])||!std::isfinite(camera.eye[1])||
           std::hypot(item.x-camera.eye[0],item.y-camera.eye[1])<1026.f)return false;
        const auto &sf=sprites[thing->sprite].spriteframes[thing->frame&FF_FRAMEMASK];
        if(sf.rotate)return false;
        const auto *art=filterDimensions(firstspritelump+sf.lump[0]);
        if(!art)return false;
        using namespace doom_sprite_frustum;
        // Bound the whole billboard even with a modified left offset. Add
        // the existing conservative shadow reach; vertical foot fit cannot
        // change the XY extent. Never infer artwork size from collision radius.
        const double extent=std::max(std::abs(double(art->left)),std::abs(double(art->width)-art->left));
        const double rightScale=std::max({1.,std::abs(double(camera.right[0])),std::abs(double(camera.right[1]))});
        if(!std::isfinite(camera.right[0])||!std::isfinite(camera.right[1]))return false;
        const double reach=std::max(extent*rightScale, double(shadowReach()));
        const Bounds bounds{{item.x-reach,item.y-reach,item.z},{item.x+reach,item.y+reach,item.z}};
        if(!doom_actor_visibility::outsideRegion(bounds,envelope))return false;
        if(voxelMonster(*thing)||corpseReaction(thing)||(P_CombatCharred(thing)||P_HellfireCharred(thing)||hellfireBodyMeltActive(thing))||P_HazardAcidCorpse(thing)||
           P_HazardLavaCorpse(thing)||infernoTreeCharred(thing)||woundViewRequired(thing)||corpseDecayStage(thing))return false;
        BodyPose pose{}; WoundSpot spot;
        DeathView death={thing->sprite,thing->frame,thing->angle,false,1,0,{}};
        if(bodyPose(*thing,fraction,pose)||deathView(*thing,fraction,death)||death.fall.active||death.ragdoll||
           woundSpots(thing,&spot,1,true))return false;
        float u=0,v=0;
        if(acidCoatingPosition(thing,camera.eye[0],camera.eye[1],u,v))return false;
        return true;
    }
    static bool actorRegionEnvelope(doom_region_visibility::Bounds &bounds)
    {
        using namespace doom_region_visibility;
        bounds=regionSelection.envelope;
        if(!valid(bounds))return false;
        // Include the actual retained overlapping polygons and wall bounds,
        // not just the original connected component's envelope.
        for(int i:regionSelection.leaves){
            if(i<0||i>=numsubsectors)return false;
            if(floors[i].size()<3)continue;
            if(!valid(floorBounds[i]))return false;
            include(bounds,floorBounds[i]);
        }
        if(regionSelection.walls.size()!=size_t(numlines))return false;
        for(int i=0;i<numlines;++i)if(regionSelection.walls[i]){
            if(!valid(wallBounds[i]))return false;
            include(bounds,wallBounds[i]);
        }
        return valid(bounds);
    }
    void geometry(const Uniforms &camera, float fraction, performance::Frame *trace)
    {
        MP_AUTO(MP_GEOMETRY);
        spectralAuraCount=0;
        const bool visibilityTrace=M_CheckParm((char*)"-profileworldvisibility")!=0;
        // Default-on policy for the ordered hierarchy and measured M2/M3/M3.1 optimizations.
        // Positive legacy flags remain accepted; explicit opt-outs win.
        // These are requests only: all existing per-frame eligibility guards remain.
        static const bool smartOff=M_CheckParm((char*)"-nosmartoptimizations")!=0;
        static const bool smartEnabled=!smartOff&&M_CheckParm((char*)"-nosmartvisibility")==0;
        static const bool regionEnabled=M_CheckParm((char*)"-nosmartregions")==0;
        static const bool smartActors=M_CheckParm((char*)"-nosmartactors")==0;
        static const bool smartActorJobs=M_CheckParm((char*)"-nosmartactorjobs")==0;
        static const bool smartActorPrep=M_CheckParm((char*)"-nosmartactorprep")==0;
        // Runtime-tested regional liquid/prop eligibility is default-on; explicit opt-outs win.
        static const bool smartLiquidActors=smartActors&&M_CheckParm((char*)"-nosmartliquidactors")==0;
        static const bool smartProps=smartActors&&M_CheckParm((char*)"-nosmartprops")==0;
        static bool smartPolicyReported=false;
        if(!smartPolicyReported){
            smartPolicyReported=true;
            fprintf(stderr,"[SMART OPTIMIZATIONS] requested regions=%d actor_jobs=%d actors=%d actor_prep=%d hierarchy=%d master_off=%d liquid_actors=%d props=%d; runtime eligibility guards retained\n",
                regionEnabled?1:0,smartActorJobs?1:0,smartActors?1:0,smartActorPrep?1:0,smartEnabled?1:0,smartOff?1:0,smartLiquidActors?1:0,smartProps?1:0);
        }
        const bool smartProfile=M_CheckParm((char*)"-profilesmartvisibility")!=0;
        const bool smartVerify=M_CheckParm((char*)"-verifysmartvisibility")!=0;
        uint64_t visibilityStart=(visibilityTrace||profile.enabled)?SDL_GetTicksNS():0;
        processedLeaves=rejectedLeaves=processedLines=rejectedLines=0;
        prepareVoxelModels();
        static const bool solidDrawTrace=M_CheckParm((char*)"-profilesoliddraw")!=0;
        const bool spike = M_CheckParm((char *)"-profilespikes") != 0;
        const bool lightingTrace=M_CheckParm((char*)"-profilelighting")!=0;
        const bool detailed = spike || lightingTrace || M_CheckParm((char *)"-profilegeometry") != 0;
        uint64_t mark = detailed ? SDL_GetTicksNS() : 0;
        static std::array<double, 10> totals{};
        static int frames = 0;
        std::array<double, 10> current{};
        auto timing = [&](int n)
        {if(detailed){auto now=SDL_GetTicksNS();current[n]=(now-mark)/1e6;totals[n]+=current[n];mark=now;} };

        // The hardware renderer bypasses R_StoreWallRange, which normally records
        // automap discovery. Reuse our front-to-back occlusion traversal once a tic.
        static int mappedTic = -1;
        static unsigned mappedLevel = ~0u;
        if (mappedTic != gametic || mappedLevel != r_levelserial)
        {
            mappedTic = gametic;
            mappedLevel = r_levelserial;
            std::vector<char> unused;
            visibleLeaves(camera, unused, unused, true);
        }
        retainSolidAssembly();
        beginMonsterProjectileFrame();
        vertexSections.clear();
        voxelDraws.clear();
        voxelMirrorDraws.clear();
        for (auto &batch : batches)
            batch.second.clear();
        for (auto &batch : shadowBatches)
            batch.second.clear();
        for (auto &batch : mirrorBatches)
            batch.second.clear();
        surfaceLights.clear();
        std::copy(camera.eye, camera.eye + 3, surfaceEye);
        collectFlashes(fraction, camera);
        timing(0);
        collectFlatLights();
        timing(1);
        findReflection(camera);
        skyVertices.clear();
        transferredSkies.clear();
        translucentWorld.clear();
        const auto &skyTop = skyTops(fraction,camera.effects[2]==0);
        const bool captures=planGlassCaptures(camera);
        // Secondary cameras, baking and displaced/damaged surfaces keep the
        // complete original batches. Bounds describe only ordinary map faces.
        const auto *world=SV_MapWorld();
        using namespace performance;
        unsigned disable=0;
        auto allows=[&](bool blocked,CullReason reason) {
            if(blocked)disable|=reason;
            // The normal renderer retains its short-circuit evaluation.
            return trace||smartProfile||!blocked;
        };
        cullWorld=allows(M_CheckParm((char*)"-noworldculling")!=0,CullForcedOff)&&
            allows(reflectionActive,CullLiquid)&&allows(glassMirrorActive,CullGlassSetting)&&
            allows(captures,CullGlassCapture)&&allows(bakesPending(),CullBakes)&&
            allows(loadingOnThisThread(),CullLoading)&&allows(P_GlobalDigEnabled(),CullDigging)&&
            allows(digMeshEnabled(),CullDigMesh)&&allows(world&&world->cutCount(),CullCuts)&&
            allows(floorBounds.size()!=(size_t)numsubsectors,CullFloors)&&
            allows(wallBounds.size()!=(size_t)numlines,CullWalls)&&!disable;
        worldFrustum=doom_world_frustum::Frustum({{camera.eye[0],camera.eye[1],camera.eye[2]},
            {camera.right[0],camera.right[1],camera.right[2]},{camera.up[0],camera.up[1],camera.up[2]},
            {camera.forward[0],camera.forward[1],camera.forward[2]},camera.projection[0],camera.projection[1],camera.projection[2]});
        timing(2);
        const bool solid=buildSolidScene(fraction);
        if(trace) {
            auto &v=trace->visibility;
            v.reasons=disable;v.xy=worldFrustum.xyPlaneCount();v.spatial=worldFrustum.spatialPlaneCount();
            v.valid=worldFrustum.valid();v.enabled=cullWorld&&!solid;v.solid=solid;
            v.shared=reflectionActive||captures||glassMirrorActive;
        }
        traceVisibility=trace?&trace->visibility:nullptr;
        // M1: exact ordered XY broad-phase acceleration. The legacy angular
        // BSP mask is diagnostic only: not a proof for displaced/3D surfaces.
        const std::vector<int> *selected=nullptr;
        doom_world_frustum::OrderedBoundsTree::Stats smartStats{};
        double smartBuildMs=0,smartSelectMs=0,bspMs=0;
        bool smartMismatch=false;
        int bspVisible=-1,bspFrustumOverlap=-1,bspLines=-1,bspSectors=-1;
        BspVisibilityStats bspStats{};
        if(!solid&&cullWorld&&worldFrustum.valid()&&(smartEnabled||smartVerify)) {
            if(!smartFloorTree.ready(numsubsectors)) {
                const auto start=SDL_GetTicksNS();
                smartFloorTree.build(floorBounds);
                smartBuildMs=(SDL_GetTicksNS()-start)/1e6;
            }
            const auto start=SDL_GetTicksNS();
            smartStats=smartFloorTree.select(floorBounds,worldFrustum,smartFloorCandidates);
            smartSelectMs=(SDL_GetTicksNS()-start)/1e6;
            if(smartVerify) {
                size_t at=0;
                for(int i=0;i<numsubsectors;++i)if(!worldFrustum.outside(floorBounds[i])) {
                    if(at>=smartFloorCandidates.size()||smartFloorCandidates[at]!=i) {smartMismatch=true;break;}
                    ++at;
                }
                if(at!=smartFloorCandidates.size())smartMismatch=true;
                if(smartMismatch)fprintf(stderr,"[SMART VISIBILITY] VERIFY_MISMATCH tic=%d; using original floor path\n",gametic);
            }
            if(smartEnabled&&!smartMismatch)selected=&smartFloorCandidates;
        }
        // Once per game tic (or new level): read-only estimate using exactly the
        // existing reflection/automap traversal. Never uses this mask to draw.
        static int lastSmartTic=-1;static unsigned lastSmartLevel=~0u,lastSmartReasons=~0u;
        static int lastSmartMode=-1;
        const int smartMode=(solid?1:0)|(cullWorld?2:0)|(selected?4:0)|(worldFrustum.valid()?8:0);
        const bool smartSample=smartProfile&&(lastSmartTic!=gametic||lastSmartLevel!=r_levelserial||
            lastSmartReasons!=disable||lastSmartMode!=smartMode);
        if(smartSample) {
            lastSmartTic=gametic;lastSmartLevel=r_levelserial;
            lastSmartReasons=disable;lastSmartMode=smartMode;
            if(!solid&&cullWorld&&worldFrustum.valid()&&floors.size()==size_t(numsubsectors)) {
                const auto start=SDL_GetTicksNS();
                static std::vector<char> candidate,visible,lineMask,sectorMask;
                candidate.assign(numsubsectors,1);visible.assign(numsubsectors,0);
                lineMask.assign(numlines,0);sectorMask.assign(numsectors,0);
                visibleLeaves(camera,candidate,visible,false,&bspStats);
                bspVisible=bspFrustumOverlap=bspLines=bspSectors=0;
                for(int i=0;i<numsubsectors;++i)if(visible[i]) {
                    ++bspVisible;
                    if(worldFrustum.outside(floorBounds[i]))continue;
                    ++bspFrustumOverlap;
                    const auto &sub=subsectors[i];
                    if(sub.sector) {
                        const int sector=int(sub.sector-sectors);
                        if(sector>=0&&sector<numsectors&&!sectorMask[sector]) {sectorMask[sector]=1;++bspSectors;}
                    }
                    for(int j=0;j<sub.numlines;++j) {
                        const auto *line=segs[sub.firstline+j].linedef;
                        if(!line)continue;
                        const int index=int(line-lines);
                        if(index>=0&&index<numlines&&!lineMask[index]) {lineMask[index]=1;++bspLines;}
                    }
                }
                bspMs=(SDL_GetTicksNS()-start)/1e6;
            }
        }
        // M2 is independent of M1; both can be enabled together. Do not
        // reinterpret M1 verification as validating actual occlusion.
        const bool m1Applied=selected!=nullptr;
        const bool regionProfile=M_CheckParm((char*)"-profilesmartregions")!=0;
        const std::vector<char> *regionWalls=nullptr;
        const char *regionReason="disabled";
        double regionMs=0;
        int originalXY=-1;
        if(regionEnabled||regionProfile){
            auto start=SDL_GetTicksNS();
            regionReason=solid?"solid":!cullWorld?"world_fallback":!worldFrustum.valid()?"projection":
                director_view_active?"director":selectRegion(camera,skyTop);
            regionMs=(SDL_GetTicksNS()-start)/1e6;
            if(regionEnabled&&std::strcmp(regionReason,"ready")==0){
                if(smartSample){originalXY=0;for(int i=0;i<numsubsectors;++i)originalXY+=!worldFrustum.outside(floorBounds[i]);}
                selected=&regionFlatCandidates;regionWalls=&regionSelection.walls;
            }
        }
        const auto smartFlatStart=smartSample?SDL_GetTicksNS():0;
        if (!solid)
        {
            const bool traceDamage=solidDrawTrace&&world&&world->cutCount();
            uint64_t drawStart=traceDamage?SDL_GetTicksNS():0;
            flatGeometry(skyTop,selected);
            if(smartSample)fprintf(stderr,
                "[SMART VISIBILITY] tic=%d leveltic=%d requested=%d applied=%d verify=%s cull=%d reasons=0x%x solid=%d "
                "leaves_total=%d xy_survivors=%u node_tests=%u leaf_tests=%u bulk_rejected=%u build_ms=%.3f select_ms=%.3f flat_ms=%.3f "
                "bsp_nodes=%u bsp_visited=%u bsp_visible=%d bsp_xy_overlap=%d bsp_lines_touched=%d bsp_sectors=%d bsp_ms=%.3f (BSP diagnostic only)\n",
                gametic,leveltime,smartEnabled?1:0,(m1Applied&&!regionWalls)?1:0,smartVerify?(smartMismatch?"FAIL":(cullWorld&&worldFrustum.valid()?"PASS":"SKIP")):"OFF",
                cullWorld?1:0,disable,solid?1:0,numsubsectors,originalXY>=0?unsigned(originalXY):processedLeaves-rejectedLeaves,
                smartStats.nodeTests,smartStats.leafTests,smartStats.bulkRejected,smartBuildMs,smartSelectMs,(SDL_GetTicksNS()-smartFlatStart)/1e6,
                bspStats.nodes,bspStats.leaves,bspVisible,bspFrustumOverlap,bspLines,bspSectors,bspMs);
            uint64_t flatEnd=traceDamage?SDL_GetTicksNS():0;
            timing(3);
            wallGeometry(camera, skyTop, captures, regionWalls);
            if(regionProfile){
                static int lastTic=-1;static unsigned lastLevel=~0u;
                static std::string lastReason;static int lastComponent=-2;
                if(lastTic!=gametic||lastLevel!=r_levelserial||lastReason!=regionReason||lastComponent!=regionComponent){
                    lastTic=gametic;lastLevel=r_levelserial;lastReason=regionReason;lastComponent=regionComponent;
                    bool ready=std::strcmp(regionReason,"ready")==0;
                    fprintf(stderr,"[SMART REGIONS] tic=%d leveltic=%d requested=%d applied=%d reason=%s world_reasons=0x%x component=%d sectors=%d component_leaves=%d component_lines=%d boundary=%zu retained_leaves=%zu retained_lines=%d selected_flats=%zu select_ms=%.3f\n",
                        gametic,leveltime,regionEnabled?1:0,regionWalls?1:0,regionReason,disable,ready?regionComponent:-1,
                        ready?regionSelection.sectors:-1,ready?regionSelection.componentLeaves:-1,ready?regionSelection.componentLines:-1,
                        ready?regionSelection.boundary.size():size_t(0),ready?regionSelection.leaves.size():size_t(0),
                        ready?regionSelection.retainedLines:-1,ready?regionFlatCandidates.size():size_t(0),regionMs);
                }
            }
            uint64_t wallEnd=traceDamage?SDL_GetTicksNS():0;
            buildDigMesh();
            uint64_t digEnd=traceDamage?SDL_GetTicksNS():0;
            buildSolidMapMesh();
            if(traceDamage){
                const auto end=SDL_GetTicksNS();
                static int lastTic=-1;static unsigned lastLevel=~0u;
                // One diagnostic line per slow game tic, or periodic sample.
                if(lastLevel!=r_levelserial||gametic<lastTic||
                   (gametic!=lastTic&&(end-drawStart>=8000000||gametic-lastTic>=TICRATE))){
                    lastTic=gametic;lastLevel=r_levelserial;
                    fprintf(stderr,"SOLID draw tic %d leveltic %d cuts %zu revision %u flats_ms %.3f walls_sort_ms %.3f dig_ms %.3f solid_ms %.3f\n",
                        gametic,leveltime,world->cutCount(),world->revision(),(flatEnd-drawStart)/1e6,(wallEnd-flatEnd)/1e6,(digEnd-wallEnd)/1e6,(end-digEnd)/1e6);
                }
            }
        }
        if(smartSample&&solid)fprintf(stderr,"[SMART VISIBILITY] tic=%d leveltic=%d requested=%d applied=0 verify=SKIP cull=%d reasons=0x%x solid=1 BSP diagnostic unavailable\n",
            gametic,leveltime,smartEnabled?1:0,cullWorld?1:0,disable);
        if(regionProfile&&solid)fprintf(stderr,"[SMART REGIONS] tic=%d leveltic=%d requested=%d applied=0 reason=solid world_reasons=0x%x\n",gametic,leveltime,regionEnabled?1:0,disable);
        traceVisibility=nullptr;
        timing(4);
        if(visibilityTrace||profile.enabled||trace) {
            size_t triangles=skyVertices.size()/3;
            for(const auto &b:batches)triangles+=b.second.size()/3;
            for(const auto &b:transferredSkies)triangles+=b.second.size()/3;
            for(const auto &b:translucentWorld)triangles+=b.vertices.size()/3;
            if(visibilityTrace||profile.enabled) {
                profile.frame.worldSubsectors=processedLeaves;profile.frame.worldRejectedSubsectors=rejectedLeaves;
                profile.frame.worldLines=processedLines;profile.frame.worldRejectedLines=rejectedLines;
                profile.frame.worldTriangles=(int)triangles;
                profile.frame.worldGeometryMs=(SDL_GetTicksNS()-visibilityStart)/1e6;
            }
            if(trace) {
                trace->visibility.sky=int(skyVertices.size()/3);
                for(const auto &b:transferredSkies)trace->visibility.sky+=int(b.second.size()/3);
                trace->triangles=int(triangles);
                trace->subsectors=int(processedLeaves);trace->rejectedSubsectors=int(rejectedLeaves);
                trace->lines=int(processedLines);trace->rejectedLines=int(rejectedLines);
            }
            if(visibilityTrace)fprintf(stderr,"World visibility tic %d: enabled %d subsectors %u rejected %u lines %u rejected %u triangles %zu geometry %.3f ms\n",
                gametic,cullWorld,processedLeaves,rejectedLeaves,processedLines,rejectedLines,triangles,profile.frame.worldGeometryMs);
        }
        collectSurfaceLights();
        collectStormLights(camera);
        timing(5);
        buildImpacts(camera);
        resetDemonImmersionFrame(camera);
        buildGlass(camera);
        timing(6);
        static std::vector<Caster> casters;
        casters.clear();
        const Flash *beam = settings.flashlightShadows && flashlightOn && camera.effects[2] == 0 && flashes.count && doom_flash_handheld(&flashes.lights[0]) ? &flashes.lights[0] : nullptr;
        uint64_t spritesStart = profileStart();
        // The glass mirror's sprites: every thing on the eye's side of its plane.
        MirrorView mirror;
        if (glassMirrorActive && camera.effects[2] == 0)
        {
            const float *n = glassMirrorPlane;
            float side = n[0] * camera.eye[0] + n[1] * camera.eye[1] - n[3], along = n[0] * camera.right[0] + n[1] * camera.right[1];
            mirror = {{camera.eye[0] - 2 * side * n[0], camera.eye[1] - 2 * side * n[1]}, {2 * along * n[0] - camera.right[0], 2 * along * n[1] - camera.right[1]}};
        }
        bool mirrored = glassMirrorActive && camera.effects[2] == 0;
        static std::vector<ThingLighting> lightingJobs;
        lightingJobs.clear();
        static const bool actorDetail=M_CheckParm((char*)"-profilesmartactordetail")!=0;
        static const bool verifyActorPrep=M_CheckParm((char*)"-verifysmartactorprep")!=0;
        static const bool actorProfile=M_CheckParm((char*)"-profilesmartactors")!=0||actorDetail;
        const uint64_t actorStart=actorProfile?SDL_GetTicksNS():0;
        uint64_t actorCollectEnd=0,actorFilterEnd=0,actorLightEnd=0,actorDrawEnd=0;
        size_t actorSeen=0,frustumRejected=0,regionDisjoint=0,regionCandidates=0,regionRejected=0,lightingDispatched=0;
        const bool secondary=mirrored||reflectionActive||beam||director_view_active||camera.effects[2]!=0;
        doom_region_visibility::Bounds actorEnvelope{};
        const char *actorReason=!settings.spriteFiltering?"sprite_filter_off":secondary?"secondary_view":
            !regionWalls?"region_not_applied":(smartActors||actorProfile)?"ready":"disabled";
        bool actorRegionReady=std::strcmp(actorReason,"ready")==0;
        size_t pickupSeen=0,decorSeen=0,pickupCandidates=0,decorCandidates=0,pickupRejected=0,decorRejected=0;
        size_t liquidSeen=0,liquidDisjoint=0,liquidCandidates=0,liquidRejected=0,liquidCoated=0;
        if(actorRegionReady&&!actorRegionEnvelope(actorEnvelope)){actorRegionReady=false;actorReason="region_bounds";}

        // Preserve the original full-record path as the control. The compact
        // path retains every actor's presentation metadata and iteration order,
        // but does not allocate lighting results for already rejected actors.
        static std::vector<ActorPresentation> presentationJobs;
        auto processActors=[&](auto &records){
            using Record=typename std::decay_t<decltype(records)>::value_type;
            constexpr bool sparse=std::is_same_v<Record,ActorPresentation>;
            records.clear();
            size_t woundNoops=0,maintenanceCalls=0,activeDraws=0;
            uint64_t maintenanceNs=0,activeDrawNs=0;
            const bool vileFx = vileEffectsEnabled() && camera.effects[2] == 0;
            bool hasVileActors = false;
            mobj_t *liveViewer = nullptr;
            for (int i = 0; i < numsectors; ++i)
                for (mobj_t *thing = sectors[i].thinglist; thing; thing = thing->snext)
                {
                    if(actorProfile)++actorSeen;
                    if (vileFx && thing == players[displayplayer].mo)
                        liveViewer = thing;
                    bool inFront = mirrored && glassMirrorPlane[0] * units(thing->x) + glassMirrorPlane[1] * units(thing->y) > glassMirrorPlane[3];
                    if ((thing == players[displayplayer].mo && !inFront && !director_view_active) || thing->sprite < 0 || thing->sprite >= numsprites ||
                        (thing->frame & FF_FRAMEMASK) >= sprites[thing->sprite].numframes)
                        continue;
                    Record item{};
                    item.thing = thing;
                    item.sector = i;
                    item.mirrored = inFront;
                    interpolatedPosition(*thing, fraction, item.x, item.y, item.z);
                    records.push_back(item);
                    if (vileFx && (thing->type == MT_FIRE || thing->type == MT_VILE))
                        hasVileActors = true;
                }
            if(actorProfile)actorCollectEnd=SDL_GetTicksNS();
            filterStats = {};
            filterStats.examined = records.size();
            if (!settings.spriteFiltering)
                filterStats.fallback[SVF_DISABLED] = records.size();
            else if (secondary)
                filterStats.fallback[SVF_SECONDARY] = records.size();
            else
            {
                uint64_t begin = SDL_GetTicksNS();
                for (auto &v : records){
                    // Invalid sentinel: only the existing eligible path fills it.
                    doom_sprite_frustum::Bounds bounds{{1,1,1},{0,0,0}};
                    const bool liquid=(size_t)v.sector<sectorMist.size()&&sectorMist[v.sector].liquid;
                    if(actorProfile&&liquid)++liquidSeen;
                    v.culled=filterThing(v,camera,fraction,actorRegionReady?&bounds:nullptr,
                                        actorRegionReady&&(smartLiquidActors||actorProfile));
                    if(v.culled){++frustumRejected;continue;}
                    // Original filter has already recorded SVF_OTHER for
                    // these non-monsters. Profile candidates in both A and B.
                    if(actorRegionReady&&(smartProps||actorProfile)&&!(v.thing->flags&MF_COUNTKILL)){
                        const auto kind=regionalPropKind(v);
                        if(kind!=RegionalProp::None){
                            const bool pickup=kind==RegionalProp::Pickup;
                            if(pickup)++pickupSeen;else ++decorSeen;
                            if(regionalPropCandidate(v,camera,fraction,actorEnvelope)){
                                if(pickup)++pickupCandidates;else ++decorCandidates;
                                if(smartProps){
                                    v.culled=v.regionCulled=true;++filterStats.rejected;
                                    --filterStats.fallback[SVF_OTHER];++filterStats.eligible;
                                    if(pickup)++pickupRejected;else ++decorRejected;
                                    continue;
                                }
                            }
                        }
                    }
                    if(actorRegionReady&&doom_actor_visibility::outsideRegion(bounds,actorEnvelope)){
                        if(liquid)++liquidDisjoint;else ++regionDisjoint;
                        if(!regionalActorEligible(v,fraction))continue;
                        if(liquid){
                            // Preserve the original image-variant path for coated
                            // or charred artwork (including bounded cache admission).
                            float u=0,vcoord=0;
                            if(acidCoatingPosition(v.thing,camera.eye[0],camera.eye[1],u,vcoord)||infernoTreeCharred(v.thing)){
                                ++liquidCoated;continue;
                            }
                            ++liquidCandidates;
                            if(smartLiquidActors){
                                v.culled=v.regionCulled=true;++liquidRejected;++filterStats.rejected;
                                --filterStats.fallback[SVF_LIQUID];++filterStats.eligible;
                            }
                        }else{
                            ++regionCandidates;
                            if(smartActors){v.culled=v.regionCulled=true;++regionRejected;++filterStats.rejected;}
                        }
                    }
                }
                filterStats.filter_ns = SDL_GetTicksNS() - begin;
            }
            filterStats.retained = records.size() - filterStats.rejected;
            if(actorProfile)actorFilterEnd=SDL_GetTicksNS();
            static std::vector<int> activeLighting;
            const bool compact=sparse||(smartActorJobs&&filterStats.rejected!=0);
            if constexpr(sparse){
                doom_actor_visibility::packLighting<ActorPresentation>(records,lightingJobs);
                if(verifyActorPrep&&!doom_actor_visibility::matchesLighting(records,lightingJobs,
                    [](const ActorPresentation &a,const ActorPresentation &b){
                        return a.thing==b.thing&&a.sector==b.sector&&a.x==b.x&&a.y==b.y&&a.z==b.z&&
                               a.mirrored==b.mirrored&&a.culled==b.culled&&a.regionCulled==b.regionCulled;
                    }))I_Error((char*)"Smart actor prep lighting mapping mismatch");
            }else if(compact)doom_actor_visibility::activeIndices(lightingJobs,activeLighting);
            const int dispatchCount=int(sparse?lightingJobs.size():compact?activeLighting.size():lightingJobs.size());
            lightingDispatched=size_t(dispatchCount);
            auto calculate = [&](int n)
            { lightThing(lightingJobs[!sparse&&compact?activeLighting[n]:n]); };
            if (dispatchCount >= 32)
                frameParallelFor(dispatchCount, calculate);
            else
                for (int n = 0; n < dispatchCount; ++n)
                    calculate(n);
            if (M_CheckParm((char *)"-verifylightthreads"))
                for (const auto &item : lightingJobs)
                {
                    if (item.culled)
                        continue;
                    auto serial = item;
                    lightThing(serial);
                    if (serial.pulse != item.pulse || serial.beam != item.beam || serial.baked != item.baked ||
                        memcmp(&serial.statics, &item.statics, sizeof(StaticSample)) ||
                        memcmp(&serial.shadows, &item.shadows, sizeof(ShadowLights)))
                        I_Error((char *)"Parallel sprite lighting differs from serial lighting");
                }
            if(actorProfile)actorLightEnd=SDL_GetTicksNS();
            decorationAmbienceBegin(camera);
            size_t drawIndex=0;
            auto maintain=[&](const Record &item){
                const bool skipped=filteredWoundView(item,camera,sparse);
                if(actorProfile){++maintenanceCalls;woundNoops+=skipped;}
            };
            for (const auto &item : records)
            {
                const uint64_t detailStart=actorDetail?SDL_GetTicksNS():0;
                if (item.culled){
                    // Keep the existing image-cache and wound-surface bookkeeping.
                    if(item.regionCulled){
                        // Preserve the original early visual callbacks in draw order.
                        // Ordinary monsters should not use the projectile path, but
                        // keep it for modded states rather than assuming no side effects.
                        if(!customGunPuff(item.thing)&&!liquidProjectileHidden(item.thing)&&
                           !monsterProjectileVisual(*item.thing,camera,fraction))
                            maintain(item);
                        decorationAmbienceThing(item.thing,camera);
                    }else maintain(item);
                    if(actorDetail)maintenanceNs+=SDL_GetTicksNS()-detailStart;
                }
                else
                {
                    // Select the lighting payload in the outer generic lambda.
                    // Avoid a nested lambda's constexpr dependency on Record (MSVC).
                    const ThingLighting *lit;
                    if constexpr(std::is_same_v<Record,ActorPresentation>){
                        if(verifyActorPrep&&(drawIndex>=lightingJobs.size()||lightingJobs[drawIndex].thing!=item.thing))
                            I_Error((char*)"Smart actor prep draw order mismatch");
                        lit=&lightingJobs[drawIndex++];
                    }else lit=&item;
                    addThing(item.thing, item.sector, camera, fraction, beam, casters, item.mirrored ? &mirror : nullptr, *lit);
                    if (!item.mirrored)
                        decorationAmbienceThing(item.thing, camera);
                    if(actorProfile)++activeDraws;
                    if(actorDetail)activeDrawNs+=SDL_GetTicksNS()-detailStart;
                }
            }
            if constexpr(sparse){
                if(verifyActorPrep&&drawIndex!=lightingJobs.size())I_Error((char*)"Smart actor prep unconsumed lighting records");
            }
            drawDecorationCritters(camera);
            drawWallAmbience(camera);
            // addThing queues enhanced monster shots; draw them only after the
            // actor pass, and after buildImpacts has cleared the FX batches.
            drawMonsterProjectileEffects(camera);
            if (hasVileActors)
            {
                // Resolve gameplay links against the current sector lists before
                // dereferencing them. The overlays own no actor references.
                auto live = [&](mobj_t *actor) -> mobj_t *
                {
                    if (!actor || actor == liveViewer)
                        return actor;
                    auto found = std::find_if(records.begin(), records.end(),
                        [actor](const ActorPresentation &item) { return item.thing == actor; });
                    return found == records.end() ? nullptr : found->thing;
                };
                int handChecks = 8, fireChecks = 8;
                for (const auto &item : records)
                {
                    mobj_t &actor = *item.thing;
                    if (item.culled || (actor.type != MT_VILE && actor.type != MT_FIRE) ||
                        !vileEffectNear(actor, camera))
                        continue;
                    if (actor.type == MT_VILE && actor.health > 0 && actor.target && handChecks > 0)
                    {
                        --handChecks;
                        drawVileHands(actor, live(actor.target), camera, fraction);
                    }
                    if (actor.type == MT_FIRE && actor.target && actor.tracer && fireChecks > 0)
                    {
                        --fireChecks;
                        const mobj_t *vile = live(actor.target), *victim = live(actor.tracer);
                        if (vile && victim)
                            drawVileFire(actor, *vile, *victim, camera, fraction);
                    }
                }
            }
            if (vileFx)
                drawVileBursts(camera, fraction);
            if (settings.revenantSoulRelease||settings.abyssalVisuals)
                drawRevenantSouls(camera, fraction);
            if(actorProfile){
                actorDrawEnd=SDL_GetTicksNS();
                static int lastTic=-1;static unsigned lastLevel=~0u;static bool lastReady=false;
                if(lastTic!=gametic||lastLevel!=r_levelserial||lastReady!=actorRegionReady){
                    lastTic=gametic;lastLevel=r_levelserial;lastReady=actorRegionReady;
                    fprintf(stderr,"[SMART ACTORS] tic=%d leveltic=%d requested=%d compact=%d region=%s actors_seen=%zu jobs=%zu frustum_rejected=%zu region_disjoint=%zu region_candidates=%zu region_rejected=%zu lighting_dispatched=%zu lighting_active=%zu eligible=%llu fallback_other=%llu fallback_liquid=%llu fallback_pose=%llu fallback_voxel=%llu fallback_wound=%llu fallback_art=%llu fallback_invalid=%llu collect_ms=%.3f filter_ms=%.3f lighting_ms=%.3f draw_ms=%.3f total_ms=%.3f\n",
                        gametic,leveltime,smartActors?1:0,compact?1:0,actorReason,actorSeen,records.size(),frustumRejected,regionDisjoint,regionCandidates,regionRejected,lightingDispatched,records.size()-filterStats.rejected,
                        (unsigned long long)filterStats.eligible,(unsigned long long)filterStats.fallback[SVF_OTHER],(unsigned long long)filterStats.fallback[SVF_LIQUID],
                        (unsigned long long)filterStats.fallback[SVF_POSE],(unsigned long long)filterStats.fallback[SVF_VOXEL],(unsigned long long)filterStats.fallback[SVF_WOUND],
                        (unsigned long long)filterStats.fallback[SVF_ARTWORK],(unsigned long long)filterStats.fallback[SVF_INVALID],
                        (actorCollectEnd-actorStart)/1e6,(actorFilterEnd-actorCollectEnd)/1e6,(actorLightEnd-actorFilterEnd)/1e6,(actorDrawEnd-actorLightEnd)/1e6,(actorDrawEnd-actorStart)/1e6);
                    fprintf(stderr,"[SMART LIQUID ACTORS] tic=%d leveltic=%d requested=%d region_ready=%d liquid_seen=%zu disjoint=%zu candidates=%zu rejected=%zu coated_or_charred=%zu\n",
                        gametic,leveltime,smartLiquidActors?1:0,actorRegionReady?1:0,liquidSeen,liquidDisjoint,liquidCandidates,liquidRejected,liquidCoated);
                    fprintf(stderr,"[SMART PROPS] tic=%d leveltic=%d requested=%d region_ready=%d pickups_seen=%zu decorations_seen=%zu pickup_candidates=%zu decoration_candidates=%zu pickup_rejected=%zu decoration_rejected=%zu\n",
                        gametic,leveltime,smartProps?1:0,actorRegionReady?1:0,pickupSeen,decorSeen,pickupCandidates,decorCandidates,pickupRejected,decorRejected);
                    fprintf(stderr,"[SMART ACTOR PREP] tic=%d leveltic=%d applied=%d metadata=%zu full_records=%zu metadata_bytes=%zu full_record_bytes=%zu maintenance_calls=%zu wound_noops=%zu active_draws=%zu detail=%d rejected_draw_ms=%.3f active_draw_ms=%.3f\n",
                        gametic,leveltime,sparse?1:0,records.size(),lightingJobs.size(),sizeof(ActorPresentation),sizeof(ThingLighting),maintenanceCalls,woundNoops,activeDraws,actorDetail?1:0,
                        actorDetail?maintenanceNs/1e6:-1.0,actorDetail?activeDrawNs/1e6:-1.0);
                }
            }
        }; // processActors
        // Avoid the extra metadata copy when the regional path is unavailable.
        if(smartActorPrep&&smartActors&&actorRegionReady)processActors(presentationJobs);
        else processActors(lightingJobs);
        std::stable_sort(translucentWorld.begin(),translucentWorld.end(),[](const auto &a,const auto &b)
                         { return a.distance>b.distance; });
        drawSalivaDrops(camera);
        timing(7);
        profileAdd(profile.frame.spritesMs, spritesStart);
        std::sort(casters.begin(), casters.end(), [](const Caster &a, const Caster &b)
                  { return a.distance < b.distance; });
        for (size_t n = 0; n < std::min(size_t(6), casters.size()); ++n)
        {
            const Caster &c = casters[n];
            flashlightSilhouette(*c.thing, *c.image, c.lump, c.flip, c.x, c.y, c.z, camera, *beam,
                                 c.card.key ? &c.card : nullptr, c.roll, c.pivot, c.pivotDown);
        }
        playerShadow(camera, fraction);
        timing(8);
        buildBlood(camera);
        buildHeat(camera);
        buildDust(camera);
        buildEmbers(camera);
        buildOutdoorWind(camera);
        buildRain(camera);
        buildEpisodeAtmosphere(camera);
        buildInfernoTreeStrikes(camera,skyTop);
        buildHellfire(camera);
        buildCorpseReactionEffects(camera);
        buildBubbles(camera);
        timing(9);
        if(lightingTrace) {
            fprintf(stderr,"Lighting stages tic %d: flashes %.3f flats %.3f surface %.3f actors %.3f ms\n",gametic,current[0],current[1],current[5],current[7]);
            reportStaticSamples();
        }
        if (spike)
        {
            double sum = 0;
            for (double t : current)
                sum += t;
            if (sum > 8)
                fprintf(stderr, "Geometry spike tic %d: total %.3f collect %.3f flatlights %.3f visibility %.3f flats %.3f walls %.3f surface %.3f glass %.3f actors %.3f shadows %.3f effects %.3f ms\n", gametic, sum, current[0], current[1], current[2], current[3], current[4], current[5], current[6], current[7], current[8], current[9]);
        }
        if (detailed && ++frames == 128)
        {
            fprintf(stderr, "Geometry ms: collect %.3f flatsources %.3f visibility %.3f flats %.3f walls %.3f surface %.3f glass %.3f actors %.3f shadows %.3f effects %.3f\n",
                    totals[0] / frames, totals[1] / frames, totals[2] / frames, totals[3] / frames, totals[4] / frames, totals[5] / frames, totals[6] / frames, totals[7] / frames, totals[8] / frames, totals[9] / frames);
            totals = {};
            frames = 0;
        }
    }
} // namespace doom3d

extern "C" SpriteVisibilityStats I_SpriteVisibilityStats(void) { return doom3d::filterStats; }
