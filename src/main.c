#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <orbis/libkernel.h>
#include <SDL2/SDL.h>

#include "stremio_auth.h"
#include "stremio_catalog.h"
#include "poster_image.h"
#include "qrcodegen.h"
#include "font_atlas.h"
#include "video_player.h"

#define SCREEN_W 1920
#define SCREEN_H 1080
#define HOME_ROWS_VISIBLE 3
#define HOME_CARDS_VISIBLE 5
#define HOME_CARD_W 300
#define HOME_CARD_H 168
#define HOME_CARD_GAP 22
#define HOME_FIRST_X 80
#define HOME_FIRST_Y 290

enum { PAGE_HOME=0, PAGE_LOGIN=1, PAGE_ERROR=2, PAGE_DETAILS=3, PAGE_PLAYER=4 };
enum { PAD_CROSS=0, PAD_CIRCLE=1, PAD_OPTIONS=9,
       PAD_UP=13, PAD_DOWN=14, PAD_LEFT=15, PAD_RIGHT=16 };

static SDL_Texture *font_atlas = NULL;
#define FONT_ATLAS_COLS 16
#define FONT_CELL_W 24
#define FONT_CELL_H 32
#define FONT_FIRST_CHAR 32


static const char *CATEGORY_NAMES[NEXUS_CATALOG_COUNT] = {
    "ACAO", "AVENTURA", "ANIMACAO", "BIOGRAFIA", "COMEDIA",
    "CRIME", "DOCUMENTARIOS", "DRAMA", "FAMILIA", "FANTASIA",
    "HISTORIA", "TERROR", "MISTERIO", "ROMANCE", "FICCAO CIENTIFICA",
    "ESPORTES", "SUSPENSE", "GUERRA", "FAROESTE", "REALITY SHOWS",
    "TALK SHOWS", "GAME SHOWS", "LANCAMENTOS", "EM ALTA FILMES",
    "EM ALTA SERIES", "MELHORES SERIES", "MELHORES FILMES", "TV", "FUTEBOL"
};

static NexusCatalog catalogs[NEXUS_CATALOG_COUNT];
static SDL_Texture *poster_textures[NEXUS_CATALOG_COUNT][NEXUS_CATALOG_ITEMS];
static int catalog_loaded[NEXUS_CATALOG_COUNT];
static const int SHELF_ORDER[NEXUS_CATALOG_COUNT] = {
    NEXUS_CAT_TOP_MOVIES, NEXUS_CAT_POPULAR_MOVIES,
    NEXUS_CAT_TOP_SERIES, NEXUS_CAT_POPULAR_SERIES,
    NEXUS_CAT_RELEASES, NEXUS_CAT_ACTION, NEXUS_CAT_ADVENTURE,
    NEXUS_CAT_ANIMATION, NEXUS_CAT_COMEDY, NEXUS_CAT_CRIME,
    NEXUS_CAT_DOCUMENTARY, NEXUS_CAT_DRAMA, NEXUS_CAT_FAMILY,
    NEXUS_CAT_FANTASY, NEXUS_CAT_HISTORY, NEXUS_CAT_HORROR,
    NEXUS_CAT_MYSTERY, NEXUS_CAT_ROMANCE, NEXUS_CAT_SCI_FI,
    NEXUS_CAT_SPORT, NEXUS_CAT_THRILLER, NEXUS_CAT_WAR,
    NEXUS_CAT_WESTERN, NEXUS_CAT_REALITY_TV, NEXUS_CAT_TALK_SHOW,
    NEXUS_CAT_GAME_SHOW, NEXUS_CAT_TV, NEXUS_CAT_FOOTBALL
};
static int active_row = 0;
static int active_category = NEXUS_CAT_TOP_MOVIES;
static int selected_item = 0;
static uint8_t poster_attempted[NEXUS_CATALOG_COUNT][NEXUS_CATALOG_ITEMS];
enum { IO_NONE=0, IO_CATALOG=1, IO_POSTER=2, IO_STREAM=3, IO_SYNC=4 };
typedef struct NexusIoJob {
    int task;
    int category;
    int item;
    char url[512];
    NexusCatalogItem media;
} NexusIoJob;
static SDL_Thread *io_thread = NULL;
static SDL_atomic_t io_done;
static int io_task = IO_NONE;
static int io_category = -1;
static int io_item = -1;
static int io_count = 0;
static int io_poster_ok = 0;
static NexusCatalog io_catalog_result;
static NexusPosterPixels io_poster_result;
static char io_error[STREMIO_ERROR_MAX];
static int io_stream_ok=0;
static char io_stream_url[1536];
static int io_sync_ok=0;
static int play_pending=0;
static int app_page = PAGE_HOME;
static int network_started = 0;
static int addon_count = 0;
static int qr_size = 0;
static int show_help = 0;
static SDL_Renderer *g_renderer = NULL;

