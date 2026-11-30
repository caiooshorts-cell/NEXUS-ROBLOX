#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <SDL2/SDL.h>
#include "stremio_auth.h"
#include "qrcodegen.h"

#define SCREEN_W 1920
#define SCREEN_H 1080
#define NAV_COUNT 6
#define CARD_COUNT 5

enum { PAD_CROSS=0, PAD_CIRCLE=1, PAD_OPTIONS=9, PAD_UP=13, PAD_DOWN=14, PAD_LEFT=15, PAD_RIGHT=16 };

static const uint8_t FONT[36][7] = {
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14}
};

static const char *NAV_LABELS[NAV_COUNT] = {"INICIO","CATALOGO","BUSCA","BIBLIOTECA","ADDONS","AJUSTES"};
static const char *CARD_LABELS[CARD_COUNT] = {"FILMES","SERIES","ANIMES","AO VIVO","ADDONS"};
static const char *CARD_HINTS[CARD_COUNT] = {"EXPLORE FILMES","DESCUBRA SERIES","CATALOGO DE ANIMES","CANAIS E PROGRAMAS","GERENCIE SUAS FONTES"};
static int nav_selected=0, active_page=0, card_selected=0, show_help=0;
enum { PAGE_HOME=0, PAGE_QR_LOGIN=1, PAGE_ADDONS=2, PAGE_AUTH_ERROR=3 };
static int app_page=PAGE_HOME, network_started=0, addon_count=0, qr_size=0;
static char stremio_code[STREMIO_CODE_MAX], stremio_link[STREMIO_LINK_MAX];
static char link_token[STREMIO_TOKEN_MAX], session_key[STREMIO_TOKEN_MAX];
static char user_email[STREMIO_EMAIL_MAX], flow_error[STREMIO_ERROR_MAX];
static uint8_t qr_temp[qrcodegen_BUFFER_LEN_MAX], qr_data[qrcodegen_BUFFER_LEN_MAX];
static uint32_t next_link_poll=0, login_started=0;
static const char *status_text="INTERFACE NATIVA INICIAL - INTEGRACAO STREMIO EM DESENVOLVIMENTO";

static void color(SDL_Renderer *r, uint8_t red, uint8_t green, uint8_t blue) {
 SDL_SetRenderDrawColor(r,red,green,blue,255);
}
static void rounded(SDL_Renderer *r,int x,int y,int w,int h,int radius) {
 SDL_Rect a={x+radius,y,w-2*radius,h}, b={x,y+radius,w,h-2*radius};
 SDL_RenderFillRect(r,&a); SDL_RenderFillRect(r,&b);
 for(int yy=0;yy<radius;yy++) for(int xx=0;xx<radius;xx++) {
  int dx=radius-xx-1,dy=radius-yy-1;
  if(dx*dx+dy*dy<=radius*radius) {
   SDL_RenderDrawPoint(r,x+xx,y+yy); SDL_RenderDrawPoint(r,x+w-1-xx,y+yy);
   SDL_RenderDrawPoint(r,x+xx,y+h-1-yy); SDL_RenderDrawPoint(r,x+w-1-xx,y+h-1-yy);
  }
 }
}
static void panel(SDL_Renderer *r,int x,int y,int w,int h,int rad,int red,int green,int blue) {
 color(r,(uint8_t)red,(uint8_t)green,(uint8_t)blue); rounded(r,x,y,w,h,rad);
}
static void draw_char(SDL_Renderer *r,char input,int x,int y,int scale) {
 unsigned char c=(unsigned char)toupper((unsigned char)input);
 const uint8_t *g=NULL; uint8_t p[7]={0,0,0,0,0,0,0};
 if(c>='A'&&c<='Z') g=FONT[c-'A'];
 else if(c>='0'&&c<='9') g=FONT[26+c-'0'];
 else {
  const uint8_t dash[7]={0,0,0,31,0,0,0}, colon[7]={0,4,4,0,4,4,0};
  const uint8_t dot[7]={0,0,0,0,0,6,6}, slash[7]={1,2,2,4,8,8,16};
  const uint8_t plus[7]={0,4,4,31,4,4,0}, bar[7]={4,4,4,4,4,4,4};
  const uint8_t *src=NULL;
  if(c=='-')src=dash; else if(c==':')src=colon; else if(c=='.')src=dot;
  else if(c=='/')src=slash; else if(c=='+')src=plus; else if(c=='|')src=bar;
  if(src){memcpy(p,src,7);g=p;}
 }
 if(!g)return;
 for(int row=0;row<7;row++)for(int col=0;col<5;col++)if(g[row]&(1u<<(4-col))){
  SDL_Rect px={x+col*scale,y+row*scale,scale,scale}; SDL_RenderFillRect(r,&px);
 }
}
static void text(SDL_Renderer *r,const char *s,int x,int y,int scale) {
 int cursor=x;
 for(const char *p=s;*p;p++){if(*p==' '){cursor+=4*scale;continue;}draw_char(r,*p,cursor,y,scale);cursor+=6*scale;}
}
static void nav_item(SDL_Renderer *r,int index,int selected) {
 int x=28,y=225+index*104;
 if(selected){panel(r,x,y,226,70,16,22,61,70);panel(r,x,y+10,5,50,2,38,220,190);color(r,238,250,250);}
 else color(r,135,155,169);
 text(r,NAV_LABELS[index],x+25,y+25,3);
}

