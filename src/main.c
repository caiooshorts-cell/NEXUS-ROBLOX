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

#define SCREEN_W 1920
#define SCREEN_H 1080
#define VISIBLE_POSTERS 7
#define POSTER_W 224
#define POSTER_H 332
#define POSTER_GAP 22
#define FIRST_POSTER_X 82
#define FIRST_POSTER_Y 330

enum { PAGE_HOME=0, PAGE_LOGIN=1, PAGE_ERROR=2, PAGE_DETAILS=3 };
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
static int poster_page_cache[NEXUS_CATALOG_COUNT];
static int catalog_loaded[NEXUS_CATALOG_COUNT];
static int active_category = NEXUS_CAT_TOP_MOVIES;
static int selected_item = 0;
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
    Uint8 red=255, green=255, blue=255;
    if (!font_atlas || ch < FONT_FIRST_CHAR || ch > 126) return;
    source.x = ((int)ch - FONT_FIRST_CHAR) % FONT_ATLAS_COLS * FONT_CELL_W;
    source.y = ((int)ch - FONT_FIRST_CHAR) / FONT_ATLAS_COLS * FONT_CELL_H;
    source.w = FONT_CELL_W;
    source.h = FONT_CELL_H;
    target.x = x;
    target.y = y;
    target.w = 6 * scale;
    target.h = 9 * scale;
    SDL_GetRenderDrawColor(r, &red, &green, &blue, NULL);
    SDL_SetTextureColorMod(font_atlas, red, green, blue);
    SDL_RenderCopy(r, font_atlas, &source, &target);
}
static void text(SDL_Renderer *r, const char *s, int x, int y, int scale) {
    int cursor=x;
    if (!s) return;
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
    poster_page_cache[category]=-1;
}

static void ensure_posters(int category) {
    int page_start;
    NexusCatalog *catalog=&catalogs[category];
    if (!g_renderer || !catalog_loaded[category] || catalog->count<=0) return;
    page_start=(selected_item/VISIBLE_POSTERS)*VISIBLE_POSTERS;
    if (poster_page_cache[category]==page_start) return;
    destroy_category_posters(category);
    poster_page_cache[category]=page_start;
    snprintf(status_text,sizeof(status_text),"CARREGANDO CAPAS DO CATALOGO...");
    for (int i=page_start; i<catalog->count && i<page_start+VISIBLE_POSTERS; ++i) {
        if (catalog->items[i].poster[0]) {
            poster_textures[category][i]=nexus_load_poster(g_renderer,catalog->items[i].poster);
        }
    }
    snprintf(status_text,sizeof(status_text),"%d TITULOS DISPONIVEIS",catalog->count);
}

static void free_all_posters(void) {
    for (int c=0;c<NEXUS_CATALOG_COUNT;c++) destroy_category_posters(c);
}

static void load_catalogs(void) {
    int count;
    catalog_loaded[active_category]=0;
    memset(&catalogs[active_category],0,sizeof(catalogs[active_category]));
    snprintf(catalogs[active_category].title,sizeof(catalogs[active_category].title),
             "%s",CATEGORY_NAMES[active_category]);
    destroy_category_posters(active_category);
    selected_item=0;
    snprintf(status_text,sizeof(status_text),"CARREGANDO %s...",CATEGORY_NAMES[active_category]);
    count=stremio_catalog_load_category(catalogs,active_category,
                                        flow_error,sizeof(flow_error));
    catalog_loaded[active_category]=(count>0);
    if (count>0) {
        snprintf(status_text,sizeof(status_text),"%s: %d TITULOS",
                 CATEGORY_NAMES[active_category],count);
        ensure_posters(active_category);
    } else {
        snprintf(status_text,sizeof(status_text),"%s",
                 flow_error[0] ? flow_error : "NAO FOI POSSIVEL CARREGAR CATALOGO");
    }
}

static void set_category(int category) {
    if (category<0) category=0;
    if (category>=NEXUS_CATALOG_COUNT) category=NEXUS_CATALOG_COUNT-1;
    if (active_category!=category) {
        active_category=category;
        selected_item=0;
        if (!catalog_loaded[active_category]) load_catalogs();
        else if (catalogs[active_category].count>0) ensure_posters(active_category);
    }
}

static void move_category(int direction) {
    set_category((active_category+direction+NEXUS_CATALOG_COUNT)%NEXUS_CATALOG_COUNT);
}

static void move_item(int direction) {
    int count=catalogs[active_category].count;
    if (count<=0) return;
    selected_item=(selected_item+direction+count)%count;
    ensure_posters(active_category);
}

