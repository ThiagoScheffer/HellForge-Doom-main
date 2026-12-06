#include "native_sounds.h"
#include "mod_audio.h"
#include "hellforge_sounds_data.inc"
#include "glass/audio_pcm.h"
extern "C" {
#include "audio/made_bank.h"
#include "audio/impact_synth.h"
}
struct GlassSoundAsset {int kind,variant;const unsigned char *data;size_t bytes;const char *name;};
#include "glass_sounds_data.inc"
#include <array>
#include <cstdio>
#include <exception>

namespace {
std::array<doommod::Audio, HF_SOUND_COUNT> sounds;
bool initialized = false;
void load(int id, const unsigned char *data, size_t size, const char *name) {
    try {
        sounds[id] = doommod::decodeAudio(std::vector<std::uint8_t>(data, data + size));
    } catch (const std::exception &e) {
        std::fprintf(stderr, "Native sound %s: %s\n", name, e.what());
    }
}
}
extern "C" void NativeSounds_Init(void) {
    if (initialized) return;
    initialized = true;
    // MadeBank_Build has already created synthesized fallbacks. Only valid
    // recorded variations replace them; no allocations in combat playback.
    for(const auto &asset:glassSoundAssets){
        if(asset.kind<0)break;
        try {
            auto pcm=doommod::decodeAudio(std::vector<std::uint8_t>(asset.data,asset.data+asset.bytes));
            int length=0;auto *data=hfglass::convert(pcm,&length);
            if(data&&!MadeBank_ReplaceImpact(asset.kind,asset.variant,data,length,22050))std::free(data);
            else if(data)std::fprintf(stderr,"Glass palette: %s\n",asset.name);
        } catch(const std::exception&e){std::fprintf(stderr,"Glass palette %s: %s; synthesized fallback\n",asset.name,e.what());}
    }
    load(HF_SOUND_PLASMA_IDLE, PlasmaIdleLoop, sizeof PlasmaIdleLoop, "PlasmaIdleLoop");
    load(HF_SOUND_PLASMA_LOOP, PlasmaChargeLoop, sizeof PlasmaChargeLoop, "PlasmaChargeLoop");
    load(HF_SOUND_PLASMA_FIRING, PlasmaChargeFiring, sizeof PlasmaChargeFiring, "PlasmaChargeFiring");
    load(HF_SOUND_PROTON_ARMING, ProtonTrapArming, sizeof ProtonTrapArming, "ProtonTrapArming");
    load(HF_SOUND_PROTON_READY, ProtonTrapReady, sizeof ProtonTrapReady, "ProtonTrapReady");
    load(HF_SOUND_PROTON_WAITING, ProtonTrapWaiting, sizeof ProtonTrapWaiting, "ProtonTrapWaiting");
    load(HF_SOUND_PROTON_ACTIVATED, ProtonTrapActivated, sizeof ProtonTrapActivated, "ProtonTrapActivated");
    load(HF_SOUND_PROTON_FINISHED, ProtonTrapFinished, sizeof ProtonTrapFinished, "ProtonTrapFinished");
}
extern "C" int NativeSounds_Get(int id, hf_sound_view *out) {
    if (!out) return 0;
    *out = {};
    if (id < 0 || id >= HF_SOUND_COUNT) return 0;
    const auto &s = sounds[id];
    if (s.pcm.empty() || s.channels < 1 || s.channels > 2 || s.rate <= 0) return 0;
    *out = {s.pcm.data(), s.frames(), s.rate, s.channels};
    return 1;
}
extern "C" void NativeSounds_Clear(void) {
    for (auto &s : sounds) s = {};
    initialized = false;
}