static char stremio_code[STREMIO_CODE_MAX];
static char stremio_link[STREMIO_LINK_MAX];
static char link_token[STREMIO_TOKEN_MAX];
static char session_key[STREMIO_TOKEN_MAX];
static char user_email[STREMIO_EMAIL_MAX];
static char flow_error[STREMIO_ERROR_MAX];
static char status_text[STREMIO_ERROR_MAX] = "INICIALIZANDO NEXUS STREMIO";

static uint8_t qr_temp[qrcodegen_BUFFER_LEN_MAX];
static uint8_t qr_data[qrcodegen_BUFFER_LEN_MAX];
static uint32_t next_link_poll = 0;
static uint32_t login_started = 0;

static void color(SDL_Renderer *r, uint8_t red, uint8_t green, uint8_t blue) {
    SDL_SetRenderDrawColor(r, red, green, blue, 255);
}

static void rounded(SDL_Renderer *r, int x, int y, int w, int h, int radius) {
    SDL_Rect a = {x + radius, y, w - 2 * radius, h};
    SDL_Rect b = {x, y + radius, w, h - 2 * radius};
    int yy, xx;
    if (w <= 0 || h <= 0) return;
    if (radius * 2 > w) radius = w / 2;
    if (radius * 2 > h) radius = h / 2;
    a.x = x + radius; a.y = y; a.w = w - 2 * radius; a.h = h;
    b.x = x; b.y = y + radius; b.w = w; b.h = h - 2 * radius;
    SDL_RenderFillRect(r, &a);
    SDL_RenderFillRect(r, &b);
    for (yy = 0; yy < radius; ++yy) {
        for (xx = 0; xx < radius; ++xx) {
            int dx = radius - xx - 1, dy = radius - yy - 1;
            if (dx * dx + dy * dy <= radius * radius) {
                SDL_RenderDrawPoint(r, x + xx, y + yy);
                SDL_RenderDrawPoint(r, x + w - 1 - xx, y + yy);
                SDL_RenderDrawPoint(r, x + xx, y + h - 1 - yy);
                SDL_RenderDrawPoint(r, x + w - 1 - xx, y + h - 1 - yy);
            }
        }
    }
}

static void panel(SDL_Renderer *r, int x, int y, int w, int h, int rad,
                  int red, int green, int blue) {
    color(r, (uint8_t)red, (uint8_t)green, (uint8_t)blue);
    rounded(r, x, y, w, h, rad);
}

static void draw_char(SDL_Renderer *r, char input, int x, int y, int scale) {
    unsigned char ch = (unsigned char)input;
    SDL_Rect source, target;
    if (!font_atlas || ch < FONT_FIRST_CHAR || ch > 126) return;
    source.x = ((int)ch - FONT_FIRST_CHAR) % FONT_ATLAS_COLS * FONT_CELL_W;
    source.y = ((int)ch - FONT_FIRST_CHAR) / FONT_ATLAS_COLS * FONT_CELL_H;
    source.w = FONT_CELL_W;
    source.h = FONT_CELL_H;
    target.x = x; target.y = y;
    target.w = 6 * scale; target.h = 9 * scale;
    SDL_RenderCopy(r, font_atlas, &source, &target);
}
static void text(SDL_Renderer *r, const char *s, int x, int y, int scale) {
    int cursor=x;
    Uint8 red=255, green=255, blue=255;
    if (!s) return;
    if (font_atlas) {
        SDL_GetRenderDrawColor(r, &red, &green, &blue, NULL);
        SDL_SetTextureColorMod(font_atlas, red, green, blue);
    }
    for (const char *p=s; *p; ++p) {
        draw_char(r,*p,cursor,y,scale);
        cursor+=6*scale;
    }
}

static void text_limited(SDL_Renderer *r, const char *s, int x, int y,
                         int scale, int max_chars) {
    char temp[160];
    size_t n;
    if (!s) return;
    n=strlen(s);
    if (n>(size_t)max_chars) {
        size_t keep=(size_t)(max_chars > 3 ? max_chars-3 : max_chars);
        if (keep>=sizeof(temp)-3) keep=sizeof(temp)-4;
        memcpy(temp,s,keep);
        if (max_chars>3) memcpy(temp+keep,"...",4);
        else temp[keep]='\0';
        text(r,temp,x,y,scale);
    } else text(r,s,x,y,scale);
}

static void destroy_category_posters(int category) {
    for (int i=0;i<NEXUS_CATALOG_ITEMS;i++) {
        if (poster_textures[category][i]) {
            SDL_DestroyTexture(poster_textures[category][i]);
            poster_textures[category][i]=NULL;
        }
    }
    memset(poster_attempted[category],0,sizeof(poster_attempted[category]));
}

static int visible_start_row(void) {
    int start=active_row>0 ? active_row-1 : 0;
    if (start>NEXUS_CATALOG_COUNT-HOME_ROWS_VISIBLE)
        start=NEXUS_CATALOG_COUNT-HOME_ROWS_VISIBLE;
    if (start<0) start=0;
    return start;
}

