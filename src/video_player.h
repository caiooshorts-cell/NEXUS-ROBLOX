#ifndef NEXUS_VIDEO_PLAYER_H
#define NEXUS_VIDEO_PLAYER_H
#include <SDL2/SDL.h>
#include <stddef.h>
int nexus_video_open(const char *url, char *error, size_t error_cap);
int nexus_video_render(SDL_Renderer *renderer);
void nexus_video_toggle_pause(void);
void nexus_video_stop(void);
#endif
