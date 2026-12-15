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
#endif
