#include "video_player.h"
#include <orbis/Sysmodule.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct SceAvPlayerImpl *SceAvPlayerHandle;
typedef enum { NEXUS_AV_SOURCE_FILE=1, NEXUS_AV_SOURCE_HLS=8 } NexusAvSourceType;
typedef enum { NEXUS_AV_DBG_NONE=0 } NexusAvDebugLevel;

typedef void *(*NexusAvAllocate)(void *,uint32_t,uint32_t);
typedef void (*NexusAvDeallocate)(void *,void *);
typedef struct {
    void *objectPointer;
    NexusAvAllocate allocate;
    NexusAvDeallocate deallocate;
    NexusAvAllocate allocateTexture;
    NexusAvDeallocate deallocateTexture;
} NexusAvMemAllocator;
typedef struct {
    void *objectPointer;
    void *open;
    void *close;
    void *readOffset;
    void *size;
} NexusAvFileReplacement;
typedef struct {
    void *objectPointer;
    void *eventCallback;
} NexusAvEventReplacement;
typedef struct {
    NexusAvMemAllocator memoryReplacement;
    NexusAvFileReplacement fileReplacement;
    NexusAvEventReplacement eventReplacement;
    NexusAvDebugLevel debugLevel;
    uint32_t basePriority;
    int32_t numOutputVideoFrameBuffers;
    int32_t autoStart;
    uint8_t reserved[3];
    const char *defaultLanguage;
} NexusAvInitData;

typedef struct {
    uint32_t width;
    uint32_t height;
    float aspectRatio;
    uint8_t languageCode[4];
    uint32_t framerate;
    uint32_t cropLeftOffset;
    uint32_t cropRightOffset;
    uint32_t cropTopOffset;
    uint32_t cropBottomOffset;
    uint32_t pitch;
    uint8_t lumaBitDepth;
    uint8_t chromaBitDepth;
    uint8_t videoFullRangeFlag;
    uint8_t reserved1[37];
} NexusAvVideoEx;
typedef union {
    uint8_t reserved1[80];
    NexusAvVideoEx video;
} NexusAvStreamDetailsEx;
typedef struct {
    void *pData;
    uint8_t reserved[4];
    uint64_t timeStamp;
    NexusAvStreamDetailsEx details;
} NexusAvFrameInfoEx;

extern SceAvPlayerHandle sceAvPlayerInit(NexusAvInitData *data);
extern int32_t sceAvPlayerAddSource(SceAvPlayerHandle handle,const char *filename);
extern int32_t sceAvPlayerAddSourceEx(SceAvPlayerHandle handle,NexusAvSourceType type,
                                      const char *filename);
extern int32_t sceAvPlayerClose(SceAvPlayerHandle handle);
extern int32_t sceAvPlayerPause(SceAvPlayerHandle handle);
extern int32_t sceAvPlayerResume(SceAvPlayerHandle handle);
extern int32_t sceAvPlayerStop(SceAvPlayerHandle handle);
extern uint8_t sceAvPlayerIsActive(SceAvPlayerHandle handle);
extern int32_t sceAvPlayerGetVideoDataEx(SceAvPlayerHandle handle,NexusAvFrameInfoEx *frame);

static SceAvPlayerHandle g_player=NULL;
static SDL_Texture *g_video_texture=NULL;
static uint32_t *g_argb=NULL;
static int g_width=0,g_height=0,g_texture_width=0,g_texture_height=0;
static int g_has_frame=0,g_paused=0,g_module_loaded=0;

static void *av_allocate(void *arg,uint32_t alignment,uint32_t size) {
    void *ptr=NULL;
    size_t alloc_size;
    (void)arg;
    if (alignment<sizeof(void *)) alignment=sizeof(void *);
    if ((alignment&(alignment-1))!=0) {
        uint32_t p=(uint32_t)sizeof(void *);
        while (p<alignment && p<65536) p<<=1;
        alignment=p;
    }
    alloc_size=((size_t)size+(size_t)alignment-1)&~((size_t)alignment-1);
    if (posix_memalign(&ptr,alignment,alloc_size)!=0) return NULL;
    return ptr;
}
static void av_deallocate(void *arg,void *ptr) { (void)arg; free(ptr); }

void nexus_video_stop(void) {
    if (g_player) {
        sceAvPlayerStop(g_player);
        sceAvPlayerClose(g_player);
        g_player=NULL;
    }
    if (g_video_texture) {
        SDL_DestroyTexture(g_video_texture);
        g_video_texture=NULL;
    }
    free(g_argb); g_argb=NULL;
    g_width=0; g_height=0; g_texture_width=0; g_texture_height=0;
    g_has_frame=0; g_paused=0;
}

