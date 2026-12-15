#ifndef VKD3D_NEUROVRAM_CACHE_H
#define VKD3D_NEUROVRAM_CACHE_H
#include "neurovram_texture.h"
struct nv_cache_entry {
    uint64_t hash;
    unsigned format;
    struct nv_texture_output texture;
};
struct nv_cache {
    struct nv_cache_entry entries[128];
    size_t count,bytes;
};
#define NV_CACHE_LIMIT (32u*1024u*1024u)
static inline uint64_t nv_hash(const uint8_t *data,size_t size)
{
    uint64_t h=UINT64_C(14695981039346656037);
    size_t i;
    for(i=0;i<size;++i){h^=data[i];h*=UINT64_C(1099511628211);}
    return h;
}
/* Caller serializes access. Returned pointers are borrowed until next mutation.
 * This cache shares CPU payloads only, not mutable D3D12 resources. */
static inline const struct nv_texture_output *nv_cache_find(const struct nv_cache *cache,
        unsigned format,const struct nv_texture_output *t)
{
    uint64_t hash=nv_hash(t->data,t->size);
    size_t i;
    for(i=0;i<cache->count;++i){
        const struct nv_cache_entry *e=&cache->entries[i];
        if(e->hash==hash&&e->format==format&&e->texture.width==t->width&&
           e->texture.height==t->height&&e->texture.levels==t->levels&&
           e->texture.size==t->size&&!memcmp(e->texture.data,t->data,t->size))
            return &e->texture;
    }
    return NULL;
}
static inline void nv_cache_evict(struct nv_cache *cache)
{
    if(!cache->count)return;
    cache->bytes-=cache->entries[0].texture.size;
    nv_texture_free(&cache->entries[0].texture);
    --cache->count;
    memmove(cache->entries,cache->entries+1,cache->count*sizeof(cache->entries[0]));
    memset(&cache->entries[cache->count],0,sizeof(cache->entries[0]));
}
/* Takes ownership only on success; caller must not pass borrowed cache data. */
static inline bool nv_cache_insert(struct nv_cache *cache,unsigned format,struct nv_texture_output *t)
{
    struct nv_cache_entry *e;
    if(!t->data||!t->size||t->size>NV_CACHE_LIMIT)return false;
    while(cache->count>=128||cache->bytes>NV_CACHE_LIMIT-t->size)nv_cache_evict(cache);
    e=&cache->entries[cache->count++];
    e->hash=nv_hash(t->data,t->size);e->format=format;e->texture=*t;
    cache->bytes+=t->size;memset(t,0,sizeof(*t));
    return true;
}
static inline void nv_cache_destroy(struct nv_cache *cache)
{
    while(cache->count)nv_cache_evict(cache);
}
#endif
