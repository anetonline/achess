/* SHA-256 (FIPS 180-4) and HMAC-SHA-256 (RFC 2104).  From PUMPKO (A-Net Online BBS). */
#ifndef PUMPKO_SHA256_H
#define PUMPKO_SHA256_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
typedef struct {uint32_t h[8];uint64_t bytes;unsigned char block[64];size_t used;} SHA;
static uint32_t rr(uint32_t x,unsigned n){return (x>>n)|(x<<(32-n));}
static void sha_block(SHA*s,const unsigned char*p){
 static const uint32_t k[64]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
 uint32_t w[64],a,b,c,d,e,f,g,h,t,u;unsigned i;
 for(i=0;i<16;i++)w[i]=((uint32_t)p[4*i]<<24)|((uint32_t)p[4*i+1]<<16)|((uint32_t)p[4*i+2]<<8)|p[4*i+3];
 for(i=16;i<64;i++)w[i]=w[i-16]+(rr(w[i-15],7)^rr(w[i-15],18)^(w[i-15]>>3))+w[i-7]+(rr(w[i-2],17)^rr(w[i-2],19)^(w[i-2]>>10));
 a=s->h[0];b=s->h[1];c=s->h[2];d=s->h[3];e=s->h[4];f=s->h[5];g=s->h[6];h=s->h[7];
 for(i=0;i<64;i++){t=h+(rr(e,6)^rr(e,11)^rr(e,25))+((e&f)^(~e&g))+k[i]+w[i];u=(rr(a,2)^rr(a,13)^rr(a,22))+((a&b)^(a&c)^(b&c));h=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+u;}
 s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;s->h[4]+=e;s->h[5]+=f;s->h[6]+=g;s->h[7]+=h;
}
static void sha_init(SHA*s){static const uint32_t h[]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};memcpy(s->h,h,sizeof h);s->bytes=0;s->used=0;}
static void sha_add(SHA*s,const void*data,size_t n){const unsigned char*p=data;s->bytes+=n;while(n){size_t m=64-s->used;if(m>n)m=n;memcpy(s->block+s->used,p,m);s->used+=m;p+=m;n-=m;if(s->used==64){sha_block(s,s->block);s->used=0;}}}
static void sha_end(SHA*s,unsigned char out[32]){uint64_t bits=s->bytes*8;unsigned i;s->block[s->used++]=128;if(s->used>56){memset(s->block+s->used,0,64-s->used);sha_block(s,s->block);s->used=0;}memset(s->block+s->used,0,56-s->used);for(i=0;i<8;i++)s->block[63-i]=(unsigned char)(bits>>(8*i));sha_block(s,s->block);for(i=0;i<32;i++)out[i]=(unsigned char)(s->h[i/4]>>(24-8*(i%4)));}
static void hex_digest(const unsigned char*d,char out[65]){static const char x[]="0123456789abcdef";unsigned i;for(i=0;i<32;i++){out[2*i]=x[d[i]>>4];out[2*i+1]=x[d[i]&15];}out[64]=0;}
static inline void sha_hex(const void*p,size_t n,char out[65]){SHA s;unsigned char d[32];sha_init(&s);sha_add(&s,p,n);sha_end(&s,d);hex_digest(d,out);}
static void hmac_hex(const char*key,const void*p,size_t n,char out[65]){unsigned char k[64]={0},pad[64],d[32];SHA s;size_t len=strlen(key),i;if(len>64){sha_init(&s);sha_add(&s,key,len);sha_end(&s,k);}else memcpy(k,key,len);for(i=0;i<64;i++)pad[i]=k[i]^0x36;sha_init(&s);sha_add(&s,pad,64);sha_add(&s,p,n);sha_end(&s,d);for(i=0;i<64;i++)pad[i]=k[i]^0x5c;sha_init(&s);sha_add(&s,pad,64);sha_add(&s,d,32);sha_end(&s,d);hex_digest(d,out);memset(k,0,sizeof k);}
#endif