static NexusCatalogItem *current_item(void) {
    if (!catalog_loaded[active_category] || catalogs[active_category].count<=0) return NULL;
    if (selected_item<0 || selected_item>=catalogs[active_category].count) return NULL;
    return &catalogs[active_category].items[selected_item];
}

static void draw_tabs(SDL_Renderer *r) {
    int x=80;
    int first=active_category>3 ? active_category-3 : 0;
    for (int i=first;i<NEXUS_CATALOG_COUNT;i++) {
        int width=(int)strlen(CATEGORY_NAMES[i])*12+30;
        if (x+width>1625) break;
        if (i==active_category) {
            panel(r,x-12,142,width,54,14,28,83,86);
            color(r,54,229,194);
        } else color(r,148,167,180);
        text(r,CATEGORY_NAMES[i],x,162,2);
        x+=width+10;
    }
    panel(r,1642,137,205,62,16,22,48,59);
    color(r,55,224,197); text(r,"LOGIN QR",1676,160,2);
}

static void draw_poster_card(SDL_Renderer *r, int category, int index, int slot) {
    int selected=(index==selected_item);
    int w=selected ? 250 : POSTER_W;
    int h=selected ? 370 : POSTER_H;
    int image_h=h-58;
    int x=FIRST_POSTER_X+slot*(POSTER_W+POSTER_GAP)-(selected ? 13 : 0);
    int y=FIRST_POSTER_Y-(selected ? 22 : 0);
    SDL_Rect image_rect={x+3,y+3,w-6,image_h-3};
    SDL_Texture *texture=poster_textures[category][index];
    NexusCatalogItem *item=&catalogs[category].items[index];

    panel(r,x,y,w,h,selected ? 18 : 14,23,36,49);
    if (texture) {
        SDL_RenderCopy(r,texture,NULL,&image_rect);
    } else {
        static const uint8_t palette[8][3]={
            {38,72,83},{70,48,82},{82,57,52},{43,77,64},
            {53,60,94},{81,68,39},{42,79,88},{76,48,69}
        };
        int p=index%8;
        panel(r,x+4,y+4,w-8,image_h-8,12,
              palette[p][0],palette[p][1],palette[p][2]);
        color(r,102,159,166);
        SDL_RenderDrawLine(r,x+28,y+28,x+w-28,y+image_h-28);
        SDL_RenderDrawLine(r,x+w-28,y+28,x+28,y+image_h-28);
        color(r,225,239,241);
        text_limited(r,item->type,x+18,y+image_h-45,2,13);
    }

    panel(r,x,y+image_h,w,h-image_h,0,11,20,31);
    color(r,240,247,249);
    text_limited(r,item->name,x+12,y+image_h+10,selected ? 2 : 2,selected ? 19 : 17);
    color(r,155,184,193);
    text_limited(r,item->release_info,x+12,y+image_h+34,1,22);

    if (selected) {
        color(r,255,255,255);
        SDL_Rect border={x-4,y-4,w+8,h+8};
        SDL_RenderDrawRect(r,&border);
        SDL_Rect border2={x-3,y-3,w+6,h+6};
        SDL_RenderDrawRect(r,&border2);
    }
}

