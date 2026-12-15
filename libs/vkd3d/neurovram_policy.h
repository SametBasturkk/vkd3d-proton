#ifndef VKD3D_NEUROVRAM_POLICY_H
#define VKD3D_NEUROVRAM_POLICY_H
#include <stdbool.h>
#include <stdint.h>
struct nv_resource_policy {
    bool committed, texture2d, single_layer, single_sample;
    bool sampled_only, immutable_proven, complete_upload;
    bool shared, external, aliased, gpu_written, exposed_address;
    bool descriptors_published, copy_source_used;
    unsigned width,height,levels;
};
static inline bool nv_can_replace(const struct nv_resource_policy *p)
{
    return p && p->committed && p->texture2d && p->single_layer &&
        p->single_sample && p->sampled_only && p->immutable_proven &&
        p->complete_upload && !p->shared && !p->external && !p->aliased &&
        !p->gpu_written && !p->exposed_address && !p->descriptors_published &&
        !p->copy_source_used && p->width>=512 && p->height>=512 && p->levels;
}
/* Sampling-only mapping. Not valid for copies or shader dimension queries. */
static inline bool nv_map_mip_range(unsigned logical_levels,unsigned skip,
        unsigned first,unsigned count,unsigned *physical_first,unsigned *physical_count)
{
    unsigned last,a,b;
    if(!physical_first||!physical_count||skip>=logical_levels||first>=logical_levels||!count)return false;
    if(count==UINT32_MAX)count=logical_levels-first;
    if(count>logical_levels-first)return false;
    last=first+count-1;
    a=first>skip?first-skip:0;
    b=last>skip?last-skip:0;
    *physical_first=a;*physical_count=b-a+1;
    return true;
}
#endif
