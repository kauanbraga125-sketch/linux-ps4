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
#endif
static const unsigned PORT=9090;
static const size_t PAYLOAD_SIZE=538048; // Multiboot v1.5.0-beta.8, firmware 14.02
static void notify(const char* msg) {
    std::puts(msg);
#ifdef NOBARA_PS4
    OrbisNotificationRequest req={};
    req.targetId=-1;
    std::snprintf(req.message,sizeof(req.message),"%s",msg);
    sceKernelSendNotificationRequest(0,&req,sizeof(req),0);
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
    sceNetInit();
    int fd=sceNetSocket("nobara-local",2,1,0);
    if(fd<0){std::free(data);notify("Falha ao criar socket.");return 1;}
    alignas(8) unsigned char addr[16]={16,2,static_cast<unsigned char>(PORT>>8),static_cast<unsigned char>(PORT&255),127,0,0,1};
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
    sceKernelUsleep(5000000);
    return 0;
}
#endif
int main(int argc,char** argv) {
    Paths p={};
#ifdef NOBARA_PS4
    (void)argc;(void)argv; const char* pre="";
#else
    if(argc!=2){std::fprintf(stderr,"Uso: %s DIRETORIO_DE_TESTE\n",argv[0]);return 2;}
    const char* pre=argv[1];
#endif
    if(!paths(p,pre)){notify("Caminho muito longo.");return 2;}
    const char* err=validate(p);if(err){notify(err);return 1;}
#ifdef NOBARA_PS4
    return launch(p);
#else
    notify("Preflight OK (simulacao: nenhum payload foi enviado).");return 0;
#endif
}
