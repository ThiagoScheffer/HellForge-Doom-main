#ifndef DOOM_SPRITE_MOUTH_STOCK_H
#define DOOM_SPRITE_MOUTH_STOCK_H

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace doom_mouth {

enum class Effect : uint8_t {
    Saliva,
    Vapor,
    Embers
};

struct Anchor {
    float x, y;
};

struct StockMouth {
    const char* name;
    int width, height;
    uint32_t hash;
    Effect effect;
    Anchor left, center, right;
};

// Anchors are in the original, unmirrored patch. PAINB1 and PAINC1 are provisional.
inline constexpr StockMouth stockMouths[] = {
    {"HEADA1", 63, 66, 0x6b3c86efu, Effect::Saliva, {25.f, 47.f}, {31.f, 48.f}, {35.f, 47.f}},
    {"HEADC1", 63, 69, 0x6206e9dau, Effect::Vapor,  {22.f, 45.f}, {31.f, 48.f}, {41.f, 45.f}},
    {"PAINA1", 77, 57, 0xf582df32u, Effect::Embers, {30.f, 37.f}, {38.f, 37.f}, {46.f, 37.f}},
    {"PAINB1", 77, 57, 0xde939feeu, Effect::Embers, {31.f, 37.f}, {39.f, 37.f}, {47.f, 37.f}},
    {"PAINC1", 75, 57, 0x150b9c64u, Effect::Embers, {30.f, 37.f}, {38.f, 37.f}, {46.f, 37.f}},
};
inline constexpr int stockMouthCount = int(sizeof(stockMouths) / sizeof(stockMouths[0]));

inline int findStockMouth(const char* name, int width, int height,
                          const unsigned char* pixels, std::size_t pixelBytes)
{
    if (!name || !pixels || width <= 0 || height <= 0)
        return -1;

    for (int i = 0; i < stockMouthCount; ++i)
    {
        const auto& entry = stockMouths[i];
        if (entry.width != width || entry.height != height || std::strcmp(entry.name, name) != 0)
            continue;

        const std::size_t expected = std::size_t(width) * std::size_t(height) * 2u;
        if (pixelBytes < expected)
            return -1;

        uint32_t hash = 2166136261u;
        for (std::size_t n = 0; n < expected; ++n)
            hash = (hash ^ pixels[n]) * 16777619u;
        return hash == entry.hash ? i : -1;
    }
    return -1;
}

}

#endif