static int io_worker(void *opaque) {
    NexusIoJob job;
    memcpy(&job,opaque,sizeof(job));
    free(opaque);
    if (job.task==IO_CATALOG) {
        NexusCatalog *temporary=(NexusCatalog *)calloc(NEXUS_CATALOG_COUNT,sizeof(NexusCatalog));
        memset(&io_catalog_result,0,sizeof(io_catalog_result));
        io_count=0;
        io_error[0]='\0';
        if (temporary) {
            io_count=stremio_catalog_load_category(temporary,job.category,
                                                    io_error,sizeof(io_error));
            io_catalog_result=temporary[job.category];
            free(temporary);
        } else snprintf(io_error,sizeof(io_error),"MEMORIA INSUFICIENTE PARA O CATALOGO");
    } else if (job.task==IO_POSTER) {
        io_poster_ok=nexus_download_poster(job.url,&io_poster_result);
    } else if (job.task==IO_STREAM) {
        io_stream_url[0]='\0';
        io_stream_ok=stremio_catalog_resolve_stream(&job.media,io_stream_url,
                                                    sizeof(io_stream_url),
                                                    io_error,sizeof(io_error));
    } else if (job.task==IO_SYNC) {
        char sync_error[STREMIO_ERROR_MAX];
        int saved_addons=0;
        sync_error[0]='\0';
        io_sync_ok=0;
        if (stremio_load_auth_key(session_key,sizeof(session_key))) {
            if (stremio_network_init() &&
                stremio_fetch_addons(session_key,&saved_addons,sync_error,sizeof(sync_error))) {
                addon_count=saved_addons;
                io_sync_ok=1;
            }
        } else {
            /* Network startup is also kept off the render thread for guest mode. */
            io_sync_ok=stremio_network_init();
        }
    }
    SDL_AtomicSet(&io_done,1);
    return 0;
}

static int start_io_task(int task,int category,int item,const char *url) {
    NexusIoJob *job;
    if (io_thread) return 0;
    job=(NexusIoJob *)calloc(1,sizeof(NexusIoJob));
    if (!job) return 0;
    job->task=task; job->category=category; job->item=item;
    if (url) snprintf(job->url,sizeof(job->url),"%s",url);
    io_task=task; io_category=category; io_item=item;
    io_count=0; io_poster_ok=0; io_stream_ok=0; io_stream_url[0]='\0';
    SDL_AtomicSet(&io_done,0);
    io_thread=SDL_CreateThread(io_worker,"nexus-io",job);
    if (!io_thread) {
        free(job);
        io_task=IO_NONE;
        snprintf(status_text,sizeof(status_text),"NAO FOI POSSIVEL INICIAR A TAREFA DE REDE");
        return 0;
    }
    return 1;
}

static void start_selected_play(void);

static void service_io(void) {
    if (!io_thread || !SDL_AtomicGet(&io_done)) return;
    SDL_WaitThread(io_thread,NULL);
    io_thread=NULL;
    if (io_task==IO_CATALOG && io_category>=0 && io_category<NEXUS_CATALOG_COUNT) {
        catalogs[io_category]=io_catalog_result;
        catalog_loaded[io_category]=1;
        if (io_count>0)
            snprintf(status_text,sizeof(status_text),"%s: %d TITULOS",
                     CATEGORY_NAMES[io_category],io_count);
        else
            snprintf(status_text,sizeof(status_text),"%s",
                     io_error[0] ? io_error : "CATALOGO SEM TITULOS");
    } else if (io_task==IO_POSTER && io_category>=0 &&
               io_category<NEXUS_CATALOG_COUNT && io_item>=0 &&
               io_item<NEXUS_CATALOG_ITEMS) {
        poster_attempted[io_category][io_item]=1;
        if (io_poster_ok && g_renderer)
            poster_textures[io_category][io_item]=
                nexus_create_poster_texture(g_renderer,&io_poster_result);
        nexus_free_poster_pixels(&io_poster_result);
    } else if (io_task==IO_STREAM) {
        if (io_stream_ok) {
            char player_error[STREMIO_ERROR_MAX];
            if (nexus_video_open(io_stream_url,player_error,sizeof(player_error))) {
                app_page=PAGE_PLAYER;
                snprintf(status_text,sizeof(status_text),"REPRODUZINDO FONTE DIRETA");
            } else {
                app_page=PAGE_DETAILS;
                snprintf(status_text,sizeof(status_text),"%s",
                         player_error[0] ? player_error : "NAO FOI POSSIVEL ABRIR O STREAM");
            }
        } else {
            app_page=PAGE_DETAILS;
            snprintf(status_text,sizeof(status_text),"%s",
                     io_error[0] ? io_error : "NENHUM STREAM COMPATIVEL FOI ENCONTRADO");
        }
    } else if (io_task==IO_SYNC) {
        for (int c=0;c<NEXUS_CATALOG_COUNT;c++) {
            catalog_loaded[c]=0;
            destroy_category_posters(c);
        }
        if (io_sync_ok && session_key[0])
            snprintf(status_text,sizeof(status_text),"CONTA STREMIO CONECTADA - %d ADD-ONS",addon_count);
        else
            snprintf(status_text,sizeof(status_text),"PRONTO - BUSCANDO CATALOGOS");
    }
    io_task=IO_NONE; io_category=-1; io_item=-1;
    if (play_pending) {
        play_pending=0;
        start_selected_play();
    }
}

