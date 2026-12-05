#pragma once

// HellForge original cosmetic giblet simulation foundation, C++17.
// Standalone: no Doom/GZDoom engine dependencies and no external assets.
// Integration: Gore resolver -> emit(); tick -> advance(); renderer -> forEachVisual();
// Existing HellForge blood/decal code remains the only owner of world marks.

#include "environmental_corpse_reactions.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hellforge::giblets {

struct Vec3 { float x = 0, y = 0, z = 0; };

enum class Kind : std::uint8_t { Flesh, HeavyTissue, Viscera, Bone, BrainLike };
enum class Artwork : std::uint8_t {
    Automatic, HumanPiece, DemonPiece, Skull, BoneDetail, Head, SoftOrganic, HeavyOrganic, Count
};
constexpr bool compatibleArtwork(Artwork artwork,Kind kind) {
    switch(artwork) {
    case Artwork::HumanPiece:case Artwork::DemonPiece:return kind==Kind::Flesh;
    case Artwork::Skull:case Artwork::BoneDetail:return kind==Kind::Bone;
    case Artwork::Head:return kind==Kind::BrainLike;
    case Artwork::SoftOrganic:return kind==Kind::Viscera;
    case Artwork::HeavyOrganic:return kind==Kind::HeavyTissue||kind==Kind::Viscera;
    default:return false;
    }
}

inline constexpr std::size_t MaxFeaturedPieces = 4;

struct FeaturedPiece {
    Artwork artwork = Artwork::Automatic;
    Kind kind = Kind::Flesh;
};

struct FeaturedPieceSet {
    std::array<FeaturedPiece, MaxFeaturedPieces> pieces{};
    std::uint8_t count = 0;

    constexpr bool add(Artwork artwork, Kind kind) {
        if (count >= pieces.size() || !compatibleArtwork(artwork, kind))
            return false;
        pieces[count++] = {artwork, kind};
        return true;
    }
};

enum class Tint : std::uint8_t { Red, Blue, Green, PaleBone };
enum class Attachment : std::uint8_t { None, Wall };
enum class Surface : std::uint8_t { Wall, Floor, Ceiling, Liquid, Sky, Void };
struct SurfaceRef {
    Surface type = Surface::Void;
    int line = -1, side = -1, section = -1, sector = -1;
};

// The host performs a swept collision test for a small sphere travelling
// from 'start' to 'finish'. The result is the sphere CENTER at first contact;
// fraction is in [0, 1]; normal points away from the surface. A false result
// means the trajectory is unobstructed. The host must reject sky/invalid
// geometry and must not return a gameplay mobj collision.
struct TraceHit {
    Vec3 center{}, contact{}, normal{};
    float fraction = 1.0f;
    SurfaceRef surface{};
    bool canMark = false; // valid textured wall / solid non-liquid floor / ceiling
};

struct WallAnchor {
    SurfaceRef surface{};
    float along=0,offsetZ=0;
    int texture=-1;
    std::int64_t textureOffset=0,rowOffset=0;
};

struct Impact {
    std::uint64_t eventId = 0;
    Vec3 center{}, contact{}, normal{};
    Kind kind = Kind::Flesh;
    Tint tint = Tint::Red;
    SurfaceRef surface{};
    float strength = 0; // visual-only [0, 1]
    float markSize = 0; // suggested Doom units, not a guaranteed decal
    std::uint8_t variant = 0;
    bool cling = false;
    bool attached = false;
};

using TraceFn = bool (*)(void *context, Vec3 start, Vec3 finish,
                         float radius, TraceHit &out);
using ImpactFn = void (*)(void *context, const Impact &event);
using ContactFn = void (*)(void *context,std::uint64_t eventId,Surface surface,bool rested);

struct Host {
    void *context = nullptr;
    TraceFn trace = nullptr;
    ImpactFn impact = nullptr;
    ContactFn contact = nullptr;
    bool (*attach)(void *,const TraceHit &,WallAnchor &) = nullptr;
    bool (*resolveWall)(void *,const WallAnchor &,float sag,Vec3 &contact,Vec3 &normal) = nullptr;
    bool softDeformation=true;
    corpse_environment::Medium (*liquidReaction)(void *,int sector)=nullptr;
    float reactionSpeed=1.f;
};