static void draw_home(SDL_Renderer *r) {
    NexusCatalog *catalog=&catalogs[active_category];
    NexusCatalogItem *selected=current_item();
    int start=(selected_item/VISIBLE_POSTERS)*VISIBLE_POSTERS;
    color(r,7,13,25); SDL_RenderClear(r);
    panel(r,0,0,SCREEN_W,116,0,11,20,35);
    color(r,243,249,251); text(r,"NEXUS",80,47,5);
    color(r,55,224,197); text(r,"STREMIO",285,58,2);
    color(r,139,161,174); text(r,"MEDIA CENTER PARA PS4",435,60,2);
    /* Netflix-inspired home: category tabs removed. */
    color(r,55,224,197);
    text(r,CATEGORY_NAMES[active_category],82,145,2);
    color(r,135,161,175);
    if (catalog_loaded[active_category]) {
        char count_text[64];
        snprintf(count_text,sizeof(count_text),"%d TITULOS",catalog->count);
        text(r,count_text,82,180,1);
    } else {
        text(r,"CONECTE A INTERNET PARA CARREGAR OS CATALOGOS",82,180,1);
    }
    if (selected) {
        color(r,245,249,251);
        text_limited(r,selected->name,82,210,4,52);
        color(r,180,199,208);
        text_limited(r,selected->description,82,265,1,105);
    }
    panel(r,82,294,190,48,12,35,180,145);
    color(r,255,255,255);
    text(r,"> PLAY",112,309,2);

    if (!catalog_loaded[active_category] || catalog->count==0) {
        panel(r,82,340,1754,360,22,18,34,48);
        color(r,57,224,197);
        text(r,active_category==NEXUS_CAT_TV ?
             "NENHUM CANAL ENCONTRADO" :
             active_category==NEXUS_CAT_FOOTBALL ?
             "NENHUM CATALOGO DE FUTEBOL ENCONTRADO" :
             "CATALOGO INDISPONIVEL",132,430,4);
        color(r,186,205,214);
        if (active_category==NEXUS_CAT_TV || active_category==NEXUS_CAT_FOOTBALL) {
            text(r,"INSTALE UM ADD-ON COMPATIVEL NA SUA CONTA STREMIO",132,510,2);
            text(r,"E PRESSIONE R PARA ATUALIZAR OS CATALOGOS",132,552,2);
        } else {
            text(r,"VERIFIQUE SUA CONEXAO E PRESSIONE R PARA TENTAR NOVAMENTE",132,510,2);
        }
    } else {
        for (int slot=0;slot<VISIBLE_POSTERS;slot++) {
            int index=start+slot;
            if (index>=catalog->count) break;
            draw_poster_card(r,active_category,index,slot);
        }

        panel(r,82,710,1754,235,22,14,29,43);
        if (selected) {
            color(r,55,224,197);
            text_limited(r,selected->name,120,748,4,48);
            color(r,235,243,247);
            text_limited(r,selected->release_info,120,815,2,18);
            if (selected->rating[0]) {
                color(r,245,197,100);
                text(r,"IMDB",370,815,2);
                color(r,235,243,247);
                text(r,selected->rating,445,815,2);
            }
            color(r,154,181,193);
            text_limited(r,selected->genres,120,856,2,90);
            color(r,199,213,220);
            text_limited(r,selected->description,120,895,1,175);
        } else {
            color(r,55,224,197);
            text(r,"ESCOLHA UM TITULO",120,785,3);
        }
    }

    panel(r,0,1005,SCREEN_W,75,0,10,18,31);
    color(r,55,224,197); text(r,"DUALSHOCK 4",82,1033,2);
    color(r,180,199,208);
    text(r,"SETAS: NAVEGAR  |  X: DETALHES  |  OPTIONS: LOGIN QR  |  R: ATUALIZAR",270,1033,2);
    color(r,124,151,164);
    text_limited(r,status_text,1420,1033,1,62);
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
    text(r,"PLAYER DE STREAM AINDA NAO INTEGRADO",455,820,1);
    color(r,180,199,208); text(r,"O / CIRCULO: VOLTAR AO CATALOGO",90,920,2);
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

static void draw_screen(SDL_Renderer *r) {
    if (app_page==PAGE_LOGIN || app_page==PAGE_ERROR) draw_login(r);
    else if (app_page==PAGE_DETAILS) draw_details(r);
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

static void sync_saved_account(void) {
    char error[STREMIO_ERROR_MAX];
    int saved_addons=0;
    if (stremio_load_auth_key(session_key,sizeof(session_key))) {
        if (stremio_network_init()) {
            network_started=1;
            if (stremio_fetch_addons(session_key,&saved_addons,error,sizeof(error))) {
                addon_count=saved_addons;
                snprintf(status_text,sizeof(status_text),"CONTA CONECTADA - %d ADD-ONS",addon_count);
            }
        }
    }
    load_catalogs();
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
    load_catalogs();
    app_page=PAGE_HOME;
    active_category=NEXUS_CAT_TOP_MOVIES;
    selected_item=0;
    snprintf(status_text,sizeof(status_text),"LOGIN OK - CATALOGOS ATUALIZADOS");
}

static void activate_selected(void) {
    if (catalogs[active_category].count>0) app_page=PAGE_DETAILS;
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
    if (app_page==PAGE_DETAILS) {
        if (key==SDLK_ESCAPE || key==SDLK_BACKSPACE) app_page=PAGE_HOME;
        else if (key==SDLK_RETURN || key==SDLK_SPACE)
            snprintf(status_text,sizeof(status_text),"PLAYER DE STREAM AINDA NAO INTEGRADO");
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
    if (app_page==PAGE_DETAILS) {
        if (button==PAD_CIRCLE) app_page=PAGE_HOME;
        else if (button==PAD_CROSS)
            snprintf(status_text,sizeof(status_text),"PLAYER DE STREAM AINDA NAO INTEGRADO");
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

    for (int i=0;i<NEXUS_CATALOG_COUNT;i++) poster_page_cache[i]=-1;
    stremio_catalog_init(catalogs);
    sync_saved_account();

    for (;;) {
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
        sceKernelUsleep(16000);
    }

    free_all_posters();
    if (font_atlas) SDL_DestroyTexture(font_atlas);
    if (controller) SDL_JoystickClose(controller);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
