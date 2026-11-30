#ifndef NEXUS_POSTER_IMAGE_H
#define NEXUS_POSTER_IMAGE_H
#include <SDL2/SDL.h>
typedef struct NexusPosterPixels {
    unsigned char *pixels;
    int width;
    int height;
} NexusPosterPixels;
int nexus_download_poster(const char *url, NexusPosterPixels *out);
SDL_Texture *nexus_create_poster_texture(SDL_Renderer *renderer,
                                         const NexusPosterPixels *image);
void nexus_free_poster_pixels(NexusPosterPixels *image);
SDL_Texture *nexus_load_poster(SDL_Renderer *renderer, const char *url);
#endif