static void draw_qr(SDL_Renderer *r,int x,int y,int box_size) {
 if(qr_size<=0)return;
 int quiet=4, modules=qr_size+quiet*2, scale=box_size/modules;
 int actual=modules*scale, ox=x+(box_size-actual)/2, oy=y+(box_size-actual)/2;
 setenv("unused","",0);
 color(r,250,252,253);
 SDL_Rect bg={ox,oy,actual,actual}; SDL_RenderFillRect(r,&bg);
 color(r,8,16,28);
 for(int yy=0;yy<qr_size;yy++)for(int xx=0;xx<qr_size;xx++){
  if(qrcodegen_getModule(qr_data,xx,yy)){
   SDL_Rect mod={ox+(xx+quiet)*scale,oy+(yy+quiet)*scale,scale,scale};
   SDL_RenderFillRect(r,&mod);
  }
 }
}

static void generate_login_qr(void) {
 qr_size=0;
 if(stremio_link[0] && qrcodegen_encodeText(stremio_link,qr_temp,qr_data,
      qrcodegen_Ecc_MEDIUM,qrcodegen_VERSION_MIN,20,qrcodegen_Mask_AUTO,true))
  qr_size=qrcodegen_getSize(qr_data);
}

static void sync_saved_account(void) {
 if(stremio_load_auth_key(session_key,sizeof(session_key))){
  app_page=PAGE_ADDONS;
  snprintf(flow_error,sizeof(flow_error),"SINCRONIZANDO ADD-ONS SALVOS");
  if(stremio_network_init() && stremio_fetch_addons(session_key,&addon_count,flow_error,sizeof(flow_error))){
   snprintf(flow_error,sizeof(flow_error),"ADD-ONS CARREGADOS DA CONTA");
  } else {
   app_page=PAGE_AUTH_ERROR;
  }
 }
}

static void start_addon_login(void) {
 app_page=PAGE_QR_LOGIN;
 qr_size=0;
 stremio_code[0]=stremio_link[0]=link_token[0]=session_key[0]=user_email[0]='\0';
 flow_error[0]='\0';
 if(!stremio_network_init()){
  snprintf(flow_error,sizeof(flow_error),"FALHA AO INICIAR REDE HTTPS DO PS4");
  app_page=PAGE_AUTH_ERROR;
  return;
 }
 network_started=1;
 if(!stremio_create_link(stremio_code,sizeof(stremio_code),
      stremio_link,sizeof(stremio_link),flow_error,sizeof(flow_error))){
  app_page=PAGE_AUTH_ERROR;
  return;
 }
 generate_login_qr();
 if(qr_size<=0){
  snprintf(flow_error,sizeof(flow_error),"NAO FOI POSSIVEL GERAR O QR CODE");
  app_page=PAGE_AUTH_ERROR;
  return;
 }
 login_started=SDL_GetTicks();
 next_link_poll=login_started+3000;
 snprintf(flow_error,sizeof(flow_error),"AGUARDANDO CONFIRMACAO NO CELULAR");
}

