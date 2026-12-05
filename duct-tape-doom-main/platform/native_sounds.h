#ifndef HELLFORGE_NATIVE_SOUNDS_H
#define HELLFORGE_NATIVE_SOUNDS_H
#ifdef __cplusplus
extern "C" {
#endif
/* Game-thread-owned cache. Views remain valid until NativeSounds_Clear, which
   must be called after stopping/destroying the mixer. */
enum { HF_SOUND_PLASMA_LOOP, HF_SOUND_PLASMA_FIRING, HF_SOUND_PROTON_READY, HF_SOUND_PROTON_WAITING, HF_SOUND_PROTON_ACTIVATED, HF_SOUND_PROTON_FINISHED, HF_SOUND_PROTON_ARMING, HF_SOUND_PLASMA_IDLE, HF_SOUND_COUNT };
typedef struct {
    const float *pcm;
    int frames, rate, channels;
} hf_sound_view;
void NativeSounds_Init(void);
int NativeSounds_Get(int id, hf_sound_view *out);
void NativeSounds_Clear(void);
#ifdef __cplusplus
}
#endif
#endif
