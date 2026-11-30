#include "poster_image.h"
#include "stremio_auth.h"

#include <stdlib.h>
#include <stdint.h>

#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_FAILURE_STRINGS
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define POSTER_DOWNLOAD_LIMIT (512 * 1024)

SDL_Texture *nexus_load_poster(SDL_Renderer *renderer, const char *url) {
    unsigned char *download = NULL;
    unsigned char *pixels = NULL;
    size_t downloaded = 0;
    int width = 0, height = 0, channels = 0;
    SDL_Surface *surface = NULL;
    SDL_Texture *texture = NULL;

    if (!renderer || !url || !(url[0] == 'h' && url[1] == 't' && url[2] == 't' && url[3] == 'p'))
        return NULL;

    download = (unsigned char *)malloc(POSTER_DOWNLOAD_LIMIT);
    if (!download) return NULL;

    if (!stremio_http_download(url, download, POSTER_DOWNLOAD_LIMIT, &downloaded) ||
        downloaded == 0 || downloaded > POSTER_DOWNLOAD_LIMIT) {
        free(download);
        return NULL;
    }

    pixels = stbi_load_from_memory(download, (int)downloaded,
                                   &width, &height, &channels, 4);
    free(download);

    if (!pixels || width <= 0 || height <= 0 || width > 4096 || height > 4096) {
        if (pixels) stbi_image_free(pixels);
        return NULL;
    }

    surface = SDL_CreateRGBSurfaceWithFormatFrom(pixels, width, height, 32,
                                                 width * 4, SDL_PIXELFORMAT_RGBA32);
    if (surface) {
        texture = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_FreeSurface(surface);
    }
    stbi_image_free(pixels);
    if (texture) SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    return texture;
}
