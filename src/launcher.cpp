// SPDX-License-Identifier: MIT
// Local launcher for original PS4 Multiboot. No kernel patches or disk writes.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <sys/stat.h>
#include <cerrno>
#include <dirent.h>
#include <cstdarg>
#ifdef NOBARA_PS4
#include <orbis/Net.h>
#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#include <SDL2/SDL.h>
#include "native_catalog.h"
#endif
static const unsigned PORT=9090;
static const size_t PAYLOAD_SIZE=538048; // Multiboot v1.5.0-beta.8, firmware 14.02
#ifdef NOBARA_PS4
static SDL_Window* window=nullptr;
static SDL_Renderer* renderer=nullptr;
static char status[160]="APP ABERTO - AGUARDANDO TESTE";
static int state=0; // 0 idle, 1 checked, 2 attempted, -1 error, 3 confirm
static char rows[16][192]={};
static int row_count=0;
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
    text_at("NOBARA LAUNCHER 0.1.3",110,64,10,240,245,255);
    text_at("FIRMWARE 14.02 - DIAGNOSTICO DE ACESSO E ARQUIVOS",110,205,5,130,190,255);
    text_at(status,110,257,5,state<0?255:180,state<0?135:240,155);
    for(int i=0;i<row_count;i++){
        bool bad=std::strstr(rows[i],"ERRO")||std::strstr(rows[i],"AUSENTE")||std::strstr(rows[i],"INVALIDO");
        text_at(rows[i],110,315+i*38,4,bad?255:205,bad?164:220,bad?150:235);
    }
    text_at(state==3?"X: CONFIRMAR BOOT - O: CANCELAR":state==1?"X: REVERIFICAR - TRIANGULO: PREPARAR BOOT":"X: VERIFICAR ACESSO E ARQUIVOS",110,940,5,235,240,250);
    text_at("O: SAIR - SEM BOOT AUTOMATICO",110,996,4,180,190,205);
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
static void report(const char* fmt,...) {
    char msg[192]={};
    va_list ap;va_start(ap,fmt);std::vsnprintf(msg,sizeof(msg),fmt,ap);va_end(ap);
    std::puts(msg);
#ifdef NOBARA_PS4
    if(row_count<16)std::snprintf(rows[row_count++],sizeof(rows[0]),"%s",msg);
    FILE* f=std::fopen("/data/nobara-launcher.log","a");
    if(f){std::fprintf(f,"%s\n",msg);std::fclose(f);}
#endif
}
struct Probe { const char* reason; int error; uint64_t bytes; bool ok()const{return reason==nullptr;} };
static Probe inspect(const char* p,uint64_t min,uint64_t exact=0,long off=0,const unsigned char* magic=nullptr,size_t magic_n=0) {
    struct stat st={};
    if(stat(p,&st)!=0){
        const int e=errno?errno:EIO;
        return {e==ENOENT?"AUSENTE":(e==EACCES||e==EPERM?"ERRO ACESSO":"ERRO STAT"),e,0};
    }
    if(!S_ISREG(st.st_mode)||st.st_size<0)return {"INVALIDO TIPO",0,0};
    const uint64_t size=static_cast<uint64_t>(st.st_size);
    if(size<min||(exact&&size!=exact))return {"INVALIDO TAMANHO",0,size};
    FILE* f=std::fopen(p,"rb");
    if(!f){int e=errno?errno:EIO;return {"ERRO ABRIR",e,size};}
    unsigned char b[8]={};
    const size_t want=magic?magic_n:1;
    int e=0;const char* reason=nullptr;
    if(want>sizeof(b)||std::fseek(f,off,SEEK_SET)!=0){e=errno?errno:EIO;reason="ERRO SEEK";}
    else if(std::fread(b,1,want,f)!=want){e=std::ferror(f)?(errno?errno:EIO):0;reason=e?"ERRO LEITURA":"INVALIDO TRUNCADO";}
    else if(magic&&std::memcmp(b,magic,want))reason="INVALIDO ASSINATURA";
    std::fclose(f);
    return {reason,e,size};
}
static void show_probe(const char* name,const Probe& p) {
    report("%s: %s - %llu B - ERRNO %d",name,p.ok()?"OK":p.reason,(unsigned long long)p.bytes,p.error);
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
    const Probe kernel=inspect(p.kernel,0x206,0,0x202,hdr,sizeof(hdr));
    const Probe init=inspect(p.initramfs,10,0,0,gz,sizeof(gz));
    const Probe args=inspect(p.args,1);
    const Probe rootfs=inspect(p.rootfs,12,0,0,xz,sizeof(xz));
    const Probe image=inspect(p.image,1);
    const Probe payload=inspect(p.payload,PAYLOAD_SIZE,PAYLOAD_SIZE);
    show_probe("BZIMAGE",kernel);show_probe("INITRAMFS",init);show_probe("BOOTARGS",args);
    show_probe("NOBARA ROOTFS",rootfs);show_probe("NOBARA IMG",image);show_probe("PAYLOAD 14.02",payload);
    if(!kernel.ok())return "BZIMAGE: VER DIAGNOSTICO";
    if(!init.ok())return "INITRAMFS: VER DIAGNOSTICO";
    if(!args.ok())return "BOOTARGS: VER DIAGNOSTICO";
    if(!rootfs.ok()&&!image.ok())return "NOBARA: VER ROOTFS E IMG";
    if(!payload.ok())return "PAYLOAD 14.02: VER DIAGNOSTICO";
    return nullptr;
}
#ifdef NOBARA_PS4
static int dir_probe(const char* path) {
    std::vector<std::string> names;
    const int native=usbfix_native_list_directory(path,names);
    DIR* d=opendir(path);
    int posix=d?0:(errno?errno:EIO);
    if(d){errno=0;(void)readdir(d);posix=errno;closedir(d);}
    report("%s: NATIVE %d - POSIX %d",path,native,posix);
    return native==0&&posix==0?0:(native?native:-posix);
}
static bool diagnose(Paths& p) {
    row_count=0;
    const UsbfixGoldhenAccess a=usbfix_request_goldhen_access();
    report("GH SDK %lld CF %llu REQ %d RET %lld CF %llu",(long long)a.sdk,(unsigned long long)a.sdk_cf,(int)a.access_attempted,(long long)a.access,(unsigned long long)a.access_cf);
    report("GOLDHEN: %s",a.acknowledged()?"ACESSO CONFIRMADO":"ERRO ACESSO NAO CONFIRMADO");
    const int data=dir_probe("/data");
    const int home=dir_probe("/user/home");
    const int boot=dir_probe("/data/linux/boot");
    const int payloads=dir_probe("/data/payloads");
    (void)dir_probe("/mnt/usb0"); // optional, never blocks
    if(!paths(p,"")){notify("CAMINHO INVALIDO");return false;}
    const char* err=validate(p);
    if(!a.acknowledged()){notify("GOLDHEN NAO CONFIRMADO - BOOT BLOQUEADO");return false;}
    if(data||home||boot||payloads){notify("ACESSO A DIRETORIOS FALHOU - BOOT BLOQUEADO");return false;}
    if(err){notify(err);return false;}
    notify("ARQUIVOS OK - INTEGRIDADE COMPLETA NAO TESTADA");return true;
}
#endif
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
    notify("INICIANDO INTERFACE SDL");
    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK)!=0){notify(SDL_GetError());return 1;}
    window=SDL_CreateWindow("Nobara Launcher",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,1920,1080,0);
    if(!window){notify(SDL_GetError());SDL_Quit();return 2;}
    SDL_Surface* surface=SDL_GetWindowSurface(window);
    if(!surface){notify(SDL_GetError());SDL_DestroyWindow(window);window=nullptr;SDL_Quit();return 3;}
    renderer=SDL_CreateSoftwareRenderer(surface);
    if(!renderer){notify(SDL_GetError());SDL_DestroyWindow(window);window=nullptr;SDL_Quit();return 4;}
    SDL_Joystick* joy=SDL_NumJoysticks()>0?SDL_JoystickOpen(0):nullptr;
    notify("APP ABERTO - X PARA VERIFICAR");
    bool running=true;
    while(running) {
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            bool press=(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==0)||(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_RETURN);
            bool cancel=(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==1)||(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE);
            bool triangle=(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==3)||(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_t);
            if(e.type==SDL_QUIT)running=false;
            if(cancel){if(state==3){state=1;notify("BOOT CANCELADO");}else running=false;}
            if(triangle&&running&&state==1){state=3;notify("CONFIRME SOMENTE SE ESTIVER PRONTO PARA O BOOT");}
            if(press&&running&&state!=2){
                if(state==3){
                    state=2;
                    notify("REVALIDANDO ACESSO E ARQUIVOS ANTES DO BOOT");
                    if(!diagnose(p)){state=-1;draw();}
                    else {notify("PREPARANDO PAYLOAD 14.02");int rc=launch(p);if(rc!=0){state=-1;draw();}}
                } else {
                    notify("VERIFICANDO ACESSO E ARQUIVOS");
                    state=diagnose(p)?1:-1;draw();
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
