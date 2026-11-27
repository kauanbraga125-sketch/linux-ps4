// SPDX-License-Identifier: MIT
// Local launcher for original PS4 Multiboot. No kernel patches or disk writes.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <sys/stat.h>
#ifdef NOBARA_PS4
#include <orbis/Net.h>
#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#include <SDL2/SDL.h>
#endif
static const unsigned PORT=9090;
static const size_t PAYLOAD_SIZE=538048; // Multiboot v1.5.0-beta.8, firmware 14.02
#ifdef NOBARA_PS4
static SDL_Window* window=nullptr;
static SDL_Renderer* renderer=nullptr;
static char status[160]="APP ABERTO - AGUARDANDO TESTE";
static int state=0; // 0 idle, 1 checked, 2 attempted, -1 error
static const char* glyphs[]={
"01110100011000111111100011000110001","11110100011000111110100011000111110",
"01111100001000010000100001000001111","11110100011000110001100011000111110",
"11111100001000011110100001000011111","11111100001000011110100001000010000",
"01111100001000010111100011000101111","10001100011000111111100011000110001",
"11111001000010000100001000010011111","00111000100001000010100101001001100",
"10001100101010011000101001001010001","10000100001000010000100001000011111",
"10001110111010110101100011000110001","10001110011010110011100011000110001",
"01110100011000110001100011000101110","11110100011000111110100001000010000",
"01110100011000110001101011001001101","11110100011000111110101001001010001",
"01111100001000001110000010000111110","11111001000010000100001000010000100",
"10001100011000110001100011000101110","10001100011000110001100010101000100",
"10001100011000110101101011101110001","10001100010101000100010101000110001",
"10001100010101000100001000010000100","11111000010001000100010001000011111",
"01110100011001110101110011000101110","00100011000010000100001000010001110",
"01110100010000100010001000100011111","11110000010000101110000010000111110",
"00010001100101010010111110001000010","11111100001000011110000010000111110",
"01110100001000011110100011000101110","11111000010001000100010000100001000",
"01110100011000101110100011000101110","01110100011000101111000010000101110"
};
static void text_at(const char* str,int x,int y,int scale,int red,int green,int blue) {
    SDL_SetRenderDrawColor(renderer,red,green,blue,255);
    int start=x;
    for(const char* p=str;*p;p++){
        if(x>1780){x=start;y+=9*scale;}
        char c=*p;if(c>='a'&&c<='z')c=char(c-'a'+'A');
        const char* g=nullptr;
        if(c>='A'&&c<='Z')g=glyphs[c-'A'];
        else if(c>='0'&&c<='9')g=glyphs[26+c-'0'];
        else if(c=='-')g="00000000000000011111000000000000000";
        else if(c=='.')g="00000000000000000000000000011000110";
        else if(c==':')g="00000001100011000000001100011000000";
        else if(c=='/')g="00001000010001000100010001000010000";
        else if(c=='_')g="00000000000000000000000000000011111";
        if(g)for(int row=0;row<7;row++)for(int col=0;col<5;col++)if(g[row*5+col]=='1'){
            SDL_Rect rect={x+col*scale,y+row*scale,scale,scale};SDL_RenderFillRect(renderer,&rect);
        }
        x+=6*scale;
    }
}
static void draw() {
    if(!renderer||!window)return;
    SDL_SetRenderDrawColor(renderer,12,20,32,255);SDL_RenderClear(renderer);
    SDL_Rect banner={0,0,1920,180};SDL_SetRenderDrawColor(renderer,32,67,112,255);SDL_RenderFillRect(renderer,&banner);
    text_at("NOBARA LAUNCHER 0.1.2",110,64,10,240,245,255);
    text_at("FIRMWARE 14.02 - DIAGNOSTICO",110,245,7,130,190,255);
    text_at(status,110,400,6,state<0?255:180,state<0?135:240,155);
    text_at(state==1?"X: CONFIRMAR BOOT LINUX":"X: VERIFICAR ARQUIVOS",110,780,7,235,240,250);
    text_at("O: SAIR - NENHUM BOOT AUTOMATICO",110,880,6,180,190,205);
    SDL_RenderPresent(renderer);SDL_UpdateWindowSurface(window);
}
#endif
static void notify(const char* msg) {
    std::puts(msg);
#ifdef NOBARA_PS4
    std::snprintf(status,sizeof(status),"%s",msg);
    FILE* log=std::fopen("/data/nobara-launcher.log","a");
    if(log){std::fprintf(log,"%s\n",msg);std::fclose(log);}
    draw();
#endif
}
static bool regular(const char* p,size_t min) {
    struct stat st={};
    return stat(p,&st)==0 && S_ISREG(st.st_mode) && st.st_size>=0 && static_cast<uint64_t>(st.st_size)>=min;
}
static bool signature(const char* p,long off,const unsigned char* expected,size_t n) {
    FILE* f=std::fopen(p,"rb"); if(!f) return false;
    unsigned char b[8]={};
    bool ok=n<=sizeof(b) && std::fseek(f,off,SEEK_SET)==0 && std::fread(b,1,n,f)==n && !std::memcmp(b,expected,n);
    std::fclose(f); return ok;
}
struct Paths { char kernel[1024],initramfs[1024],args[1024],rootfs[1024],image[1024],payload[1024]; };
static bool path(char* out,size_t n,const char* prefix,const char* suffix) {
    int r=std::snprintf(out,n,"%s%s",prefix,suffix); return r>=0 && static_cast<size_t>(r)<n;
}
static bool paths(Paths& p,const char* pre) {
    return path(p.kernel,sizeof(p.kernel),pre,"/data/linux/boot/bzImage")
        && path(p.initramfs,sizeof(p.initramfs),pre,"/data/linux/boot/initramfs.cpio.gz")
        && path(p.args,sizeof(p.args),pre,"/data/linux/boot/bootargs.txt")
        && path(p.rootfs,sizeof(p.rootfs),pre,"/user/home/nobara-ps4-rootfs.tar.xz")
        && path(p.image,sizeof(p.image),pre,"/user/home/nobara-ps4.img")
        && path(p.payload,sizeof(p.payload),pre,"/data/payloads/linux-2048mb-14.02.bin");
}
static const char* validate(const Paths& p) {
    const unsigned char hdr[]={'H','d','r','S'},gz[]={0x1f,0x8b},xz[]={0xfd,0x37,0x7a,0x58,0x5a,0};
    if(!regular(p.kernel,0x206)||!signature(p.kernel,0x202,hdr,sizeof(hdr))) return "Kernel bzImage ausente ou invalido.";
    if(!regular(p.initramfs,10)||!signature(p.initramfs,0,gz,sizeof(gz))) return "initramfs.cpio.gz ausente ou invalido.";
    if(!regular(p.args,1)) return "bootargs.txt ausente ou vazio.";
    if(!regular(p.image,1)&&!(regular(p.rootfs,12)&&signature(p.rootfs,0,xz,sizeof(xz)))) return "Nobara ausente: copie nobara-ps4-rootfs.tar.xz.";
    struct stat st={};
    if(stat(p.payload,&st)!=0||!S_ISREG(st.st_mode)||st.st_size!=static_cast<decltype(st.st_size)>(PAYLOAD_SIZE)) return "Use linux-2048mb-14.02.bin original (538048 bytes).";
    return nullptr;
}
#ifdef NOBARA_PS4
static int launch(const Paths& p) {
    FILE* f=std::fopen(p.payload,"rb"); if(!f){notify("Falha ao abrir payload.");return 1;}
    if(std::fseek(f,0,SEEK_END)!=0){std::fclose(f);notify("Falha ao medir payload.");return 1;}
    long len=std::ftell(f);
    if(len!=static_cast<long>(PAYLOAD_SIZE)||std::fseek(f,0,SEEK_SET)!=0){std::fclose(f);notify("Payload invalido.");return 1;}
    unsigned char* data=static_cast<unsigned char*>(std::malloc(static_cast<size_t>(len)));
    if(!data){std::fclose(f);notify("Memoria insuficiente.");return 1;}
    size_t n=std::fread(data,1,static_cast<size_t>(len),f);
    int extra=std::fgetc(f);
    bool ok=n==static_cast<size_t>(len)&&extra==EOF&&!std::ferror(f);
    std::fclose(f);
    if(!ok){std::free(data);notify("Falha de leitura.");return 1;}
    notify("CARREGANDO MODULO NET");
    int mod=static_cast<int>(sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET));
    if(mod<0){std::free(data);notify("FALHA MODULO NET");return 1;}
    notify("INICIALIZANDO REDE");
    int init=sceNetInit();
    if(init<0){char info[80];std::snprintf(info,sizeof(info),"NET INIT: %08X",static_cast<unsigned>(init));notify(info);}
    notify("ABRINDO SOCKET LOCAL");
    int fd=sceNetSocket("nobara-local",2,1,0);
    if(fd<0){std::free(data);notify("Falha ao criar socket.");return 1;}
    alignas(8) unsigned char addr[16]={16,2,static_cast<unsigned char>(PORT>>8),static_cast<unsigned char>(PORT&255),127,0,0,1};
    notify("CONECTANDO PAYLOADER PORTA 9090");
    if(sceNetConnect(fd,reinterpret_cast<const OrbisNetSockaddr*>(addr),sizeof(addr))<0){
        sceNetSocketClose(fd);std::free(data);notify("Ative o BinLoader no GoldHEN.");return 1;
    }
    notify("Iniciando carregador Linux.");
    size_t sent=0;
    while(sent<n){
        size_t count=n-sent>16384?16384:n-sent;
        int rc=sceNetSend(fd,data+sent,count,0);
        if(rc<=0||static_cast<size_t>(rc)>count)break;
        sent+=static_cast<size_t>(rc);
    }
    sceNetShutdown(fd,1);sceNetSocketClose(fd);std::free(data);
    if(sent!=n){notify("Envio incompleto. Verifique antes de repetir.");return 1;}
    notify("Payload enviado; boot ainda nao confirmado.");
    SDL_Delay(5000);
    return 0;
}
#endif
int main(int argc,char** argv) {
    Paths p={};
#ifdef NOBARA_PS4
    (void)argc;(void)argv;
    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK)!=0)return 1;
    window=SDL_CreateWindow("Nobara Launcher",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,1920,1080,0);
    if(!window){SDL_Quit();return 2;}
    SDL_Surface* surface=SDL_GetWindowSurface(window);
    if(!surface){SDL_DestroyWindow(window);SDL_Quit();return 3;}
    renderer=SDL_CreateSoftwareRenderer(surface);
    if(!renderer){SDL_DestroyWindow(window);SDL_Quit();return 4;}
    SDL_Joystick* joy=SDL_NumJoysticks()>0?SDL_JoystickOpen(0):nullptr;
    notify("APP ABERTO - X PARA VERIFICAR");
    bool running=true;
    while(running) {
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            bool press=(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==0)||(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_RETURN);
            if(e.type==SDL_QUIT||(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==1)||(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE))running=false;
            if(press&&running&&state!=2){
                if(state==1){
                    state=2;
                    notify("REVALIDANDO ARQUIVOS ANTES DO BOOT");
                    const char* err=validate(p);
                    if(err){state=-1;notify(err);}
                    else {notify("PREPARANDO PAYLOAD 14.02");int rc=launch(p);if(rc!=0){state=-1;draw();}}
                    // Do not retry automatically.
                } else {
                    notify("VERIFICANDO ARQUIVOS");
                    const char* err=paths(p,"")?validate(p):"CAMINHO INVALIDO";
                    state=err?-1:1;
                    notify(err?err:"ARQUIVOS OK - BOOT AINDA NAO INICIADO");
                }
            }
        }
        draw();SDL_Delay(33);
    }
    if(joy)SDL_JoystickClose(joy);
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();return 0;
#else
    if(argc!=2){std::fprintf(stderr,"Uso: %s DIRETORIO_DE_TESTE\n",argv[0]);return 2;}
    if(!paths(p,argv[1])){notify("Caminho muito longo.");return 2;}
    const char* err=validate(p);if(err){notify(err);return 1;}
    notify("Preflight OK (simulacao: nenhum payload foi enviado).");return 0;
#endif
}
