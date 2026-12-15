#ifndef VKD3D_NEUROVRAM_CODEC_H
#define VKD3D_NEUROVRAM_CODEC_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
static inline unsigned nv_read(const uint8_t *s,unsigned *pos,unsigned n)
{
    unsigned v=0,i;
    for(i=0;i<n;++i,++*pos) v|=((s[*pos/8]>>(*pos%8))&1u)<<i;
    return v;
}
static inline uint16_t nv_pack(const unsigned *e)
{
    return (uint16_t)(((e[0]*31+127)/255)<<11|((e[1]*63+127)/255)<<5|((e[2]*31+127)/255));
}
static inline bool nv_bc7_to_bc1(const uint8_t *src,uint8_t *dst)
{
    static const unsigned weights[]={0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64};
    unsigned pos=7,ep[2][4],rgb[16][3],p[4][3],i,j,c,w,v,r,g,b,bit,total=0;
    uint16_t a,z,t;
    uint32_t indices=0;
    if ((src[0]&127)!=64) return false;
    for(c=0;c<4;++c) for(i=0;i<2;++i) ep[i][c]=nv_read(src,&pos,7);
    for(i=0;i<2;++i){bit=nv_read(src,&pos,1);for(c=0;c<4;++c)ep[i][c]=ep[i][c]*2+bit;}
    if(ep[0][3]!=255||ep[1][3]!=255)return false;
    for(i=0;i<16;++i){w=weights[nv_read(src,&pos,i?4:3)];for(c=0;c<3;++c)rgb[i][c]=(ep[0][c]*(64-w)+ep[1][c]*w+32)/64;}
    a=nv_pack(ep[0]);z=nv_pack(ep[1]);
    if(a<z){t=a;a=z;z=t;}if(a==z){if(a<65535)++a;else --z;}
    for(i=0;i<2;++i){v=i?z:a;r=v>>11;g=(v>>5)&63;b=v&31;p[i][0]=(r<<3)|(r>>2);p[i][1]=(g<<2)|(g>>4);p[i][2]=(b<<3)|(b>>2);}
    for(c=0;c<3;++c){p[2][c]=(2*p[0][c]+p[1][c])/3;p[3][c]=(p[0][c]+2*p[1][c])/3;}
    for(i=0;i<16;++i){unsigned best=~0u,k=0;for(j=0;j<4;++j){unsigned err=0;for(c=0;c<3;++c){int d=(int)rgb[i][c]-(int)p[j][c];err+=(unsigned)(d*d);}if(err<best){best=err;k=j;}}total+=best;indices|=(uint32_t)k<<(2*i);}
    if(total>494)return false;
    dst[0]=(uint8_t)a;dst[1]=(uint8_t)(a>>8);dst[2]=(uint8_t)z;dst[3]=(uint8_t)(z>>8);
    for(i=0;i<4;++i)dst[4+i]=(uint8_t)(indices>>(8*i));
    return true;
}
/* Policy only: callers must establish resource ownership and remapping safety. */
static inline unsigned nv_mip_skip(unsigned w,unsigned h,unsigned levels,unsigned requested)
{
    unsigned skip=0;
    while(skip<requested && skip<2 && levels>1 && w>=512 && h>=512)
    {w/=2;h/=2;--levels;++skip;}
    return skip;
}

