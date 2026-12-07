#ifndef HF_GLASS_AUDIO_PALETTE_H
#define HF_GLASS_AUDIO_PALETTE_H
#ifdef __cplusplus
extern "C" {
#endif
/* Startup only, after MadeBank_Build and before opening the mixer stream.
 * The installer takes ownership of PCM only on success. */
typedef int (*hf_glass_install_fn)(int kind,int slot,unsigned char *data,int length,int rate);
void GlassSounds_LoadEmbedded(hf_glass_install_fn install);
#ifdef __cplusplus
}
#endif
#endif
