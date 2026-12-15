#ifndef VKD3D_NEUROVRAM_TEXTURE_H
#define VKD3D_NEUROVRAM_TEXTURE_H
#include "neurovram_codec.h"
#include <stdlib.h>
#include <string.h>
struct nv_mip_input { const uint8_t *data; size_t pitch, size; };
struct nv_mip_output { size_t offset, pitch, size; };
struct nv_texture_output {
    uint8_t *data;
    size_t size, original_size;
    unsigned width,height,levels,skip;
    struct nv_mip_output mip[15];
};
static inline void nv_texture_free(struct nv_texture_output *out)
{
    free(out->data);
    memset(out,0,sizeof(*out));
}
/* Only for complete, CPU-owned immutable uploads. No D3D12 resource mutation. */
static inline bool nv_texture_encode(enum nv_source fmt,unsigned width,unsigned height,
        unsigned levels,unsigned requested_skip,const struct nv_mip_input *input,
        struct nv_texture_output *out)
{
    struct nv_texture_output tmp={0};
    unsigned w=width,h=height,i,rows,skip,block;
    size_t row,needed;
    if(!out||!input||!width||!height||width>16384||height>16384||!levels||levels>15)
        return false;
    if(fmt!=NV_R8&&fmt!=NV_RG8&&fmt!=NV_RGBA8&&fmt!=NV_BC7)return false;
    skip=nv_mip_skip(width,height,levels,requested_skip);
    block=fmt==NV_RG8?16:8;
    tmp.width=width>>skip;tmp.height=height>>skip;tmp.levels=levels-skip;tmp.skip=skip;
    for(i=0;i<levels;++i){
        rows=fmt==NV_BC7?(h+3)/4:h;
        row=fmt==NV_BC7?(size_t)((w+3)/4)*16:(size_t)w*fmt;
        if(!input[i].data||input[i].pitch<row||
           (rows>1&&input[i].pitch>(SIZE_MAX-row)/(rows-1)))return false;
        needed=(rows-1)*input[i].pitch+row;
        if(input[i].size<needed||row>SIZE_MAX/rows||tmp.original_size>SIZE_MAX-row*rows)return false;
        tmp.original_size+=row*rows;
        if(i>=skip){
            struct nv_mip_output *m=&tmp.mip[i-skip];
            m->offset=tmp.size;m->pitch=(size_t)((w+3)/4)*block;
            rows=(h+3)/4;
            if(m->pitch>SIZE_MAX/rows)return false;
            m->size=m->pitch*rows;
            if(tmp.size>SIZE_MAX-m->size)return false;
            tmp.size+=m->size;
        }
        if(w==1&&h==1&&i+1<levels)return false;
        w=w>1?w/2:1;h=h>1?h/2:1;
    }
    if(tmp.size>=tmp.original_size||!(tmp.data=malloc(tmp.size)))return false;
    w=tmp.width;h=tmp.height;
    for(i=0;i<tmp.levels;++i){
        if(!nv_encode_mip(fmt,w,h,input[i+skip].data,input[i+skip].pitch,
                tmp.data+tmp.mip[i].offset,tmp.mip[i].size)){
            nv_texture_free(&tmp);return false;
        }
        w=w>1?w/2:1;h=h>1?h/2:1;
    }
    *out=tmp;return true;
}
#endif
