namespace {

constexpr int maxDemonImmersionActors = 24;
constexpr int maxDemonImmersionBlocks = 512;
constexpr float demonImmersionRange = 768.f;
constexpr float demonImmersionFadeStart = 512.f;
constexpr float mouthDepthBias = .85f;

int demonImmersionActors = 0;
int demonImmersionBlocks = 0;

using MouthColor = std::array<float, 3>;

struct MouthPoint {
    float x, y, z;
};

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

void resetDemonImmersionFrame()
{
    demonImmersionActors = 0;
    demonImmersionBlocks = 0;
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

void drawCacoSalivaStrand(const DemonMouthContext& ctx, const MouthPoint& root,
                          float now, int strand)
{
    const uint32_t seed = ctx.seed ^ uint32_t(strand + 1) * 0xa341316cu;
    const float speed = .38f + mouthRandom(seed) * .18f;
    const float cycle = mouthFract(now * speed + mouthRandom(seed ^ 0x91u));
    if (cycle > .94f)
        return;

    constexpr MouthColor deepBlue{.07f, .13f, .38f};
    constexpr MouthColor wetBlue{.17f, .31f, .73f};
    constexpr MouthColor highlight{.36f, .52f, .93f};
    const float maxLength = 18.f + mouthRandom(seed ^ 0x19u) * 5.f;
    float length = 2.5f + maxLength * mouthSmooth(cycle / .55f);

    if (cycle > .72f)
        length *= mouthMix(1.f, .12f, mouthSmooth((cycle - .72f) / .14f));

    const int segments = std::clamp(int(std::ceil(length / 1.9f)), 2, 12);
    for (int n = 0; n < segments; ++n)
    {
        const float q = float(n) / float(segments - 1);
        const float sway = std::sin(now * 2.1f + float(strand) * 2.3f + q * 3.f) * q * 1.25f;
        const float width = mouthMix(1.75f, .65f, q);
        MouthColor color = mouthMixColor(wetBlue, deepBlue, q);
        if ((n + strand) % 4 == 0 && q < .85f)
            color = mouthMixColor(color, highlight, .28f);

        const auto point = moveMouthPoint(root, ctx.basis, sway, .25f + .65f * q, -length * q);
        demonMouthBlock(ctx, point, width, 1.65f, color, .95f);
    }

    // Approximate the released droplet relative to the current mouth.
    if (cycle > .72f && cycle < .94f)
    {
        const float q = (cycle - .72f) / .22f;
        const float down = 8.f + maxLength * .72f + 24.f * q * q;
        const auto drop = moveMouthPoint(root, ctx.basis, std::sin(now * 2.f + strand) * 1.4f,
                                         1.f + q, -down);
        demonMouthBlock(ctx, drop, 1.65f * (1.f - .3f * q), 1.45f, wetBlue, 1.f - q * .65f);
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
    if (!settings.accelerated || camera.effects[2] != 0 || !sector ||
        demonImmersionActors >= maxDemonImmersionActors ||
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

    const float distanceFade = 1.f - mouthSmooth((std::sqrt(distanceSquared) - demonImmersionFadeStart) /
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
        {
            const float now = gameSeconds();
            drawCacoSalivaStrand(ctx, position(mouth.left), now, 0);
            if (mouthRandom(ctx.seed ^ 0x871u) > .22f)
                drawCacoSalivaStrand(ctx, position(mouth.right), now, 1);
            break;
        }
        case doom_mouth::Effect::Vapor:
            drawCacoAttackVapor(ctx, center, actor, fraction);
            break;
        case doom_mouth::Effect::Embers:
            drawPainMouthEmbers(ctx, position(mouth.left), center, position(mouth.right), gameSeconds());
            break;
    }
}

}
