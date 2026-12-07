/* Included once by mod_audio.cpp, which is already used by the native mixer.
 * Kept independent of the optional Plasma/Proton native sound bank. */
#include "audio_palette.h"
#include "audio_pcm.h"
#include "../audio/impact_synth.h"
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <memory>

namespace {
struct GlassSoundAsset { int kind,variant; const unsigned char *data; size_t bytes; const char *name; };
#include <glass_sounds_data.inc>
struct GlassEvent { int kind; const char *name; };
constexpr GlassEvent glassEvents[] = {
    {IMPACT_GLASS_IMPACT,"impact"}, {IMPACT_GLASS_CRACK,"crack"},
    {IMPACT_GLASS_SHATTER,"shatter"}, {IMPACT_GLASS_BREAK,"break"},
    {IMPACT_GLASS_BIG,"big break"}, {IMPACT_GLASS_FRACTURE,"fracture"},
    {IMPACT_GLASS_FRACTURE_BIG,"big fracture"}, {IMPACT_GLASS_EXPLOSION,"explosion"},
    {IMPACT_GLASS_MELT,"melt"}, {IMPACT_GLASS_TINKLE,"debris"}
};
}
extern "C" void GlassSounds_LoadEmbedded(hf_glass_install_fn install) {
    if (!install) return;
    unsigned loaded[IMPACT_KINDS] = {};
    unsigned accepted = 0, rejected = 0;
    for (const auto &asset : glassSoundAssets) {
        if (asset.kind < 0) break;
        try {
            if (asset.kind >= IMPACT_KINDS || asset.variant < 0 || asset.variant >= 6 ||
                !asset.data || asset.bytes < 8 || asset.bytes > 8u*1024u*1024u)
                throw std::runtime_error("invalid embedded entry");
            auto pcm = doommod::decodeAudio(std::vector<std::uint8_t>(asset.data, asset.data + asset.bytes));
            int length = 0;
            std::unique_ptr<unsigned char,decltype(&std::free)> data(hfglass::convert(pcm,&length),std::free);
            if (!data || !install(asset.kind,asset.variant,data.get(),length,22050))
                throw std::runtime_error("invalid or unsupported glass PCM");
            data.release();
            loaded[asset.kind] |= 1u << asset.variant;
            ++accepted;
            std::fprintf(stderr,"Glass palette: %s (event %d, slot %d)\n",asset.name,asset.kind,asset.variant+1);
        } catch (const std::exception &e) {
            ++rejected;
            std::fprintf(stderr,"Glass palette rejected %s: %s\n",asset.name?asset.name:"(unnamed)",e.what());
        }
    }
    for (const auto &event : glassEvents) {
        unsigned mask = loaded[event.kind], count = 0;
        for (; mask; mask >>= 1) count += mask & 1u;
        if (count) std::fprintf(stderr,"Glass palette [%s]: %u recorded variation(s), recorded only\n",event.name,count);
        else std::fprintf(stderr,"Glass palette [%s]: synthesized fallback\n",event.name);
    }
    std::fprintf(stderr,"Glass palette: %u registered, %u rejected (event entries)\n",accepted,rejected);
}
