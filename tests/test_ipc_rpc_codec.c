#include "japic_ipc_rpc_codec.h"
#include <string.h>
#define CHECK(x) do { if (!(x)) return 1; } while (0)
int main(void)
{
    static const uint8_t text[]={'a',0,'b'}; uint8_t buffer[64];
    const uint8_t *decoded; size_t decoded_size; uint32_t number; uint64_t handle;
    japic_ipc_rpc_writer_t w; japic_ipc_rpc_reader_t r;
    CHECK(JAPIC_IPC_OP_CREATE_STRING==0x0104u);
    japic_ipc_rpc_writer_init(&w,buffer,sizeof(buffer));
    CHECK(japic_ipc_rpc_put_u32(&w,7)==JAPIC_OK);
    CHECK(japic_ipc_rpc_put_u64(&w,UINT64_C(0x1122334455667788))==JAPIC_OK);
    CHECK(japic_ipc_rpc_put_bytes(&w,text,sizeof(text))==JAPIC_OK);
    japic_ipc_rpc_reader_init(&r,buffer,w.size);
    CHECK(japic_ipc_rpc_get_u32(&r,&number)==JAPIC_OK&&number==7);
    CHECK(japic_ipc_rpc_get_u64(&r,&handle)==JAPIC_OK&&handle==UINT64_C(0x1122334455667788));
    CHECK(japic_ipc_rpc_get_bytes(&r,&decoded,&decoded_size)==JAPIC_OK);
    CHECK(decoded_size==sizeof(text)&&memcmp(decoded,text,sizeof(text))==0&&r.offset==w.size);
    return 0;
}
