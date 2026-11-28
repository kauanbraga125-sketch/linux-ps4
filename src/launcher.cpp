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
#include <string>
#include <vector>
#include <algorithm>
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
struct BrowserEntry { std::string name; bool directory; };
static bool browsing=false;
static std::string browser_dir, saved_path;
static std::vector<BrowserEntry> browser_entries;
static size_t browser_index=0;
static const char* SELECTION_FILE="/data/nobara-launcher-selection.cfg";
static void draw_browser();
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
    text_at("NOBARA LAUNCHER 0.1.5",110,64,10,240,245,255);
    if(browsing){draw_browser();SDL_RenderPresent(renderer);SDL_UpdateWindowSurface(window);return;}
    text_at("FIRMWARE 14.02 - DIAGNOSTICO DE ACESSO E ARQUIVOS",110,205,5,130,190,255);
    text_at(status,110,257,5,state<0?255:180,state<0?135:240,155);
    for(int i=0;i<row_count;i++){
        bool bad=std::strstr(rows[i],"ERRO")||std::strstr(rows[i],"AUSENTE")||std::strstr(rows[i],"INVALIDO");
        text_at(rows[i],110,315+i*38,4,bad?255:205,bad?164:220,bad?150:235);
    }
    text_at(state==3?"X: CONFIRMAR BOOT - O: CANCELAR":state==1?"X: REVERIFICAR - TRIANGULO: PREPARAR BOOT":"X: VERIFICAR ACESSO E ARQUIVOS",110,940,5,235,240,250);
    text_at("QUADRADO: LOCALIZAR NOBARA - O: SAIR",110,996,4,180,190,205);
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
    if(!S_ISREG(st.st_mode))return {"INVALIDO TIPO",0,0};
    // Firmware 14.02 hardware report: stat.st_size appears to expose block
    // counts through this SDK ABI. Measure bytes on the opened file instead.
    // Both the PS4 and supported host test target use 64-bit long.
    static_assert(sizeof(long)>=8,"64-bit file offsets required");
    FILE* f=std::fopen(p,"rb");
    if(!f){const int e=errno?errno:EIO;return {"ERRO ABRIR",e,0};}
    errno=0;
    if(std::fseek(f,0,SEEK_END)!=0){
        const int e=errno?errno:EIO;std::fclose(f);return {"ERRO MEDIR SEEK",e,0};
    }
    errno=0;
    const long len=std::ftell(f);
    if(len<0){
        const int e=errno?errno:EIO;std::fclose(f);return {"ERRO MEDIR TELL",e,0};
    }
    const uint64_t size=static_cast<uint64_t>(len);
    if(size<min||(exact&&size!=exact)){std::fclose(f);return {"INVALIDO TAMANHO",0,size};}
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
static bool ends(const std::string& s,const char* suffix) {
    const size_t n=std::strlen(suffix);
    return s.size()>=n&&s.compare(s.size()-n,n,suffix)==0;
}
#ifdef NOBARA_PS4
static bool candidate(const std::string& s) {
    return ends(s,".tar.xz")||ends(s,".tar.gz")||ends(s,".tar.bz2")||ends(s,".img");
}
#endif
static bool multiboot_path(const std::string& file,const std::string& prefix="") {
    const std::string home=prefix+"/user/home/";
    if(file.compare(0,home.size(),home)!=0||file.find('/',home.size())!=std::string::npos)return false;
    const std::string name=file.substr(home.size());
    return ends(name,"-ps4-rootfs.tar.xz")||ends(name,"-ps4-rootfs.tar.gz")||
        ends(name,"-ps4-rootfs.tar.bz2")||ends(name,"-ps4.img");
}
static Probe inspect_distribution(const std::string& file) {
    const unsigned char xz[]={0xfd,0x37,0x7a,0x58,0x5a,0},gz[]={0x1f,0x8b},bz[]={0x42,0x5a,0x68},ext4[]={0x53,0xef};
    if(ends(file,".tar.xz"))return inspect(file.c_str(),12,0,0,xz,sizeof(xz));
    if(ends(file,".tar.gz"))return inspect(file.c_str(),10,0,0,gz,sizeof(gz));
    if(ends(file,".tar.bz2"))return inspect(file.c_str(),10,0,0,bz,sizeof(bz));
    if(ends(file,".img"))return inspect(file.c_str(),1082,0,1080,ext4,sizeof(ext4));
    return {"INVALIDO EXTENSAO",0,0};
}
static const char* validate(const Paths& p,const std::string& selected="",const std::string& prefix="") {
    const unsigned char hdr[]={'H','d','r','S'},gz[]={0x1f,0x8b};
    const Probe kernel=inspect(p.kernel,0x206,0,0x202,hdr,sizeof(hdr));
    const Probe init=inspect(p.initramfs,10,0,0,gz,sizeof(gz));
    const Probe args=inspect(p.args,1);
    const Probe rootfs=inspect_distribution(p.rootfs);
    const Probe image=inspect_distribution(p.image);
    const std::string root_base=std::string(p.rootfs).substr(0,std::strlen(p.rootfs)-2);
    const Probe root_gz=inspect_distribution(root_base+"gz");
    const Probe root_bz=inspect_distribution(root_base+"bz2");
    const Probe payload=inspect(p.payload,PAYLOAD_SIZE,PAYLOAD_SIZE);
    show_probe("BZIMAGE",kernel);show_probe("INITRAMFS",init);show_probe("BOOTARGS",args);
    show_probe("NOBARA ROOTFS XZ",rootfs);show_probe("NOBARA IMG",image);show_probe("PAYLOAD 14.02",payload);
    if(!rootfs.ok()&&!image.ok()){
        show_probe("NOBARA ROOTFS GZ",root_gz);show_probe("NOBARA ROOTFS BZ2",root_bz);
    }
    bool selected_ok=false;
    if(!selected.empty()){
        const Probe manual=inspect_distribution(selected);
        show_probe("ARQUIVO SELECIONADO",manual);
        const bool supported=multiboot_path(selected,prefix);
        report("CAMINHO MULTIBOOT: %s",supported?"OK":"FORA DE USER HOME OU NOME INVALIDO");
        selected_ok=manual.ok()&&supported;
        if(!selected_ok)return "SELECAO INVALIDA: QUADRADO PARA TROCAR OU LIMPAR";
    }
    if(!kernel.ok())return "BZIMAGE: VER DIAGNOSTICO";
    if(!init.ok())return "INITRAMFS: VER DIAGNOSTICO";
    if(!args.ok())return "BOOTARGS: VER DIAGNOSTICO";
    if(!rootfs.ok()&&!image.ok()&&!root_gz.ok()&&!root_bz.ok()&&!selected_ok)return "NOBARA: QUADRADO PARA LOCALIZAR";
    if(!payload.ok())return "PAYLOAD 14.02: VER DIAGNOSTICO";
    return nullptr;
}
#ifdef NOBARA_PS4
static std::string clipped(const std::string& s,size_t n=68) {
    if(s.size()<=n)return s;
    return s.substr(0,n/2-2)+"..."+s.substr(s.size()-n/2+1);
}
static bool valid_saved_path(const std::string& path) {
    if(path.empty()||path[0]!='/'||path.size()>768||!candidate(path)||path.find("/../")!=std::string::npos)return false;
    for(unsigned char c:path)if(c<32||c==127)return false;
    return true;
}
static std::string load_selection() {
    FILE* f=std::fopen(SELECTION_FILE,"rb");
    if(!f)return "";
    char buf[1024]={};
    const size_t n=std::fread(buf,1,sizeof(buf)-1,f);
    const int extra=std::fgetc(f);const bool ok=!std::ferror(f)&&extra==EOF;
    std::fclose(f);
    if(!ok||!n)return "";
    std::string s(buf,n);
    if(!s.empty()&&s.back()=='\n')s.pop_back();
    return valid_saved_path(s)?s:"";
}
static bool persist_selection(const std::string& p) {
    if(!p.empty()&&!valid_saved_path(p))return false;
    const char* tmp="/data/nobara-launcher-selection.cfg.tmp";
    FILE* f=std::fopen(tmp,"wb");
    if(!f)return false;
    bool ok=std::fwrite(p.data(),1,p.size(),f)==p.size()&&std::fputc('\n',f)!=EOF;
    if(std::fclose(f)!=0)ok=false;
    if(ok&&std::rename(tmp,SELECTION_FILE)==0)return true;
    std::remove(tmp);return false;
}
static void browser_load(const std::string& dir) {
    browser_entries.clear();browser_dir=dir;browser_index=0;
    if(dir.empty()){
        browser_entries.push_back({"/user/home",true});browser_entries.push_back({"/data",true});
        for(int i=0;i<8;i++){char usb[24];std::snprintf(usb,sizeof(usb),"/mnt/usb%d",i);browser_entries.push_back({usb,true});}
        return;
    }
    std::vector<std::string> names;
    const int rc=usbfix_native_list_directory(dir,names);
    if(rc){char msg[96];std::snprintf(msg,sizeof(msg),"ERRO LISTAR PASTA: %d - O PARA VOLTAR",rc);notify(msg);return;}
    for(const auto& name:names){
        const std::string full=dir+"/"+name;
        if(full.size()>768||name=="."||name==".."||name.find('/')!=std::string::npos)continue;
        struct stat st={};
        if(stat(full.c_str(),&st)!=0)continue;
        if(S_ISDIR(st.st_mode))browser_entries.push_back({name,true});
        else if(S_ISREG(st.st_mode)&&candidate(name))browser_entries.push_back({name,false});
    }
    std::sort(browser_entries.begin(),browser_entries.end(),[](const BrowserEntry& a,const BrowserEntry& b){
        return a.directory!=b.directory?a.directory>b.directory:a.name<b.name;
    });
}
static void draw_browser() {
    text_at("LOCALIZAR NOBARA",110,205,6,130,190,255);
    const std::string location=browser_dir.empty()?"ESCOLHA UM DISPOSITIVO OU PASTA":clipped(browser_dir);
    text_at(location.c_str(),110,266,4,225,235,245);
    const size_t first=browser_index>=10?browser_index-9:0;
    for(size_t i=first;i<browser_entries.size()&&i<first+10;i++){
        const BrowserEntry& e=browser_entries[i];
        const int y=320+int(i-first)*51;
        if(i==browser_index){
            SDL_Rect r={90,y-7,1740,48};SDL_SetRenderDrawColor(renderer,37,72,115,255);SDL_RenderFillRect(renderer,&r);
        }
        const std::string line=std::string(e.directory?"PASTA: ":"ARQUIVO: ")+clipped(e.name,60);
        text_at(line.c_str(),110,y,4,235,240,250);
    }
    text_at(clipped(status,68).c_str(),110,850,4,240,200,155);
    text_at("CIMA BAIXO: MOVER - X: ABRIR OU ESCOLHER - O: VOLTAR",110,920,4,220,235,245);
    text_at("TRIANGULO: LIMPAR CAMINHO SALVO - QUADRADO: SAIR",110,978,4,180,190,205);
}
static void browser_start() {
    const UsbfixGoldhenAccess a=usbfix_request_goldhen_access();
    if(!a.acknowledged()){state=-1;notify("ACESSO GOLDHEN NAO CONFIRMADO");return;}
    saved_path=load_selection();
    browsing=true;state=0;
    notify("SELECIONE UM ARQUIVO TAR OU IMG");
    browser_load("");
}
static void browser_back() {
    if(browser_dir.empty()){browsing=false;notify("X PARA VERIFICAR ARQUIVOS");return;}
    const size_t slash=browser_dir.find_last_of('/');
    if(browser_dir=="/user/home"||browser_dir=="/data"||(browser_dir.compare(0,8,"/mnt/usb")==0&&browser_dir.size()==9)){
        browser_load("");return;
    }
    browser_load(slash==0?"":browser_dir.substr(0,slash));
}
static void browser_pick() {
    if(browser_index>=browser_entries.size())return;
    const BrowserEntry item=browser_entries[browser_index];
    const std::string full=browser_dir.empty()?item.name:browser_dir+"/"+item.name;
    if(item.directory){notify("ABRINDO PASTA");browser_load(full);return;}
    if(!valid_saved_path(full)){notify("CAMINHO INVALIDO");return;}
    const Probe p=inspect_distribution(full);
    if(!p.ok()){notify(p.reason);return;}
    if(!persist_selection(full)){notify("ERRO SALVAR CONFIGURACAO - VERIFIQUE DATA");return;}
    saved_path=full;browsing=false;state=0;
    notify(multiboot_path(full)?"CAMINHO SALVO - X PARA VERIFICAR":"CAMINHO SALVO - MULTIBOOT REQUER USER HOME E NOME CORRETO");
}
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
    saved_path=a.acknowledged()?load_selection():"";
    const char* err=validate(p,saved_path);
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
    notify("APP ABERTO - X VERIFICAR - QUADRADO LOCALIZAR");
    bool running=true;
    while(running) {
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            bool press=(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==0)||(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_RETURN);
            bool cancel=(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==1)||(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE);
            bool triangle=(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==3)||(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_t);
            bool square=(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==2)||(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_s);
            bool up=(e.type==SDL_JOYBUTTONDOWN&&(e.jbutton.button==11||e.jbutton.button==15))||(e.type==SDL_JOYHATMOTION&&(e.jhat.value&SDL_HAT_UP))||(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_UP);
            bool down=(e.type==SDL_JOYBUTTONDOWN&&(e.jbutton.button==12||e.jbutton.button==16))||(e.type==SDL_JOYHATMOTION&&(e.jhat.value&SDL_HAT_DOWN))||(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_DOWN);
            if(e.type==SDL_QUIT)running=false;
            if(!running)break;
            if(browsing){
                if(cancel)browser_back();
                else if(square){browsing=false;state=0;notify("X PARA VERIFICAR");}
                else if(triangle){
                    if(persist_selection("")){saved_path.clear();browsing=false;state=0;notify("CAMINHO LIMPO - X PARA BUSCA PADRAO");}
                    else notify("ERRO AO LIMPAR CONFIGURACAO");
                }
                else if(up&&browser_index>0)--browser_index;
                else if(down&&browser_index+1<browser_entries.size())++browser_index;
                else if(press)browser_pick();
                continue;
            }
            if(square&&state!=2&&state!=3){browser_start();continue;}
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
    if(argc!=2&&argc!=3){std::fprintf(stderr,"Uso: %s DIRETORIO_DE_TESTE [ARQUIVO_SELECIONADO]\n",argv[0]);return 2;}
    if(!paths(p,argv[1])){notify("Caminho muito longo.");return 2;}
    const char* err=validate(p,argc==3?argv[2]:"",argv[1]);if(err){notify(err);return 1;}
    notify("Preflight OK (simulacao: nenhum payload foi enviado).");return 0;
#endif
}
