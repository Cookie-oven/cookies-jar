/* Original bounded metadata resolver, MIT. SDK content snapshots only. */
#ifndef EXO_COPY_CATALOG_H
#define EXO_COPY_CATALOG_H
#include <stdint.h>
#include <string.h>
#define EXO_COPY_MAX 64u
#define EXO_CONTENT_LIMIT 512u
typedef struct {uint64_t id,base,root;int conflict;} ExoCopyEntry;
typedef struct {ExoCopyEntry entries[EXO_COPY_MAX];unsigned count;int overflow;} ExoCopyCatalog;
static inline int exo_copy_index(const ExoCopyCatalog *c,uint64_t id){
    for(unsigned i=0;i<c->count;i++)if(c->entries[i].id==id)return (int)i;
    return -1;
}
static inline int exo_copy_add(ExoCopyCatalog *c,uint64_t id,uint64_t base){
    if(!id || !base)return 1;
    int index=exo_copy_index(c,id);
    if(index>=0){if(c->entries[index].base!=base)c->entries[index].conflict=1;return 1;}
    if(c->count>=EXO_COPY_MAX){c->overflow=1;return 0;}
    c->entries[c->count++]=(ExoCopyEntry){.id=id,.base=base};return 1;
}
static inline void exo_copy_resolve(ExoCopyCatalog *c,const uint64_t *stock,unsigned stock_count){
    for(unsigned i=0;i<c->count;i++){
        ExoCopyEntry *entry=c->entries+i;entry->root=0;if(c->overflow || entry->conflict)continue;
        uint64_t next=entry->base;
        for(unsigned depth=0;depth<=c->count;depth++){
            for(unsigned k=0;k<stock_count;k++)if(next==stock[k]){entry->root=next;break;}
            if(entry->root)break;
            int at=exo_copy_index(c,next);if(at<0 || c->entries[at].conflict)break;
            next=c->entries[at].base;
        }
    }
}
static inline uint64_t exo_copy_root(const ExoCopyCatalog *c,uint64_t id){
    int index=exo_copy_index(c,id);return index>=0?c->entries[index].root:0;
}
#endif