static void schedule_visible_io(void) {
    int first=visible_start_row();
    if (io_thread) return;

    for (int row=first;row<first+HOME_ROWS_VISIBLE;row++) {
        int category=SHELF_ORDER[row];
        if (!catalog_loaded[category]) {
            start_io_task(IO_CATALOG,category,-1,NULL);
            return;
        }
    }
    for (int row=first;row<first+HOME_ROWS_VISIBLE;row++) {
        int category=SHELF_ORDER[row];
        NexusCatalog *catalog=&catalogs[category];
        int begin=0;
        if (category==active_category && selected_item>2) {
            begin=selected_item-2;
            if (begin>catalog->count-HOME_CARDS_VISIBLE)
                begin=catalog->count-HOME_CARDS_VISIBLE;
            if (begin<0) begin=0;
        }
        for (int i=begin;i<catalog->count && i<begin+HOME_CARDS_VISIBLE;i++) {
            const char *url=catalog->items[i].background[0] ?
                            catalog->items[i].background : catalog->items[i].poster;
            if (!poster_attempted[category][i] && !poster_textures[category][i]) {
                poster_attempted[category][i]=1;
                if (url[0]) start_io_task(IO_POSTER,category,i,url);
                return;
            }
        }
    }
}

static void free_all_posters(void) {
    for (int c=0;c<NEXUS_CATALOG_COUNT;c++) destroy_category_posters(c);
}

static void load_catalogs(void) {
    catalog_loaded[active_category]=0;
    memset(&catalogs[active_category],0,sizeof(catalogs[active_category]));
    snprintf(catalogs[active_category].title,sizeof(catalogs[active_category].title),
             "%s",CATEGORY_NAMES[active_category]);
    destroy_category_posters(active_category);
    selected_item=0;
    snprintf(status_text,sizeof(status_text),"ATUALIZANDO %s...",CATEGORY_NAMES[active_category]);
}

static void move_category(int direction) {
    active_row=(active_row+direction+NEXUS_CATALOG_COUNT)%NEXUS_CATALOG_COUNT;
    active_category=SHELF_ORDER[active_row];
    selected_item=0;
    snprintf(status_text,sizeof(status_text),"FILEIRA: %s",CATEGORY_NAMES[active_category]);
}

static void move_item(int direction) {
    int count=catalogs[active_category].count;
    if (count<=0) return;
    selected_item=(selected_item+direction+count)%count;
}

static NexusCatalogItem *current_item(void) {
    if (!catalog_loaded[active_category] || catalogs[active_category].count<=0) return NULL;
    if (selected_item<0 || selected_item>=catalogs[active_category].count) return NULL;
    return &catalogs[active_category].items[selected_item];
}

static void draw_poster_card(SDL_Renderer *r,int category,int index,
                               int slot,int row_y,int selected) {
    int w=selected ? 320 : HOME_CARD_W;
    int h=selected ? 180 : HOME_CARD_H;
    int x=HOME_FIRST_X+slot*(HOME_CARD_W+HOME_CARD_GAP)-(selected ? 10 : 0);
    int y=row_y-(selected ? 7 : 0);
    SDL_Rect image_rect={x+2,y+2,w-4,h-4};
    SDL_Texture *texture=poster_textures[category][index];
    NexusCatalogItem *item=&catalogs[category].items[index];
    panel(r,x,y,w,h,selected ? 13 : 10,22,31,42);
    if (texture) SDL_RenderCopy(r,texture,NULL,&image_rect);
    else {
        color(r,48,66,82);
        { SDL_Rect p={x+3,y+3,w-6,h-6}; SDL_RenderFillRect(r,&p); }
        color(r,130,157,172);
        text_limited(r,item->type,x+16,y+18,2,14);
    }
    panel(r,x,y+h-38,w,38,0,8,13,21);
    color(r,247,250,252);
    text_limited(r,item->name,x+12,y+h-27,2,selected ? 27 : 24);
    if (selected) {
        color(r,255,255,255);
        { SDL_Rect b={x-4,y-4,w+8,h+8}; SDL_RenderDrawRect(r,&b); }
        { SDL_Rect b={x-3,y-3,w+6,h+6}; SDL_RenderDrawRect(r,&b); }
    }
}

