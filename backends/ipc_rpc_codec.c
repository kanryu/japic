#include "japic_ipc_rpc_codec.h"
#include <string.h>

static int reserve(japic_ipc_rpc_writer_t *w, size_t n)
{ return w != NULL && w->size <= w->capacity && n <= w->capacity - w->size; }
static void put32(uint8_t *p, uint32_t v)
{ p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24); }
static void put64(uint8_t *p, uint64_t v)
{ size_t i; for(i=0;i<8;++i)p[i]=(uint8_t)(v>>(i*8)); }
static uint32_t get32(const uint8_t *p)
{ return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
static uint64_t get64(const uint8_t *p)
{ uint64_t v=0; size_t i; for(i=0;i<8;++i)v|=(uint64_t)p[i]<<(i*8); return v; }

void japic_ipc_rpc_writer_init(japic_ipc_rpc_writer_t *w,uint8_t *d,size_t c)
{ if(w){w->data=d;w->capacity=c;w->size=0;} }
japic_status_t japic_ipc_rpc_put_u32(japic_ipc_rpc_writer_t *w,uint32_t v)
{ if(!reserve(w,4))return JAPIC_ERR_PROTOCOL; put32(w->data+w->size,v);w->size+=4;return JAPIC_OK; }
japic_status_t japic_ipc_rpc_put_u64(japic_ipc_rpc_writer_t *w,uint64_t v)
{ if(!reserve(w,8))return JAPIC_ERR_PROTOCOL; put64(w->data+w->size,v);w->size+=8;return JAPIC_OK; }
japic_status_t japic_ipc_rpc_put_bytes(japic_ipc_rpc_writer_t *w,const uint8_t *d,size_t n)
{ if(n>UINT32_MAX||(n&&d==NULL)||!reserve(w,4+n))return JAPIC_ERR_PROTOCOL;put32(w->data+w->size,(uint32_t)n);w->size+=4;if(n)memcpy(w->data+w->size,d,n);w->size+=n;return JAPIC_OK; }
void japic_ipc_rpc_reader_init(japic_ipc_rpc_reader_t *r,const uint8_t *d,size_t n)
{ if(r){r->data=d;r->size=n;r->offset=0;} }
japic_status_t japic_ipc_rpc_get_u32(japic_ipc_rpc_reader_t *r,uint32_t *v)
{ if(!r||!v||r->offset>r->size||r->size-r->offset<4)return JAPIC_ERR_PROTOCOL;*v=get32(r->data+r->offset);r->offset+=4;return JAPIC_OK; }
japic_status_t japic_ipc_rpc_get_u64(japic_ipc_rpc_reader_t *r,uint64_t *v)
{ if(!r||!v||r->offset>r->size||r->size-r->offset<8)return JAPIC_ERR_PROTOCOL;*v=get64(r->data+r->offset);r->offset+=8;return JAPIC_OK; }
japic_status_t japic_ipc_rpc_get_bytes(japic_ipc_rpc_reader_t *r,const uint8_t **d,size_t *n)
{ uint32_t len;if(!d||!n||japic_ipc_rpc_get_u32(r,&len)!=JAPIC_OK||r->offset>r->size||r->size-r->offset<len)return JAPIC_ERR_PROTOCOL;*d=r->data+r->offset;*n=len;r->offset+=len;return JAPIC_OK; }