static inline bool nv_channel(const uint8_t *src,uint8_t *dst)
{
    unsigned lo=255,hi=0,p[8],i,j,total=0;
    uint64_t bits=0;
    for(i=0;i<16;++i){if(src[i]<lo)lo=src[i];if(src[i]>hi)hi=src[i];}
    p[0]=hi;p[1]=lo;
    for(i=1;i<=6;++i)p[i+1]=((7-i)*hi+i*lo)/7;
    for(i=0;i<16;++i){unsigned best=~0u,k=0;for(j=0;j<8;++j){int d=(int)src[i]-(int)p[j];unsigned e=(unsigned)(d*d);if(e<best){best=e;k=j;}}total+=best;bits|=(uint64_t)k<<(3*i);}
    if(total>164)return false;
    dst[0]=(uint8_t)hi;dst[1]=(uint8_t)lo;
    for(i=0;i<6;++i)dst[i+2]=(uint8_t)(bits>>(8*i));
    return true;
}
static inline bool nv_rgba(const uint8_t *src,uint8_t *dst)
{
    unsigned lo[3]={255,255,255},hi[3]={0,0,0},p[4][3],i,j,c,total=0;
    uint16_t a,b;
    uint32_t bits=0;
    for(i=0;i<16;++i){if(src[i*4+3]!=255)return false;for(c=0;c<3;++c){unsigned v=src[i*4+c];if(v<lo[c])lo[c]=v;if(v>hi[c])hi[c]=v;}}
    a=nv_pack(hi);b=nv_pack(lo);if(a==b){if(a<65535)++a;else --b;}
    for(i=0;i<2;++i){unsigned v=i?b:a,r=v>>11,g=(v>>5)&63,z=v&31;p[i][0]=(r<<3)|(r>>2);p[i][1]=(g<<2)|(g>>4);p[i][2]=(z<<3)|(z>>2);}
    for(c=0;c<3;++c){p[2][c]=(2*p[0][c]+p[1][c])/3;p[3][c]=(p[0][c]+2*p[1][c])/3;}
    for(i=0;i<16;++i){unsigned best=~0u,k=0;for(j=0;j<4;++j){unsigned e=0;for(c=0;c<3;++c){int d=(int)src[4*i+c]-(int)p[j][c];e+=(unsigned)(d*d);}if(e<best){best=e;k=j;}}total+=best;bits|=(uint32_t)k<<(2*i);}
    if(total>494)return false;
    dst[0]=(uint8_t)a;dst[1]=(uint8_t)(a>>8);dst[2]=(uint8_t)b;dst[3]=(uint8_t)(b>>8);
    for(i=0;i<4;++i)dst[4+i]=(uint8_t)(bits>>(8*i));
    return true;
}
enum nv_source { NV_R8=1,NV_RG8=2,NV_RGBA8=4,NV_BC7=16 };
/* Output is scratch: discard the entire result on false. Pitches are bytes. */
static inline bool nv_encode_mip(enum nv_source format,unsigned w,unsigned h,
        const uint8_t *src,size_t pitch,uint8_t *dst,size_t dst_size)
{
    unsigned x,y,i,c,bw,bh,block;
    if(!src||!dst||!w||!h||w>16384||h>16384)return false;
    if(format!=NV_R8&&format!=NV_RG8&&format!=NV_RGBA8&&format!=NV_BC7)return false;
    bw=(w+3)/4;bh=(h+3)/4;block=format==NV_RG8?16:8;
    if(pitch<(size_t)(format==NV_BC7?bw*16:w*(unsigned)format)||
       dst_size<(size_t)bw*bh*block)return false;
    for(y=0;y<bh;++y)for(x=0;x<bw;++x){
        uint8_t rgba[64],values[2][16];
        uint8_t *out=dst+((size_t)y*bw+x)*block;
        if(format==NV_BC7){if(!nv_bc7_to_bc1(src+(size_t)y*pitch+x*16,out))return false;continue;}
        for(i=0;i<16;++i){
            unsigned px=x*4+i%4,py=y*4+i/4;
            const uint8_t *p;
            if(px>=w)px=w-1;if(py>=h)py=h-1;
            p=src+(size_t)py*pitch+(size_t)px*format;
            if(format==NV_RGBA8){for(c=0;c<4;++c)rgba[i*4+c]=p[c];}
            else for(c=0;c<(unsigned)format;++c)values[c][i]=p[c];
        }
        if(format==NV_RGBA8){if(!nv_rgba(rgba,out))return false;}
        else if(!nv_channel(values[0],out)||(format==NV_RG8&&!nv_channel(values[1],out+8)))return false;
    }
    return true;
}

#endif