static void draw_home(SDL_Renderer *r) {
    NexusCatalogItem *selected=current_item();
    int first=visible_start_row();
    color(r,9,12,17); SDL_RenderClear(r);
    panel(r,0,0,SCREEN_W,96,0,12,14,19);
    color(r,238,241,244); text(r,"NEXUS",58,27,5);
    color(r,229,28,35); text(r,"STREMIO",202,39,2);
    color(r,218,223,227);
    text(r,"INICIO",420,40,2); text(r,"FILMES",520,40,2);
    text(r,"SERIES",620,40,2); text(r,"TV",720,40,2);
    text(r,"FUTEBOL",780,40,2);
    panel(r,1645,20,215,54,10,29,33,39);
    color(r,235,239,242); text(r,"OPTIONS  LOGIN QR",1660,40,1);

    if (selected) {
        color(r,247,249,250); text_limited(r,selected->name,80,122,4,58);
        color(r,185,193,199); text_limited(r,selected->description,82,178,2,130);
        color(r,221,226,230); text(r,"X  ABRIR / PLAY",82,238,2);
    } else {
        color(r,246,248,249); text(r,"DESCUBRA FILMES, SERIES E CANAIS",82,145,3);
        color(r,179,188,195); text(r,"USE O ANALOGICO PARA PERCORRER AS FILEIRAS",82,195,2);
    }

    for (int visible=0;visible<HOME_ROWS_VISIBLE;visible++) {
        int row=first+visible;
        int category=SHELF_ORDER[row];
        int label_y=HOME_FIRST_Y+visible*235;
        int card_y=label_y+30;
        NexusCatalog *catalog=&catalogs[category];
        int start=0;
        if (category==active_category && selected_item>2) {
            start=selected_item-2;
            if (start>catalog->count-HOME_CARDS_VISIBLE)
                start=catalog->count-HOME_CARDS_VISIBLE;
            if (start<0) start=0;
        }
        color(r,category==active_category ? 246 : 180,
                category==active_category ? 248 : 188,
                category==active_category ? 250 : 197);
        text_limited(r,CATEGORY_NAMES[category],HOME_FIRST_X,label_y,2,46);

        if (!catalog_loaded[category]) {
            color(r,112,124,134); text(r,"CARREGANDO FILEIRA...",HOME_FIRST_X,label_y+82,2);
            for (int p=0;p<HOME_CARDS_VISIBLE;p++)
                panel(r,HOME_FIRST_X+p*(HOME_CARD_W+HOME_CARD_GAP),card_y,
                      HOME_CARD_W,HOME_CARD_H,10,24,29,35);
        } else if (catalog->count<=0) {
            color(r,132,143,152);
            text_limited(r,category==NEXUS_CAT_TV ?
                         "SEM CANAIS - INSTALE ADD-ONS DE TV" :
                         category==NEXUS_CAT_FOOTBALL ?
                         "SEM CATALOGO DE FUTEBOL NOS ADD-ONS" :
                         "NENHUM TITULO DISPONIVEL NESTA FILEIRA",
                         HOME_FIRST_X,label_y+82,2,72);
        } else {
            for (int slot=0;slot<HOME_CARDS_VISIBLE;slot++) {
                int index=start+slot;
                if (index>=catalog->count) break;
                draw_poster_card(r,category,index,slot,card_y,
                                 category==active_category && index==selected_item);
            }
        }
    }

    panel(r,0,1015,SCREEN_W,65,0,10,12,17);
    color(r,224,228,232);
    text(r,"ANALOGICO / SETAS: ROLAR  |  X: ABRIR TITULO  |  O: VOLTAR  |  R: ATUALIZAR  |  OPTIONS: LOGIN",80,1037,2);
    color(r,142,151,159); text_limited(r,status_text,1450,1040,1,70);
}

static void draw_details(SDL_Renderer *r) {
    NexusCatalogItem *item=current_item();
    color(r,7,13,25); SDL_RenderClear(r);
    panel(r,0,0,SCREEN_W,116,0,11,20,35);
    color(r,243,249,251); text(r,"NEXUS STREMIO",82,52,4);
    if (!item) {
        color(r,242,248,250); text(r,"TITULO INDISPONIVEL",100,220,4);
        return;
    }
    panel(r,90,180,300,450,18,24,39,52);
    if (poster_textures[active_category][selected_item]) {
        SDL_Rect target={98,188,284,434};
        SDL_RenderCopy(r,poster_textures[active_category][selected_item],NULL,&target);
    }
    color(r,55,224,197); text_limited(r,item->name,455,220,5,65);
    color(r,237,245,248); text_limited(r,item->release_info,455,302,3,30);
    if (item->rating[0]) {
        color(r,248,201,100); text(r,"IMDB",455,362,2);
        color(r,237,245,248); text(r,item->rating,530,362,2);
    }
    color(r,162,188,198); text_limited(r,item->genres,455,420,2,95);
    color(r,215,228,233); text_limited(r,item->description,455,485,2,125);
    panel(r,455,700,330,82,18,35,180,145);
    color(r,255,255,255); text(r,"> PLAY",500,727,4);
    color(r,186,205,214);
    text_limited(r,status_text,455,820,2,88);
    color(r,180,199,208); text(r,"X: TENTAR PLAY  |  O / CIRCULO: VOLTAR AO CATALOGO",90,920,2);
}

