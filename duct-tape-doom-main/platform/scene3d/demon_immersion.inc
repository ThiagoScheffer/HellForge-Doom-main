namespace {

constexpr int maxDemonImmersionActors = 24;
constexpr int maxDemonImmersionBlocks = 512;
constexpr float demonImmersionRange = 768.f;
constexpr float demonImmersionFadeStart = 512.f;
constexpr float nearbyDemonRange = 256.f;
constexpr float nearbyDemonFadeStart = 192.f;
constexpr int demonImmersionMonsterLimit = 400;
constexpr int cacoSalivaBursts = 3;
constexpr float salivaPoolLife = 16.f;
constexpr float mouthDepthBias = .85f;

bool demonImmersionEnabled = false;
int demonImmersionActors = 0;
int demonImmersionBlocks = 0;

using MouthColor = std::array<float, 3>;

struct MouthPoint {
    float x, y, z;
};

struct CacoSaliva {
    float start = -1.f;
    float next = 0.f;
    int released = 0;
    int lastTic = -1;
};

struct SalivaDrop {
    MouthPoint origin{};
    MouthColor tint{};
    float born = 0.f;
    float landed = -1.f;
    int sector = -1;
};

std::unordered_map<const mobj_t*, CacoSaliva> cacoSaliva;
std::array<SalivaDrop, 32> salivaDrops;
size_t nextSalivaDrop = 0;
unsigned salivaLevel = ~0u;

struct MouthBasis {
    float rightX, rightY, frontX, frontY;
};

struct DemonMouthContext {
    const Uniforms& camera;
    const MouthBasis& basis;
    MouthColor illumination;
    float floor, ceiling, distanceFade;
    uint32_t seed;
};

void resetDemonImmersionFrame(const Uniforms& camera)
{
    demonImmersionEnabled = settings.demonsImmersion && settings.accelerated &&
        totalkills < demonImmersionMonsterLimit && camera.effects[2] == 0;
    demonImmersionActors = 0;
    demonImmersionBlocks = 0;
    if (salivaLevel != r_levelserial)
    {
        cacoSaliva.clear();
        salivaDrops = {};
        nextSalivaDrop = 0;
        salivaLevel = r_levelserial;
    }
}

float nearbyDemonFade(const MouthPoint& point)
{
    const auto* player = players[consoleplayer].mo;
    if (!player)
        return 0.f;
    const float dx = units(player->x) - point.x;
    const float dy = units(player->y) - point.y;
    const float dz = units(player->z) + units(player->height) * .5f - point.z;
    const float distanceSquared = dx * dx + dy * dy + dz * dz;
    if (distanceSquared >= nearbyDemonRange * nearbyDemonRange)
        return 0.f;
    if (distanceSquared <= nearbyDemonFadeStart * nearbyDemonFadeStart)
        return 1.f;
    const float fade = (nearbyDemonRange - std::sqrt(distanceSquared)) /
                       (nearbyDemonRange - nearbyDemonFadeStart);
    return fade * fade * (3.f - 2.f * fade);
}

float mouthClamp(float value)
{
    return std::clamp(value, 0.f, 1.f);
}

float mouthFract(float value)
{
    return value - std::floor(value);
}

float mouthSmooth(float value)
{
    value = mouthClamp(value);
    return value * value * (3.f - 2.f * value);
}

float mouthMix(float a, float b, float t)
{
    return a + (b - a) * t;
}

MouthColor mouthMixColor(const MouthColor& a, const MouthColor& b, float t)
{
    return {mouthMix(a[0], b[0], t), mouthMix(a[1], b[1], t), mouthMix(a[2], b[2], t)};
}

uint32_t mouthHash(uint32_t seed)
{
    seed ^= seed >> 16;
    seed *= 0x7feb352du;
    seed ^= seed >> 15;
    seed *= 0x846ca68bu;
    return seed ^ (seed >> 16);
}

float mouthRandom(uint32_t seed)
{
    return float(mouthHash(seed) & 0x00ffffffu) / 16777216.f;
}

uint32_t mouthActorSeed(const mobj_t& actor)
{
    // Cosmetic phase stays stable for this actor's lifetime.
    const auto id = reinterpret_cast<std::uintptr_t>(&actor);
    return mouthHash(uint32_t(id) ^ uint32_t(actor.type) * 0x9e3779b9u);
}

bool demonMouthEffect(const mobj_t& actor, doom_mouth::Effect& effect)
{
    if (actor.health <= 0 || !actor.state || (actor.flags & MF_CORPSE))
        return false;

    if (actor.type == MT_HEAD && actor.sprite == SPR_HEAD)
    {
        if (actor.state == &states[S_HEAD_ATK2])
        {
            effect = doom_mouth::Effect::Vapor;
            return settings.cacodemonAttackVapor != 0;
        }
        effect = doom_mouth::Effect::Saliva;
        return settings.cacodemonSaliva &&
               (actor.state == &states[S_HEAD_STND] || actor.state == &states[S_HEAD_RUN1]);
    }

    if (actor.type != MT_PAIN || actor.sprite != SPR_PAIN || !settings.painElementalEmbers)
        return false;

    effect = doom_mouth::Effect::Embers;
    return actor.state == &states[S_PAIN_STND] ||
           actor.state == &states[S_PAIN_RUN1] || actor.state == &states[S_PAIN_RUN2] ||
           actor.state == &states[S_PAIN_RUN3] || actor.state == &states[S_PAIN_RUN4] ||
           actor.state == &states[S_PAIN_RUN5] || actor.state == &states[S_PAIN_RUN6];
}

MouthPoint moveMouthPoint(const MouthPoint& point, const MouthBasis& basis,
                          float across, float forward, float up)
{
    return {
        point.x + basis.rightX * across + basis.frontX * forward,
        point.y + basis.rightY * across + basis.frontY * forward,
        point.z + up
    };
}

void demonMouthBlock(const DemonMouthContext& ctx, const MouthPoint& point,
                     float size, float tall, const MouthColor& albedo,
                     float alpha, float emissive = 0.f)
{
    if (demonImmersionBlocks >= maxDemonImmersionBlocks ||
        point.z <= ctx.floor + .1f || point.z >= ctx.ceiling - .1f ||
        !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
        return;

    alpha *= ctx.distanceFade;
    if (alpha <= .035f)
        return;

    MouthColor light = ctx.illumination;
    for (float& channel : light)
        channel = std::max(channel, emissive);

    const auto previous = particleVertices.size();
    pixelBlock(particleVertices, ctx.camera, point.x, point.y, point.z, size, tall,
               albedo, false, &albedo, true, nullptr, mouthClamp(alpha), &light);
    if (particleVertices.size() > previous)
        ++demonImmersionBlocks;
}

void drawCacoSalivaStrand(const DemonMouthContext& ctx, const MouthPoint& root, float progress)
{
    constexpr MouthColor deepBlue{.07f, .13f, .38f};
    constexpr MouthColor wetBlue{.17f, .31f, .73f};
    constexpr MouthColor highlight{.36f, .52f, .93f};
    const float length = mouthMix(2.f, 10.f, mouthSmooth(progress));
    const int segments = std::clamp(int(std::ceil(length / 1.4f)), 2, 8);
    for (int n = 0; n < segments; ++n)
    {
        const float q = float(n) / float(segments - 1);
        const float sway = std::sin(progress * 3.f + q * 2.f) * q * .65f;
        const float width = mouthMix(1.6f, .85f, q);
        MouthColor color = mouthMixColor(wetBlue, deepBlue, q);
        if (n % 4 == 0)
            color = mouthMixColor(color, highlight, .28f);

        const auto point = moveMouthPoint(root, ctx.basis, sway, .2f + .55f * q, -length * q);
        demonMouthBlock(ctx, point, width, 2.f, color, .9f);
    }
}

void releaseSalivaDrop(const MouthPoint& origin, const MouthColor& tint, float now)
{
    const auto* sector = R_PointInSubsector(fixed_t(origin.x * FRACUNIT),
                                           fixed_t(origin.y * FRACUNIT))->sector;
    if (!sector || origin.z < floorZ(sector) || origin.z >= ceilZ(sector))
        return;
    salivaDrops[nextSalivaDrop] = {origin, tint, now, -1.f, int(sector - sectors)};
    nextSalivaDrop = (nextSalivaDrop + 1) % salivaDrops.size();
}

Vertex salivaVertex(const MouthPoint& point, const MouthColor& color, float alpha)
{
    Vertex vertex{point.x, point.y, point.z, 0, 0, alpha, 0};
    vertex.red = color[0];
    vertex.green = color[1];
    vertex.blue = color[2];
    return vertex;
}

void salivaQuad(const MouthPoint& a, const MouthPoint& b, const MouthPoint& c, const MouthPoint& d,
                const MouthColor& color, float alpha)
{
    if (demonImmersionBlocks >= maxDemonImmersionBlocks || alpha <= .035f)
        return;
    quad(particleVertices, salivaVertex(a, color, alpha), salivaVertex(b, color, alpha),
         salivaVertex(c, color, alpha), salivaVertex(d, color, alpha));
    ++demonImmersionBlocks;
}

MouthColor salivaColor(const MouthColor& albedo, const MouthColor& light)
{
    return paletteColor({std::min(1.f, albedo[0] * light[0]), std::min(1.f, albedo[1] * light[1]),
                         std::min(1.f, albedo[2] * light[2])});
}

constexpr MouthColor salivaStain{.09f, .16f, .39f};

bool supportsSalivaPool(float x, float y, float floor, int index)
{
    const auto* sector = &sectors[index];
    if (sector->floorpic == skyflatnum ||
        (size_t(index) < sectorMist.size() && sectorMist[index].liquid) ||
        SV_Edited(x, y, floor - 1.f))
        return false;
    for (float dx : {-3.5f, 3.5f})
        for (float dy : {-2.4f, 2.4f})
            if (R_PointInSubsector(fixed_t((x + dx) * FRACUNIT),
                                   fixed_t((y + dy) * FRACUNIT))->sector != sector)
                return false;
    return true;
}

void drawSalivaDrops(const Uniforms& camera)
{
    if (!demonImmersionEnabled || !settings.cacodemonSaliva)
        return;

    const float now = gameSeconds();
    for (auto& drop : salivaDrops)
    {
        if (drop.sector < 0)
            continue;
        const auto* sector = &sectors[drop.sector];
        const float floor = floorZ(sector);
        const float age = now - drop.born;
        if (age < 0.f || (drop.landed < 0.f && age > 2.f))
        {
            drop.sector = -1;
            continue;
        }
        const float height = drop.origin.z - 250.f * age * age;
        const float x = drop.origin.x, y = drop.origin.y;
        if (drop.landed < 0.f && height <= floor)
        {
            if (!supportsSalivaPool(x, y, floor, drop.sector))
            {
                drop.sector = -1;
                continue;
            }
            drop.landed = now;
            drop.tint = salivaColor(salivaStain,
                spriteIllumination(spriteLightingAt(x, y, floor + .15f, sector), camera));
        }
        if (drop.landed >= 0.f && now - drop.landed >= salivaPoolLife)
        {
            drop.sector = -1;
            continue;
        }

        const float fade = nearbyDemonFade({x, y, std::max(height, floor)});
        if (fade <= .035f || demonImmersionBlocks >= maxDemonImmersionBlocks)
            continue;
        if (drop.landed < 0.f)
        {
            const auto previous = particleVertices.size();
            pixelBlock(particleVertices, camera, x, y, height, 1.5f, 1.7f, drop.tint,
                       false, nullptr, false, nullptr, fade);
            if (particleVertices.size() > previous)
                ++demonImmersionBlocks;
            continue;
        }

        if (camera.eye[2] <= floor)
            continue;
        const float spread = mouthMix(.5f, 1.f, mouthSmooth((now - drop.landed) * 3.f));
        const float alpha = .85f * fade * mouthClamp((salivaPoolLife - (now - drop.landed)) / 4.f);
        const float z = floor + .12f;
        for (int row = -1; row <= 1; ++row)
        {
            const float halfWidth = (row == 0 ? 3.5f : 2.f) * spread;
            const float y0 = y + (row - .5f) * 1.6f * spread;
            const float y1 = y0 + 1.6f * spread;
            salivaQuad({x - halfWidth, y0, z}, {x + halfWidth, y0, z},
                       {x + halfWidth, y1, z}, {x - halfWidth, y1, z}, drop.tint, alpha);
        }
    }
}

template<class Position>
void drawCacoSaliva(const mobj_t& actor, const DemonMouthContext& ctx, const Image& image,
                    const doom_mouth::StockMouth& mouth, const Position& position)
{
    static constexpr float burstLength = .55f;
    const doom_mouth::Anchor anchors[]{mouth.left, mouth.right, mouth.center};
    auto found = cacoSaliva.find(&actor);
    if (found == cacoSaliva.end() && cacoSaliva.size() >= demonImmersionMonsterLimit)
        return;
    auto& saliva = found == cacoSaliva.end() ? cacoSaliva.try_emplace(&actor).first->second : found->second;
    const float now = gameSeconds();
    if (leveltime - saliva.lastTic > 8)
        saliva.start = -1.f;
    saliva.lastTic = leveltime;

    if (saliva.released < cacoSalivaBursts && now >= saliva.next)
    {
        if (saliva.start < 0.f)
            saliva.start = now;
        const float age = now - saliva.start;
        const auto root = position(anchors[saliva.released]);
        if (age < burstLength)
        {
            const float progress = mouthClamp(age / burstLength);
            const auto sliding = moveMouthPoint(root, ctx.basis, 0.f, 0.f, -2.f * progress);
            drawCacoSalivaStrand(ctx, sliding, progress);
        }
        else
        {
            const auto tip = moveMouthPoint(root, ctx.basis, -.3f, .75f, -12.f);
            releaseSalivaDrop(tip, salivaColor({.18f, .30f, .70f}, ctx.illumination), now);
            ++saliva.released;
            saliva.start = -1.f;
            saliva.next = now + .8f + .35f * mouthRandom(ctx.seed ^ uint32_t(saliva.released));
        }
    }

    if (!saliva.released)
        return;
    const auto tint = salivaColor(salivaStain, ctx.illumination);
    struct Streak { int across, down, length; };
    static constexpr Streak streaks[]{{0, 1, 2}, {1, 3, 3}, {2, 6, 1}};
    for (int i = 0; i < saliva.released; ++i)
    {
        for (const auto& streak : streaks)
        {
            const int u = int(anchors[i].x) + (i == 1 ? -streak.across : streak.across);
            const int v = int(anchors[i].y) + streak.down;
            if (u < 0 || u >= image.width || v < 0 || v + streak.length > image.height)
                continue;
            int length = 0;
            for (; length < streak.length; ++length)
            {
                const size_t coverage = (size_t(v + length) * image.width + u) * 2 + 1;
                if (coverage >= image.pixels.size() || image.pixels[coverage] < 128)
                    break;
            }
            if (length == 0)
                continue;
            const float left = float(u) - .5f, top = float(v) - .5f;
            salivaQuad(position({left, top}), position({left + 1.f, top}),
                       position({left + 1.f, top + length}), position({left, top + length}),
                       tint, .78f * ctx.distanceFade);
        }
    }
}

void drawCacoAttackVapor(const DemonMouthContext& ctx, const MouthPoint& center,
                          const mobj_t& actor, float fraction)
{
    constexpr MouthColor vaporDark{.09f, .15f, .37f};
    constexpr MouthColor vaporBlue{.22f, .34f, .72f};
    constexpr MouthColor vaporLight{.42f, .58f, .92f};
    const float duration = std::max(1.f, float(actor.state->tics));
    const float elapsed = std::clamp(duration - float(actor.tics) + mouthClamp(fraction),
                                     0.f, duration);
    const float charge = elapsed / duration;

    constexpr int puffCount = 5;
    for (int n = 0; n < puffCount; ++n)
    {
        const float age = charge - float(n) * .12f;
        if (age < 0.f || age >= .65f)
            continue;

        const uint32_t seed = ctx.seed ^ uint32_t(n + 1) * 0x9e3779b9u;
        const float q = age / .65f;
        const float side = (mouthRandom(seed) * 2.f - 1.f) * (2.f + q * 7.f);
        const auto point = moveMouthPoint(center, ctx.basis, side, .8f + q * 6.f, 1.f + q * 8.f);
        const float size = 2.f + 3.5f * mouthSmooth(q);
        const float opacity = .60f * mouthSmooth(q / .18f) * (1.f - q);

        demonMouthBlock(ctx, point, size, 1.15f, mouthMixColor(vaporBlue, vaporDark, q), opacity, .15f);
        if (q < .55f)
        {
            const auto core = moveMouthPoint(point, ctx.basis, -.45f, .15f, -.65f);
            demonMouthBlock(ctx, core, size * .48f, .85f, vaporLight, opacity * .62f, .28f);
        }
    }
}

void drawPainMouthEmbers(const DemonMouthContext& ctx, const MouthPoint& left,
                         const MouthPoint& center, const MouthPoint& right, float now)
{
    constexpr MouthColor emberHot{1.f, .76f, .30f};
    constexpr MouthColor emberOrange{.97f, .36f, .065f};
    constexpr MouthColor emberCool{.34f, .065f, .018f};
    const MouthPoint roots[]{left, center, right};

    constexpr int emberCount = 6;
    for (int n = 0; n < emberCount; ++n)
    {
        const uint32_t seed = ctx.seed ^ uint32_t(n + 1) * 0x85ebca6bu;
        const float speed = .75f + mouthRandom(seed) * .45f;
        const float q = mouthFract(now * speed + mouthRandom(seed ^ 0x27u));
        if (q > .88f)
            continue;

        const float side = std::sin(q * 3.5f + mouthRandom(seed ^ 0x13u) * 6.f) * (1.f + 4.f * q);
        const float rise = 1.f + q * (12.f + mouthRandom(seed ^ 0x77u) * 9.f);
        const auto point = moveMouthPoint(roots[n % 3], ctx.basis, side, 1.f + q * 5.f, rise);
        const MouthColor color = q < .35f ? mouthMixColor(emberHot, emberOrange, q / .35f)
                                         : mouthMixColor(emberOrange, emberCool, (q - .35f) / .65f);
        demonMouthBlock(ctx, point, mouthMix(1.8f, .7f, q), 1.2f, color,
                        (1.f - q) * .95f, mouthMix(.95f, .12f, q));
    }

    const float flameCycle = mouthFract(now * .82f + mouthRandom(ctx.seed ^ 0x317u));
    if (flameCycle >= .24f)
        return;

    const float strength = std::sin(flameCycle / .24f * doomPi);
    const float side = std::sin(now * 5.f) * 1.8f;
    for (int n = 0; n < 4; ++n)
    {
        const float h = float(n) / 3.f;
        const auto point = moveMouthPoint(center, ctx.basis, side * h, 1.4f + h * 2.f,
                                          1.f + h * 5.5f * strength);
        demonMouthBlock(ctx, point, mouthMix(2.5f, .85f, h), 1.45f,
                        mouthMixColor(emberHot, emberOrange, h), strength * (1.f - h * .35f), .85f);
    }
}

void drawDemonImmersion(const mobj_t& actor, int lump, Image& sourceImage,
                        const Image& renderedImage, const sector_t* sector,
                        const Uniforms& camera, float fraction, float x, float y,
                        float left, float right, float top, float bottom, float rx, float ry, bool flipped)
{
    if (!sector || demonImmersionActors >= maxDemonImmersionActors ||
        demonImmersionBlocks >= maxDemonImmersionBlocks)
        return;

    doom_mouth::Effect effect{};
    if (!demonMouthEffect(actor, effect) || lump < 0 || lump >= numlumps ||
        sourceImage.width <= 0 || sourceImage.height <= 0 ||
        renderedImage.width != sourceImage.width || renderedImage.height != sourceImage.height ||
        top <= bottom || right <= left)
        return;

    const float dx = camera.eye[0] - x;
    const float dy = camera.eye[1] - y;
    const float distanceSquared = dx * dx + dy * dy;
    if (distanceSquared > demonImmersionRange * demonImmersionRange)
        return;

    float distanceFade = 1.f;
    if (effect != doom_mouth::Effect::Vapor)
        distanceFade = nearbyDemonFade({x, y, units(actor.z) + units(actor.height) * .5f});
    if (distanceSquared > demonImmersionFadeStart * demonImmersionFadeStart)
        distanceFade *= 1.f - mouthSmooth((std::sqrt(distanceSquared) - demonImmersionFadeStart) /
                                         (demonImmersionRange - demonImmersionFadeStart));
    if (distanceFade <= .035f)
        return;

    if (sourceImage.demonMouthEntry == -2)
    {
        char name[9]{};
        std::memcpy(name, lumpinfo[lump].name, 8);
        sourceImage.demonMouthEntry = doom_mouth::findStockMouth(
            name, sourceImage.width, sourceImage.height, sourceImage.pixels.data(), sourceImage.pixels.size());
    }

    const int entry = sourceImage.demonMouthEntry;
    if (entry < 0 || entry >= doom_mouth::stockMouthCount)
        return;
    const auto& mouth = doom_mouth::stockMouths[entry];
    if (mouth.effect != effect)
        return;

    // Face the normal toward the viewer while retaining the sprite's right axis.
    const float facing = -ry * dx + rx * dy < 0.f ? -1.f : 1.f;
    const MouthBasis basis{rx, ry, -ry * facing, rx * facing};
    const auto position = [&](const doom_mouth::Anchor& anchor)
    {
        const float u = (anchor.x + .5f) / float(sourceImage.width);
        const float v = (anchor.y + .5f) / float(sourceImage.height);
        return moveMouthPoint({x, y, mouthMix(top, bottom, v)}, basis,
                              mouthMix(left, right, flipped ? 1.f - u : u), mouthDepthBias, 0.f);
    };

    const auto center = position(mouth.center);
    const auto illumination = spriteIllumination(spriteLightingAt(center.x, center.y, center.z, sector), camera);
    const DemonMouthContext ctx{camera, basis, illumination, floorZ(sector), ceilZ(sector),
                                distanceFade, mouthActorSeed(actor)};
    ++demonImmersionActors;

    switch (effect)
    {
        case doom_mouth::Effect::Saliva:
            drawCacoSaliva(actor, ctx, renderedImage, mouth, position);
            break;
        case doom_mouth::Effect::Vapor:
            drawCacoAttackVapor(ctx, center, actor, fraction);
            break;
        case doom_mouth::Effect::Embers:
            drawPainMouthEmbers(ctx, position(mouth.left), center, position(mouth.right), gameSeconds());
            break;
    }
}

}

void forgetDemonSaliva(const mobj_t* actor)
{
    if (actor->type == MT_HEAD && !cacoSaliva.empty())
        cacoSaliva.erase(actor);
}