static void poll_addon_login(void) {
 int result;
 if(app_page!=PAGE_QR_LOGIN || !network_started)return;
 if((uint32_t)(SDL_GetTicks()-login_started)>300000U){
  snprintf(flow_error,sizeof(flow_error),"CODIGO EXPIRADO - PRESSIONE OPTIONS PARA GERAR OUTRO");
  app_page=PAGE_AUTH_ERROR;
  return;
 }
 result=stremio_poll_link(stremio_code,link_token,sizeof(link_token),flow_error,sizeof(flow_error));
 if(result==STREMIO_AUTH_PENDING){
  snprintf(flow_error,sizeof(flow_error),"AGUARDANDO CONFIRMACAO NO CELULAR");
  return;
 }
 if(result==STREMIO_AUTH_FAILED){
  app_page=PAGE_AUTH_ERROR;
  return;
 }
 if(!stremio_login_with_token(link_token,session_key,sizeof(session_key),
       user_email,sizeof(user_email),flow_error,sizeof(flow_error))){
  app_page=PAGE_AUTH_ERROR;
  return;
 }
 if(!stremio_save_auth_key(session_key)){
  snprintf(flow_error,sizeof(flow_error),"LOGIN OK, MAS NAO FOI POSSIVEL SALVAR A SESSAO");
  app_page=PAGE_AUTH_ERROR;
  return;
 }
 snprintf(flow_error,sizeof(flow_error),"LOGIN CONFIRMADO - CARREGANDO ADD-ONS");
 if(!stremio_fetch_addons(session_key,&addon_count,flow_error,sizeof(flow_error))){
  app_page=PAGE_AUTH_ERROR;
  return;
 }
 snprintf(flow_error,sizeof(flow_error),"SINCRONIZACAO CONCLUIDA");
 app_page=PAGE_ADDONS;
}

static void draw_auth_page(SDL_Renderer *r) {
 color(r,8,14,27); SDL_RenderClear(r);
 panel(r,170,100,1580,880,28,15,31,47);
 color(r,55,224,197); text(r,"NEXUS STREMIO",245,165,5);
 color(r,235,245,250);
 if(app_page==PAGE_QR_LOGIN){
  text(r,"VINCULAR CONTA STREMIO",245,250,4);
  color(r,177,198,209); text(r,"ESCANEIE O QR CODE COM O CELULAR PARA AUTORIZAR ESTE PS4",245,315,2);
  panel(r,280,390,460,460,22,23,43,58);
  draw_qr(r,300,410,420);
  color(r,235,245,250); text(r,"CODIGO DE VINCULACAO",850,430,3);
  color(r,55,224,197); text(r,stremio_code,850,500,8);
  color(r,177,198,209); text(r,"OU ABRA NO CELULAR:",850,610,2);
  text(r,"HTTPS://LINK.STREMIO.COM",850,652,2);
  text(r,"DIGITE O CODIGO MOSTRADO ACIMA",850,688,2);
  color(r,235,245,250); text(r,"AGUARDANDO APROVACAO...",850,770,3);
  color(r,177,198,209); text(r,flow_error,850,820,2);
 }else if(app_page==PAGE_ADDONS){
  text(r,"CONTA CONECTADA",245,270,5);
  color(r,55,224,197); text(r,"ADD-ONS SINCRONIZADOS",245,375,4);
  color(r,235,245,250); text(r,"FONTES CARREGADAS:",245,475,3);
  char number[32]; snprintf(number,sizeof(number),"%d",addon_count);
  color(r,55,224,197); text(r,number,245,555,8);
  color(r,177,198,209); text(r,"A COLECAO DA SUA CONTA FOI SALVA NO PS4",245,700,2);
  color(r,177,198,209); text(r,flow_error,245,765,2);
 }else{
  text(r,"NAO FOI POSSIVEL CONCLUIR",245,270,4);
  color(r,255,178,126); text(r,flow_error,245,390,3);
  color(r,177,198,209); text(r,"PRESSIONE OPTIONS PARA TENTAR NOVAMENTE",245,520,2);
 }
 color(r,177,198,209); text(r,"O / CIRCULO: VOLTAR",245,900,2);
 if(app_page==PAGE_QR_LOGIN) text(r,"O CODIGO EXPIRA APOS ALGUNS MINUTOS",900,900,2);
}