struct Burst {
    Vec3 origin{};
    Vec3 direction{1, 0, 0}; // along the shot's outgoing direction
    Kind kind = Kind::Flesh;
    Tint tint = Tint::Red;
    float intensity = 1.0f; // bounded [0.25, 2.0]
    std::uint8_t pieces = 6; // capped to 12 per burst
    std::uint32_t cosmeticSeed = 1; // cosmetic RNG only
    std::uint64_t eventId = 0; // nonzero: unique shot/victim token for deduplication
    int mapKillCount = 0; // strict '< 200' HellForge policy
    bool eligible = false; // existing gore/F4/demo/monster policy approves this event
    bool radial = false;
    bool brief = false;
    std::uint8_t floorMarks = 2;
    std::uint8_t extraFloorMarks = 0;
    std::uint8_t maxActive = 64; // reserves slots occupied by the procedural fallback
    bool sticky=false,softDeformation=false;
    float presentation=0.f;
    Artwork featuredArtwork=Artwork::Automatic;
    FeaturedPieceSet featuredPieces{};
    bool thermal=false; // ArcWire cosmetic heat; does not change collision
};

struct Visual {
    Vec3 center{};
    Kind kind = Kind::Flesh;
    Tint tint = Tint::Red;
    float size = 1;
    float rotation = 0;
    float age01 = 0;
    std::uint8_t variant = 0;
    bool resting = false;
    Vec3 contact{}, normal{};
    SurfaceRef surface{};
    std::uint64_t eventId=0;
    Attachment attachment=Attachment::None;
    float attachedAge=0,squash=0,sag=0;
    WallAnchor anchor{};
    Artwork artwork=Artwork::Automatic;
    corpse_environment::Reaction reaction{};
    bool thermal=false;float ageSeconds=0.f;
};

using VisualFn = void (*)(void *context, const Visual &visual);

struct Stats {
    std::uint32_t spawned = 0;
    std::uint32_t droppedByBudget = 0;
    std::uint32_t emittedImpacts = 0;
    std::uint32_t suppressedImpacts = 0;
    std::uint32_t traces = 0;
    std::uint32_t active = 0;
    std::uint32_t evictedResting = 0;
};

// Small, bounded, deliberately non-gameplay particle system.
class System final {
public:
    static constexpr std::size_t MaxPieces = 64;
    static constexpr std::size_t MaxResting = 24;
    static constexpr std::size_t MaxAttached = 8;
    static constexpr int MaxPiecesPerBurst = 12;
    static constexpr int MaxImpactEventsPerAdvance = 12;

    System() = default;
    System(const System &) = delete;
    System &operator=(const System &) = delete;

    // Returns number of spawned visual pieces. Existing Doom actor state is
    // never changed. Renderer must supply its own visual atlas or procedural mesh.
    int emit(const Burst &request);

    // Seconds from game/render time; internally fixed-step (70 Hz), bounded.
    // Without a collision service, advances nothing rather than tunneling.
    void advance(float seconds, const Host &host);

    void forEachVisual(VisualFn draw, void *context) const;
    void clear(); // level change, shutdown, demo/replay transition
    std::size_t activeCount() const;
    std::size_t restingCount() const;
    std::size_t attachedCount() const;
    std::size_t stationaryCount() const;
    bool hasActiveEvent(std::uint64_t id) const;
    const Stats &stats() const { return stats_; }

private:
    struct Piece {
        Vec3 p{}, v{};
        Vec3 contact{}, normal{};
        SurfaceRef surface{};
        std::uint64_t eventId = 0;
        Kind kind = Kind::Flesh;
        Tint tint = Tint::Red;
        float radius = 1, size = 1;
        float rotation = 0, angularSpeed = 0;
        float age = 0, lifespan = 0;
        float restedAt = 0;
        bool brief = false;
        std::uint8_t variant = 0, contacts = 0;
        bool used = false, resting = false;
        Attachment attachment=Attachment::None;
        WallAnchor anchor{};
        bool sticky=false,softDeformation=false,attachedOnce=false;
        float attachedAt=0,attachedUntil=0,squash=0,sag=0;
        Artwork artwork=Artwork::Automatic;
        corpse_environment::Reaction reaction{};
        bool thermal=false;
    };
    std::array<Piece, MaxPieces> pieces_{};
    std::array<std::uint64_t, 32> recentEvents_{};
    std::size_t eventCursor_ = 0;
    float accumulator_ = 0;
    Stats stats_{};

    bool seenEvent(std::uint64_t id) const;
    Piece *oldestStationary();
    void step(float dt, const Host &host, int &impactBudget);
};

} // namespace hellforge::giblets