static void draw_qr(SDL_Renderer *r, int x, int y, int box_size) {
    int quiet=4, modules, scale, actual, ox, oy;
    if (qr_size<=0) return;
    modules=qr_size+quiet*2;
    scale=box_size/modules;
    actual=modules*scale;
    ox=x+(box_size-actual)/2; oy=y+(box_size-actual)/2;
    color(r,250,252,253);
    { SDL_Rect bg={ox,oy,actual,actual}; SDL_RenderFillRect(r,&bg); }
    color(r,8,16,28);
    for (int yy=0;yy<qr_size;yy++) for (int xx=0;xx<qr_size;xx++) {
        if (qrcodegen_getModule(qr_data,xx,yy)) {
            SDL_Rect mod={ox+(xx+quiet)*scale,oy+(yy+quiet)*scale,scale,scale};
            SDL_RenderFillRect(r,&mod);
        }
    }
}

static void draw_login(SDL_Renderer *r) {
    color(r,7,13,25); SDL_RenderClear(r);
    panel(r,170,100,1580,880,28,15,31,47);
    color(r,55,224,197); text(r,"NEXUS STREMIO",245,165,5);
    color(r,235,245,250);
    if (app_page==PAGE_LOGIN) {
        text(r,"VINCULAR CONTA STREMIO",245,250,4);
        color(r,177,198,209);
        text(r,"ESCANEIE O QR CODE COM O CELULAR PARA AUTORIZAR",245,315,2);
        panel(r,280,390,460,460,22,23,43,58);
        draw_qr(r,300,410,420);
        color(r,235,245,250); text(r,"CODIGO DE VINCULACAO",850,430,3);
        color(r,55,224,197); text(r,stremio_code,850,500,8);
        color(r,177,198,209);
        text(r,"LINK.STREMIO.COM",850,610,2);
        text(r,"DIGITE O CODIGO MOSTRADO ACIMA",850,652,2);
        color(r,235,245,250); text(r,"AGUARDANDO APROVACAO...",850,770,3);
        color(r,177,198,209); text_limited(r,flow_error,850,820,2,70);
    } else {
        text(r,"NAO FOI POSSIVEL CONCLUIR",245,270,4);
        color(r,255,178,126); text_limited(r,flow_error,245,390,3,80);
        color(r,177,198,209);
        text(r,"OPTIONS: TENTAR NOVAMENTE",245,520,2);
        text(r,"O / CIRCULO: VOLTAR",245,900,2);
    }
}


static void draw_player(SDL_Renderer *r) {
    color(r,0,0,0);
    SDL_RenderClear(r);
    if (!nexus_video_render(r)) {
        color(r,235,240,244);
        text(r,"CARREGANDO VIDEO...",760,490,4);
    }
    panel(r,0,1005,SCREEN_W,75,0,10,14,20);
    color(r,240,244,247);
    text(r,"X: PAUSAR / CONTINUAR  |  O: VOLTAR AO TITULO",80,1032,2);
}

static void draw_screen(SDL_Renderer *r) {
    if (app_page==PAGE_LOGIN || app_page==PAGE_ERROR) draw_login(r);
    else if (app_page==PAGE_DETAILS) draw_details(r);
    else if (app_page==PAGE_PLAYER) draw_player(r);
    else draw_home(r);
}

static void generate_login_qr(void) {
    qr_size=0;
    if (stremio_link[0] &&
        qrcodegen_encodeText(stremio_link,qr_temp,qr_data,
        qrcodegen_Ecc_MEDIUM,qrcodegen_VERSION_MIN,20,qrcodegen_Mask_AUTO,true))
        qr_size=qrcodegen_getSize(qr_data);
}

static void start_addon_login(void) {
    app_page=PAGE_LOGIN;
    qr_size=0;
    stremio_code[0]=stremio_link[0]=link_token[0]=session_key[0]=user_email[0]='\0';
    flow_error[0]='\0';
    if (!stremio_network_init()) {
        snprintf(flow_error,sizeof(flow_error),"FALHA AO INICIAR REDE HTTPS DO PS4");
        app_page=PAGE_ERROR;
        return;
    }
    network_started=1;
    if (!stremio_create_link(stremio_code,sizeof(stremio_code),
        stremio_link,sizeof(stremio_link),flow_error,sizeof(flow_error))) {
        app_page=PAGE_ERROR;
        return;
    }
    generate_login_qr();
    if (qr_size<=0) {
        snprintf(flow_error,sizeof(flow_error),"NAO FOI POSSIVEL GERAR O QR CODE");
        app_page=PAGE_ERROR;
        return;
    }
    login_started=SDL_GetTicks();
    next_link_poll=login_started+3000;
    snprintf(flow_error,sizeof(flow_error),"AGUARDANDO CONFIRMACAO NO CELULAR");
}