int nexus_video_open(const char *url,char *error,size_t error_cap) {
    NexusAvInitData init;
    int32_t rc;
    if (!url || (strncmp(url,"http://",7)!=0 && strncmp(url,"https://",8)!=0)) {
        if (error && error_cap) snprintf(error,error_cap,"URL de stream invalida");
        return 0;
    }
    nexus_video_stop();
    if (!g_module_loaded) {
        rc=sceSysmoduleLoadModule(ORBIS_SYSMODULE_AV_PLAYER);
        if (rc<0) {
            if (error && error_cap) snprintf(error,error_cap,
                "Nao foi possivel carregar libSceAvPlayer (0x%X)",(unsigned int)rc);
            return 0;
        }
        g_module_loaded=1;
    }
    memset(&init,0,sizeof(init));
    init.memoryReplacement.allocate=av_allocate;
    init.memoryReplacement.deallocate=av_deallocate;
    init.memoryReplacement.allocateTexture=av_allocate;
    init.memoryReplacement.deallocateTexture=av_deallocate;
    init.debugLevel=NEXUS_AV_DBG_NONE;
    init.basePriority=160;
    init.numOutputVideoFrameBuffers=4;
    init.autoStart=1;
    init.defaultLanguage="pt";
    g_player=sceAvPlayerInit(&init);
    if (!g_player) {
        if (error && error_cap) snprintf(error,error_cap,
            "Falha ao inicializar o decodificador do PS4");
        return 0;
    }
    if (strstr(url,".m3u8")!=NULL)
        rc=sceAvPlayerAddSourceEx(g_player,NEXUS_AV_SOURCE_HLS,url);
    else
        rc=sceAvPlayerAddSource(g_player,url);
    if (rc<0) {
        if (error && error_cap) snprintf(error,error_cap,
            "O PS4 recusou a fonte de video (0x%X)",(unsigned int)rc);
        nexus_video_stop();
        return 0;
    }
    if (error && error_cap) error[0]='\0';
    return 1;
}

static int nv12_to_argb(const uint8_t *yplane,const uint8_t *uvplane,
                        int width,int height,int pitch) {
    if (width!=g_width || height!=g_height) {
        uint32_t *pixels=(uint32_t *)realloc(g_argb,
            (size_t)width*(size_t)height*sizeof(uint32_t));
        if (!pixels) return 0;
        g_argb=pixels; g_width=width; g_height=height;
    }
    for (int y=0;y<height;y++) {
        const uint8_t *yr=yplane+(size_t)y*pitch;
        const uint8_t *uv=uvplane+(size_t)(y>>1)*pitch;
        uint32_t *dst=g_argb+(size_t)y*width;
        for (int x=0;x<width;x++) {
            int Y=yr[x], U=uv[x&~1]-128, V=uv[(x&~1)+1]-128;
            int c=Y-16;
            int r=(298*c+409*V+128)>>8;
            int g=(298*c-100*U-208*V+128)>>8;
            int b=(298*c+516*U+128)>>8;
            if(r<0)r=0;else if(r>255)r=255;
            if(g<0)g=0;else if(g>255)g=255;
            if(b<0)b=0;else if(b>255)b=255;
            dst[x]=0xFF000000u|((uint32_t)r<<16)|((uint32_t)g<<8)|(uint32_t)b;
        }
    }
    return 1;
}

int nexus_video_render(SDL_Renderer *renderer) {
    if (!renderer || !g_player) return 0;
    if (sceAvPlayerIsActive(g_player)) {
        NexusAvFrameInfoEx frame;
        memset(&frame,0,sizeof(frame));
        if (sceAvPlayerGetVideoDataEx(g_player,&frame)==0 && frame.pData) {
            int w=(int)frame.details.video.width;
            int h=(int)frame.details.video.height;
            int pitch=(int)frame.details.video.pitch;
            if (pitch<=0) pitch=w;
            if (w>0 && h>0 && w<=3840 && h<=2160 && pitch>=w &&
                nv12_to_argb((const uint8_t *)frame.pData,
                             (const uint8_t *)frame.pData+(size_t)pitch*h,
                             w,h,pitch)) {
                if (!g_video_texture || w!=g_texture_width || h!=g_texture_height) {
                    if (g_video_texture) SDL_DestroyTexture(g_video_texture);
                    g_video_texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,
                                                       SDL_TEXTUREACCESS_STREAMING,w,h);
                    g_texture_width=w; g_texture_height=h;
                }
                if (g_video_texture && g_argb) {
                    SDL_UpdateTexture(g_video_texture,NULL,g_argb,w*(int)sizeof(uint32_t));
                    g_has_frame=1;
                }
            }
        }
    }
    if (g_video_texture && g_has_frame) {
        SDL_Rect target={0,0,1920,1080};
        SDL_RenderCopy(renderer,g_video_texture,NULL,&target);
    }
    return g_has_frame;
}

void nexus_video_toggle_pause(void) {
    if (!g_player) return;
    if (g_paused) { sceAvPlayerResume(g_player); g_paused=0; }
    else { sceAvPlayerPause(g_player); g_paused=1; }
}
