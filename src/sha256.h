// SPDX-License-Identifier: MIT
// Portable streaming SHA-256 (FIPS 180-4); no PS4-specific crypto ABI.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdio>

class Sha256 {
    uint32_t h[8]={0x6a09e667U,0xbb67ae85U,0x3c6ef372U,0xa54ff53aU,
                    0x510e527fU,0x9b05688cU,0x1f83d9abU,0x5be0cd19U};
    unsigned char buf[64]={};
    size_t used=0;
    uint64_t total=0;
    static uint32_t r(uint32_t x,unsigned n){return (x>>n)|(x<<(32-n));}
    void block(const unsigned char* p){
        static const uint32_t k[64]={
            0x428a2f98U,0x71374491U,0xb5c0fbcfU,0xe9b5dba5U,0x3956c25bU,0x59f111f1U,0x923f82a4U,0xab1c5ed5U,
            0xd807aa98U,0x12835b01U,0x243185beU,0x550c7dc3U,0x72be5d74U,0x80deb1feU,0x9bdc06a7U,0xc19bf174U,
            0xe49b69c1U,0xefbe4786U,0x0fc19dc6U,0x240ca1ccU,0x2de92c6fU,0x4a7484aaU,0x5cb0a9dcU,0x76f988daU,
            0x983e5152U,0xa831c66dU,0xb00327c8U,0xbf597fc7U,0xc6e00bf3U,0xd5a79147U,0x06ca6351U,0x14292967U,
            0x27b70a85U,0x2e1b2138U,0x4d2c6dfcU,0x53380d13U,0x650a7354U,0x766a0abbU,0x81c2c92eU,0x92722c85U,
            0xa2bfe8a1U,0xa81a664bU,0xc24b8b70U,0xc76c51a3U,0xd192e819U,0xd6990624U,0xf40e3585U,0x106aa070U,
            0x19a4c116U,0x1e376c08U,0x2748774cU,0x34b0bcb5U,0x391c0cb3U,0x4ed8aa4aU,0x5b9cca4fU,0x682e6ff3U,
            0x748f82eeU,0x78a5636fU,0x84c87814U,0x8cc70208U,0x90befffaU,0xa4506cebU,0xbef9a3f7U,0xc67178f2U};
        uint32_t w[64];
        for(unsigned i=0;i<16;++i){unsigned j=4*i;w[i]=(uint32_t(p[j])<<24)|(uint32_t(p[j+1])<<16)|(uint32_t(p[j+2])<<8)|uint32_t(p[j+3]);}
        for(unsigned i=16;i<64;++i){
            uint32_t a=w[i-15],b=w[i-2];
            w[i]=w[i-16]+(r(a,7)^r(a,18)^(a>>3))+w[i-7]+(r(b,17)^r(b,19)^(b>>10));
        }
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],z=h[7];
        for(unsigned i=0;i<64;++i){
            uint32_t t1=z+(r(e,6)^r(e,11)^r(e,25))+((e&f)^(~e&g))+k[i]+w[i];
            uint32_t t2=(r(a,2)^r(a,13)^r(a,22))+((a&b)^(a&c)^(b&c));
            z=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
        }
        h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=z;
    }
public:
    void update(const unsigned char* p,size_t n){
        total+=n;
        while(n){
            size_t take=64-used;if(take>n)take=n;
            std::memcpy(buf+used,p,take);used+=take;p+=take;n-=take;
            if(used==64){block(buf);used=0;}
        }
    }
    void finish(char out[65]){
        const uint64_t bits=total*8;
        buf[used++]=0x80;
        if(used>56){std::memset(buf+used,0,64-used);block(buf);used=0;}
        std::memset(buf+used,0,56-used);
        for(unsigned i=0;i<8;++i)buf[63-i]=static_cast<unsigned char>(bits>>(8*i));
        block(buf);
        const char hex[]="0123456789abcdef";
        for(unsigned i=0;i<32;++i){unsigned v=(h[i/4]>>(24-8*(i%4)))&255;out[2*i]=hex[v>>4];out[2*i+1]=hex[v&15];}
        out[64]=0;
    }
};
// Bounded read; check EOF as well as byte count. No writes.
inline bool sha256_file(const char* path,uint64_t limit,char out[65],uint64_t& bytes){
    bytes=0;out[0]=0;
    FILE* f=std::fopen(path,"rb");if(!f)return false;
    Sha256 s;
    unsigned char buf[16384];
    bool ok=true;
    for(;;){
        size_t n=std::fread(buf,1,sizeof(buf),f);
        if(n>limit-bytes){ok=false;break;}
        if(n){bytes+=n;s.update(buf,n);}
        if(n<sizeof(buf)){ok=std::feof(f)&&!std::ferror(f);break;}
    }
    if(std::fclose(f)!=0)ok=false;
    if(ok)s.finish(out);
    return ok;
}