static void poll_addon_login(void) {
    int result;
    if (app_page!=PAGE_LOGIN || !network_started) return;
    if ((uint32_t)(SDL_GetTicks()-login_started)>300000U) {
        snprintf(flow_error,sizeof(flow_error),"CODIGO EXPIRADO - OPTIONS PARA GERAR OUTRO");
        app_page=PAGE_ERROR;
        return;
    }
    result=stremio_poll_link(stremio_code,link_token,sizeof(link_token),
                             flow_error,sizeof(flow_error));
    if (result==STREMIO_AUTH_PENDING) {
        snprintf(flow_error,sizeof(flow_error),"AGUARDANDO CONFIRMACAO NO CELULAR");
        return;
    }
    if (result==STREMIO_AUTH_FAILED) {
        app_page=PAGE_ERROR;
        return;
    }
    if (!stremio_login_with_token(link_token,session_key,sizeof(session_key),
        user_email,sizeof(user_email),flow_error,sizeof(flow_error))) {
        app_page=PAGE_ERROR;
        return;
    }
    if (!stremio_save_auth_key(session_key)) {
        snprintf(flow_error,sizeof(flow_error),"LOGIN OK, MAS NAO FOI POSSIVEL SALVAR A SESSAO");
        app_page=PAGE_ERROR;
        return;
    }
    if (!stremio_fetch_addons(session_key,&addon_count,flow_error,sizeof(flow_error))) {
        app_page=PAGE_ERROR;
        return;
    }
    catalog_loaded[active_category]=0;
    app_page=PAGE_HOME;
    active_row=0;
    active_category=SHELF_ORDER[active_row];
    selected_item=0;
    snprintf(status_text,sizeof(status_text),"LOGIN OK - CATALOGOS ATUALIZADOS");
}


static void start_selected_play(void) {
    NexusCatalogItem *item=current_item();
    NexusIoJob *job;
    if (!item) {
        snprintf(status_text,sizeof(status_text),"SELECIONE UM TITULO PRIMEIRO");
        return;
    }
    if (io_thread) {
        if (io_task==IO_STREAM) {
            snprintf(status_text,sizeof(status_text),"BUSCANDO UMA FONTE PARA ESTE TITULO...");
            return;
        }
        play_pending=1;
        app_page=PAGE_DETAILS;
        snprintf(status_text,sizeof(status_text),"PLAY NA FILA - AGUARDANDO O CARREGAMENTO ATUAL...");
        return;
    }
    job=(NexusIoJob *)calloc(1,sizeof(NexusIoJob));
    if (!job) {
        snprintf(status_text,sizeof(status_text),"SEM MEMORIA PARA INICIAR O PLAY");
        return;
    }
    job->task=IO_STREAM;
    job->category=active_category;
    job->item=selected_item;
    job->media=*item;
    io_task=IO_STREAM;
    io_category=active_category;
    io_item=selected_item;
    io_stream_ok=0;
    io_stream_url[0]='\0';
    io_error[0]='\0';
    SDL_AtomicSet(&io_done,0);
    io_thread=SDL_CreateThread(io_worker,"nexus-stream",job);
    if (!io_thread) {
        free(job);
        io_task=IO_NONE;
        snprintf(status_text,sizeof(status_text),"NAO FOI POSSIVEL BUSCAR A FONTE");
        return;
    }
    app_page=PAGE_DETAILS;
    snprintf(status_text,sizeof(status_text),"BUSCANDO FONTE NOS ADD-ONS DA SUA CONTA...");
}

static void activate_selected(void) {
    if (catalogs[active_category].count>0) start_selected_play();
}

static int analog_x_direction=0;
static int analog_y_direction=0;

static void joystick_axis_event(const SDL_JoyAxisEvent *axis) {
    int direction=0;
    if (axis->value > 16000) direction=1;
    else if (axis->value < -16000) direction=-1;
    if (axis->axis==0) {
        if (direction!=analog_x_direction && direction!=0)
            move_item(direction);
        analog_x_direction=direction;
    } else if (axis->axis==1) {
        if (direction!=analog_y_direction && direction!=0)
            move_category(direction);
        analog_y_direction=direction;
    }
}

static void key_event(SDL_Keycode key) {
    if (app_page==PAGE_LOGIN || app_page==PAGE_ERROR) {
        if (key==SDLK_ESCAPE || key==SDLK_BACKSPACE) app_page=PAGE_HOME;
        else if (key==SDLK_r || key==SDLK_RETURN) start_addon_login();
        return;
    }
    if (app_page==PAGE_PLAYER) {
        if (key==SDLK_ESCAPE || key==SDLK_BACKSPACE) {
            nexus_video_stop();
            app_page=PAGE_HOME;
        } else if (key==SDLK_RETURN || key==SDLK_SPACE) {
            nexus_video_toggle_pause();
        }
        return;
    }
    if (app_page==PAGE_DETAILS) {
        if (key==SDLK_ESCAPE || key==SDLK_BACKSPACE) { play_pending=0; app_page=PAGE_HOME; }
        else if (key==SDLK_RETURN || key==SDLK_SPACE) start_selected_play();
        return;
    }
    switch (key) {
        case SDLK_UP: move_category(-1); break;
        case SDLK_DOWN: move_category(1); break;
        case SDLK_LEFT: move_item(-1); break;
        case SDLK_RIGHT: move_item(1); break;
        case SDLK_RETURN: case SDLK_SPACE: activate_selected(); break;
        case SDLK_ESCAPE: break;
        case SDLK_l: start_addon_login(); break;
        case SDLK_r: load_catalogs(); break;
        case SDLK_h: show_help=!show_help; break;
        default: break;
    }
}