static void draw_screen(SDL_Renderer *r) {
 if(app_page!=PAGE_HOME){draw_auth_page(r);return;}
 color(r,8,14,27); SDL_RenderClear(r);
 panel(r,0,0,280,SCREEN_H,0,12,22,39);
 panel(r,25,38,230,125,20,18,44,57);
 color(r,43,220,190); rounded(r,48,67,44,44,13);
 color(r,6,19,31); SDL_RenderDrawLine(r,59,77,59,101); SDL_RenderDrawLine(r,59,77,81,101); SDL_RenderDrawLine(r,81,77,81,101);
 color(r,244,250,255); text(r,"NEXUS",105,65,4);
 color(r,90,205,194); text(r,"STREMIO",105,103,2);
 for(int i=0;i<NAV_COUNT;i++)nav_item(r,i,i==nav_selected);
 color(r,76,96,113); SDL_RenderDrawLine(r,28,890,250,890);
 text(r,"PS4 NATIVE CLIENT",38,919,2); text(r,"BUILD 0.1",38,951,2);

 color(r,235,245,250); text(r,"NEXUS STREMIO",330,52,5);
 color(r,124,153,169); text(r,"MEDIA CENTER NATIVO PARA PLAYSTATION 4",332,100,2);
 panel(r,330,145,1545,340,28,16,43,55); panel(r,330,145,10,340,5,43,220,190);
 color(r,48,214,188); text(r,"SUA CENTRAL DE ENTRETENIMENTO",390,205,3);
 color(r,245,249,252); text(r,"SEU UNIVERSO DE CONTEUDO",390,263,6);
 color(r,172,195,207); text(r,"CATALOGOS, BIBLIOTECA E STREAMS EM UM SO LUGAR",392,330,2);
 text(r,"NAVEGUE COM O DUALSHOCK 4",392,375,2);
 panel(r,1475,205,310,220,23,22,63,73); color(r,48,220,191); rounded(r,1555,252,150,125,26);
 color(r,7,31,39); SDL_RenderDrawLine(r,1614,279,1614,348); SDL_RenderDrawLine(r,1614,279,1670,314); SDL_RenderDrawLine(r,1670,314,1614,348);
 color(r,213,235,240); text(r,"NEXUS",1574,391,2);

 color(r,235,245,250); text(r,"EXPLORE",332,540,3);
 color(r,124,153,169); text(r,"ESCOLHA UMA CATEGORIA",332,575,2);
 const int card_x=330,card_y=625,card_w=286,card_h=220,gap=22;
 const uint8_t rgb[CARD_COUNT][3]={{45,79,102},{69,66,112},{102,62,99},{35,92,87},{72,82,91}};
 for(int i=0;i<CARD_COUNT;i++){
  int x=card_x+i*(card_w+gap); panel(r,x,card_y,card_w,card_h,20,rgb[i][0],rgb[i][1],rgb[i][2]);
  if(i==card_selected){color(r,54,225,196);SDL_Rect b={x+2,card_y+2,card_w-4,card_h-4};SDL_RenderDrawRect(r,&b);color(r,250,253,255);}
  else color(r,222,232,239);
  text(r,CARD_LABELS[i],x+22,card_y+150,3); color(r,197,216,225); text(r,CARD_HINTS[i],x+22,card_y+184,1);
 }
 panel(r,330,890,1545,86,16,13,25,41);
 color(r,52,215,190); text(r,"STATUS",356,913,2);
 color(r,177,198,209); text(r,status_text,458,913,2);
 if(show_help){
  panel(r,1080,740,760,210,20,22,37,55); color(r,55,224,197); text(r,"CONTROLES",1115,775,3);
  color(r,236,246,250); text(r,"SETAS: NAVEGAR",1115,825,2); text(r,"X: CONFIRMAR   O: VOLTAR",1115,860,2); text(r,"OPTIONS: AJUDA",1115,895,2);
 }
 color(r,112,135,151); text(r,"SETAS NAVEGAM  |  X CONFIRMA  |  O VOLTA  |  OPTIONS AJUDA",335,1015,2);
}
static void move_nav(int d){nav_selected=(nav_selected+d+NAV_COUNT)%NAV_COUNT;}
static void move_card(int d){card_selected=(card_selected+d+CARD_COUNT)%CARD_COUNT;}
static void activate(void){
 if(nav_selected==4){start_addon_login();return;}
 active_page=nav_selected;
 status_text=active_page==0?"INICIO SELECIONADO - NAVEGUE PELO MENU LATERAL":
 "SECAO SELECIONADA - CONECTE SUA CONTA NA SECAO ADD-ONS";
}
static void key_event(SDL_Keycode k){
 if(app_page!=PAGE_HOME){
  if(k==SDLK_ESCAPE||k==SDLK_BACKSPACE){app_page=PAGE_HOME;status_text="RETORNOU AO INICIO";}
  else if(k==SDLK_h){app_page=PAGE_HOME;status_text="RETORNOU AO INICIO";}
  else if(k==SDLK_r||k==SDLK_RETURN){start_addon_login();}
  return;
 }
 switch(k){
  case SDLK_UP:move_nav(-1);break;case SDLK_DOWN:move_nav(1);break;
  case SDLK_LEFT:move_card(-1);break;case SDLK_RIGHT:move_card(1);break;
  case SDLK_RETURN:case SDLK_SPACE:activate();break;
  case SDLK_ESCAPE:case SDLK_BACKSPACE:nav_selected=0;active_page=0;status_text="RETORNOU AO INICIO";break;
  case SDLK_h:show_help=!show_help;break;default:break;
 }
}
static void pad_event(uint8_t b){
 if(app_page!=PAGE_HOME){
  if(b==PAD_CIRCLE){app_page=PAGE_HOME;status_text="RETORNOU AO INICIO";}
  else if(b==PAD_OPTIONS){start_addon_login();}
  return;
 }
 switch(b){
  case PAD_UP:move_nav(-1);break;case PAD_DOWN:move_nav(1);break;
  case PAD_LEFT:move_card(-1);break;case PAD_RIGHT:move_card(1);break;
  case PAD_CROSS:activate();break;
  case PAD_CIRCLE:nav_selected=0;active_page=0;status_text="RETORNOU AO INICIO";break;
  case PAD_OPTIONS:show_help=!show_help;break;default:break;
 }
}
int main(void){
 SDL_Window *window=NULL; SDL_Surface *surface=NULL; SDL_Renderer *renderer=NULL;
 SDL_Joystick *controller=NULL; SDL_Event event;
 setvbuf(stdout,NULL,_IONBF,0);
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_JOYSTICK)!=0){
  printf("NEXUS STREMIO: SDL_Init falhou: %s\n",SDL_GetError());
  for(;;)sceKernelUsleep(1000000);
 }
 SDL_JoystickEventState(SDL_ENABLE);
 if(SDL_NumJoysticks()>0)controller=SDL_JoystickOpen(0);
 window=SDL_CreateWindow("NEXUS STREMIO",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,SCREEN_W,SCREEN_H,0);
 if(!window){printf("NEXUS STREMIO: janela falhou: %s\n",SDL_GetError());for(;;)sceKernelUsleep(1000000);}
 surface=SDL_GetWindowSurface(window);renderer=SDL_CreateSoftwareRenderer(surface);
 sync_saved_account();
 if(!renderer){printf("NEXUS STREMIO: renderer falhou: %s\n",SDL_GetError());for(;;)sceKernelUsleep(1000000);}
 for(;;){
  if(app_page==PAGE_QR_LOGIN && (int32_t)(SDL_GetTicks()-next_link_poll)>=0){next_link_poll=SDL_GetTicks()+3000;poll_addon_login();}
  while(SDL_PollEvent(&event)){
   if(event.type==SDL_KEYDOWN)key_event(event.key.keysym.sym);
   else if(event.type==SDL_JOYBUTTONDOWN)pad_event(event.jbutton.button);
  }
  draw_screen(renderer);SDL_RenderPresent(renderer);SDL_UpdateWindowSurface(window);
  sceKernelUsleep(16000);
 }
 if(controller)SDL_JoystickClose(controller);if(renderer)SDL_DestroyRenderer(renderer);
 if(window)SDL_DestroyWindow(window);SDL_Quit();return 0;
}
