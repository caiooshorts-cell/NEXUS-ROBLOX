#include "poster_image.h"
#include "stremio_auth.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_FAILURE_STRINGS
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define POSTER_DOWNLOAD_LIMIT (512 * 1024)

int nexus_download_poster(const char *url, NexusPosterPixels *out) {
    unsigned char *download = NULL;
    size_t downloaded = 0;
    int width = 0, height = 0, channels = 0;
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!url || strncmp(url, "https://", 8) != 0) return 0;
    download = (unsigned char *)malloc(POSTER_DOWNLOAD_LIMIT);
    if (!download) return 0;
    if (!stremio_http_download(url, download, POSTER_DOWNLOAD_LIMIT, &downloaded) ||
        downloaded == 0 || downloaded > POSTER_DOWNLOAD_LIMIT) {
        free(download);
        return 0;
    }
    out->pixels = stbi_load_from_memory(download, (int)downloaded,
                                        &width, &height, &channels, 4);
    free(download);
    if (!out->pixels || width <= 0 || height <= 0 ||
        width > 4096 || height > 4096) {
        if (out->pixels) stbi_image_free(out->pixels);
        memset(out, 0, sizeof(*out));
        return 0;
    }
    out->width = width;
    out->height = height;
    return 1;
}

SDL_Texture *nexus_create_poster_texture(SDL_Renderer *renderer,
                                         const NexusPosterPixels *image) {
    SDL_Surface *surface;
    SDL_Texture *texture;
    if (!renderer || !image || !image->pixels ||
        image->width <= 0 || image->height <= 0) return NULL;
    surface = SDL_CreateRGBSurfaceWithFormatFrom(
        image->pixels, image->width, image->height, 32,
        image->width * 4, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return NULL;
    texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
    if (texture) SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    return texture;
}

void nexus_free_poster_pixels(NexusPosterPixels *image) {
    if (!image) return;
    if (image->pixels) stbi_image_free(image->pixels);
    memset(image, 0, sizeof(*image));
}

SDL_Texture *nexus_load_poster(SDL_Renderer *renderer, const char *url) {
    NexusPosterPixels image;
    SDL_Texture *texture;
    if (!nexus_download_poster(url, &image)) return NULL;
    texture = nexus_create_poster_texture(renderer, &image);
    nexus_free_poster_pixels(&image);
    return texture;
}
