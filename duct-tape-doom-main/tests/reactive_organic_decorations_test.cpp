// Focused regression test: GCC/Clang with SDL3 headers, section GC.
#include "../platform/scene3d/reactive_decorations.cpp"
#include <cassert>
#include <cstdio>
#include <climits>
int main()
{
    using namespace doom_reactive_decor;
    struct Row { mobjtype_t type; spritenum_t sprite; Family family; };
    const Row rows[]={
        {MT_MISC51,SPR_GOR1,Family::HangingTwitch},{MT_MISC60,SPR_GOR1,Family::HangingTwitch},
        {MT_MISC52,SPR_GOR2,Family::HangingGOR2},{MT_MISC56,SPR_GOR2,Family::HangingGOR2},
        {MT_MISC53,SPR_GOR3,Family::HangingGOR3},{MT_MISC58,SPR_GOR3,Family::HangingGOR3},
        {MT_MISC54,SPR_GOR4,Family::HangingRemains},{MT_MISC57,SPR_GOR4,Family::HangingRemains},
        {MT_MISC55,SPR_GOR5,Family::HangingGOR5},{MT_MISC59,SPR_GOR5,Family::HangingGOR5},
        {MT_MISC78,SPR_HDB1,Family::HangingHDB1},{MT_MISC79,SPR_HDB2,Family::HangingHDB2},
        {MT_MISC80,SPR_HDB3,Family::HangingHDB3},{MT_MISC81,SPR_HDB4,Family::HangingHDB4},
        {MT_MISC82,SPR_HDB5,Family::HangingHDB5},{MT_MISC83,SPR_HDB6,Family::HangingHDB6},
        {MT_MISC74,SPR_POL1,Family::ImpaledBody},{MT_MISC75,SPR_POL6,Family::LivingImpaled},
        {MT_MISC61,SPR_HEAD,Family::GroundBody},{MT_MISC62,SPR_PLAY,Family::GroundBody},
        {MT_MISC63,SPR_POSS,Family::GroundBody},{MT_MISC64,SPR_SARG,Family::GroundBody},
        {MT_MISC66,SPR_TROO,Family::GroundBody},{MT_MISC67,SPR_SPOS,Family::GroundBody},
        {MT_MISC68,SPR_PLAY,Family::GroundBody},{MT_MISC69,SPR_PLAY,Family::GroundBody},
        {MT_MISC71,SPR_POL5,Family::GroundFlesh}
    };
    for(const auto &row:rows) {
        mobj_t actor{}; actor.type=row.type; actor.sprite=row.sprite;
        assert(P_ReactiveOrganicCandidate(row.type));
        assert(doom3d::reactiveFamily(actor)==row.family);
        actor.sprite=SPR_TROO;
        if(row.sprite!=SPR_TROO)assert(doom3d::reactiveFamily(actor)==Family::None);
        const auto p=profile(row.family);
        assert(p.material==Material::Organic&&p.integrity>0&&p.fragments>0);
        for(int n=0;n<=p.integrity;++n) {
            const int h=encodedHealth(n,p.integrity);
            assert(h>0&&remaining(h,p.integrity)==n);
            assert(encoded(h,p.integrity)==(n<p.integrity));
            assert(!emitted(h,p.integrity));
            if(n==0)assert(stage(n,p.integrity)==Stage::Destroyed);
            else if(2*n<=p.integrity)assert(stage(n,p.integrity)==Stage::Critical);
            else assert(stage(n,p.integrity)==Stage::Damaged);
        }
        const int done=encodedHealth(0,p.integrity,true);
        assert(encoded(done,p.integrity)&&remaining(done,p.integrity)==0&&emitted(done,p.integrity));
        assert(damageIntegrity(p.integrity,0)==p.integrity);
        assert(damageIntegrity(p.integrity,-1)==p.integrity);
        assert(damageIntegrity(p.integrity,INT_MAX)==0);
    }
    assert(!P_ReactiveOrganicCandidate(MT_PLAYER));
    assert(!P_ReactiveOrganicCandidate(MT_MISC29));
    assert(!P_ReactiveOrganicCandidate(MT_MISC30));
    assert(!P_ReactiveOrganicCandidate(MT_MISC31));
    assert(profile(Family::FloorLamp).integrity==20);
    assert(profile(Family::TallTechLamp).integrity==25);
    assert(profile(Family::ShortTechLamp).integrity==25);
    assert(doom3d::impactRegion(Family::ShortTechLamp,10,15,60)); // center housing at player shot height
    assert(!doom3d::impactRegion(Family::ShortTechLamp,10,30,60)); // pedestal
    assert(vocal(Family::HangingTwitch)&&vocal(Family::LivingImpaled));
    assert(!vocal(Family::GroundBody)&&!vocal(Family::HangingHDB1));
    assert(ground(Family::GroundBody)&&ground(Family::GroundFlesh));
    assert(!ground(Family::ImpaledBody));
    std::puts("Reactive organic actor admission, profiles and persistent integrity: PASS");
}