static void pad_event(uint8_t button) {
    if (app_page==PAGE_LOGIN || app_page==PAGE_ERROR) {
        if (button==PAD_CIRCLE) app_page=PAGE_HOME;
        else if (button==PAD_OPTIONS) start_addon_login();
        return;
    }
    if (app_page==PAGE_PLAYER) {
        if (button==PAD_CIRCLE) {
            nexus_video_stop();
            app_page=PAGE_HOME;
        } else if (button==PAD_CROSS) {
            nexus_video_toggle_pause();
        }
        return;
    }
    if (app_page==PAGE_DETAILS) {
        if (button==PAD_CIRCLE) { play_pending=0; app_page=PAGE_HOME; }
        else if (button==PAD_CROSS) start_selected_play();
        return;
    }
    switch (button) {
        case PAD_UP: move_category(-1); break;
        case PAD_DOWN: move_category(1); break;
        case PAD_LEFT: move_item(-1); break;
        case PAD_RIGHT: move_item(1); break;
        case PAD_CROSS: activate_selected(); break;
        case PAD_CIRCLE: break;
        case PAD_OPTIONS: start_addon_login(); break;
        default: break;
    }
}

int main(void) {
    SDL_Window *window=NULL;
    SDL_Surface *surface=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Joystick *controller=NULL;
    SDL_Event event;
    setvbuf(stdout,NULL,_IONBF,0);

    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_JOYSTICK)!=0) {
        printf("NEXUS STREMIO: SDL_Init falhou: %s\n",SDL_GetError());
        for(;;) sceKernelUsleep(1000000);
    }
    SDL_JoystickEventState(SDL_ENABLE);
    if (SDL_NumJoysticks()>0) controller=SDL_JoystickOpen(0);

    window=SDL_CreateWindow("NEXUS STREMIO",SDL_WINDOWPOS_UNDEFINED,
        SDL_WINDOWPOS_UNDEFINED,SCREEN_W,SCREEN_H,0);
    if (!window) {
        printf("NEXUS STREMIO: janela falhou: %s\n",SDL_GetError());
        for(;;) sceKernelUsleep(1000000);
    }
    surface=SDL_GetWindowSurface(window);
    renderer=SDL_CreateSoftwareRenderer(surface);
    if (!renderer) {
        printf("NEXUS STREMIO: renderer falhou: %s\n",SDL_GetError());
        for(;;) sceKernelUsleep(1000000);
    }
    g_renderer=renderer;

    {
        SDL_Surface *font_surface = SDL_CreateRGBSurfaceWithFormatFrom(
            (void *)font_atlas_rgba, FONT_ATLAS_WIDTH, FONT_ATLAS_HEIGHT, 32,
            FONT_ATLAS_WIDTH * 4, SDL_PIXELFORMAT_RGBA32);
        if (font_surface) {
            font_atlas = SDL_CreateTextureFromSurface(renderer, font_surface);
            SDL_FreeSurface(font_surface);
            if (font_atlas) SDL_SetTextureBlendMode(font_atlas, SDL_BLENDMODE_BLEND);
        }
    }

    stremio_catalog_init(catalogs);
    start_io_task(IO_SYNC,-1,-1,NULL);
    active_row=0;
    active_category=SHELF_ORDER[active_row];

    for (;;) {
        service_io();
        if (app_page==PAGE_HOME) schedule_visible_io();
        if (app_page==PAGE_LOGIN &&
            (int32_t)(SDL_GetTicks()-next_link_poll)>=0) {
            next_link_poll=SDL_GetTicks()+3000;
            poll_addon_login();
        }
        while (SDL_PollEvent(&event)) {
            if (event.type==SDL_KEYDOWN) key_event(event.key.keysym.sym);
            else if (event.type==SDL_JOYBUTTONDOWN) pad_event(event.jbutton.button);
            else if (event.type==SDL_JOYAXISMOTION) joystick_axis_event(&event.jaxis);
        }
        draw_screen(renderer);
        SDL_RenderPresent(renderer);
        SDL_UpdateWindowSurface(window);
        sceKernelUsleep(33000);
    }

    nexus_video_stop();
    free_all_posters();
    if (font_atlas) SDL_DestroyTexture(font_atlas);
    if (controller) SDL_JoystickClose(controller);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
