/* Startup-only OGG override reader. Returned malloc buffer is caller-owned. */
#ifndef HF_LIVING_ACOUSTICS_OGG_H
#define HF_LIVING_ACOUSTICS_OGG_H
#ifdef __cplusplus
extern "C" {
#endif
unsigned char *LivingAcoustics_ReadOgg(const char *path,int *length);
#ifdef __cplusplus
}
#endif
#endif
