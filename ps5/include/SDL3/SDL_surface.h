#ifndef FEFW_PS5_SDL3_SURFACE_H
#define FEFW_PS5_SDL3_SURFACE_H
#include <SDL3/SDL.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct SDL_Surface {
    Uint32 flags;
    Uint32 format;
    int w, h;
    int pitch;
    void *pixels;
} SDL_Surface;
static inline SDL_Surface *SDL_CreateSurfaceFrom(int w, int h, Uint32 fmt, void *pixels, int pitch) {
    (void)w; (void)h; (void)fmt; (void)pixels; (void)pitch;
    return NULL;
}
static inline void SDL_DestroySurface(SDL_Surface *s) { (void)s; }
static inline bool SDL_SaveBMP(SDL_Surface *s, const char *file) { (void)s; (void)file; return false; }
static inline bool SDL_SaveBMP_IO(SDL_Surface *s, void *io, bool closeio) { (void)s; (void)io; (void)closeio; return false; }
static inline bool SDL_SavePNG(SDL_Surface *s, const char *file) { (void)s; (void)file; return false; }
static inline bool SDL_SavePNG_IO(SDL_Surface *s, void *io, bool closeio) { (void)s; (void)io; (void)closeio; return false; }
static inline SDL_Surface *SDL_LoadPNG(const char *file) { (void)file; return NULL; }
static inline SDL_Surface *SDL_LoadPNG_IO(void *io, bool closeio) { (void)io; (void)closeio; return NULL; }
static inline SDL_Surface *SDL_ConvertSurface(SDL_Surface *s, Uint32 fmt) { (void)s; (void)fmt; return NULL; }
#ifdef __cplusplus
}
#endif
#endif
