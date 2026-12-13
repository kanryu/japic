#ifndef JAPIC_IPC_RPC_CODEC_H
#define JAPIC_IPC_RPC_CODEC_H

#include "japic.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JAPIC_IPC_OP_LOAD_PLUGIN   0x0100u
#define JAPIC_IPC_OP_BEGIN_SCOPE   0x0101u
#define JAPIC_IPC_OP_END_SCOPE     0x0102u
#define JAPIC_IPC_OP_CREATE_OBJECT 0x0103u
#define JAPIC_IPC_OP_CREATE_STRING 0x0104u
#define JAPIC_IPC_OP_DEFINE_PROPERTIES 0x0105u
#define JAPIC_IPC_OP_CALL          0x0106u
#define JAPIC_IPC_OP_INVOKE_CALLBACK 0x0107u
#define JAPIC_IPC_OP_EVAL           0x0200u

typedef struct japic_ipc_rpc_writer_t { uint8_t *data; size_t capacity; size_t size; } japic_ipc_rpc_writer_t;
typedef struct japic_ipc_rpc_reader_t { const uint8_t *data; size_t size; size_t offset; } japic_ipc_rpc_reader_t;

void japic_ipc_rpc_writer_init(japic_ipc_rpc_writer_t *, uint8_t *, size_t);
japic_status_t japic_ipc_rpc_put_u32(japic_ipc_rpc_writer_t *, uint32_t);
japic_status_t japic_ipc_rpc_put_u64(japic_ipc_rpc_writer_t *, uint64_t);
japic_status_t japic_ipc_rpc_put_bytes(japic_ipc_rpc_writer_t *, const uint8_t *, size_t);
void japic_ipc_rpc_reader_init(japic_ipc_rpc_reader_t *, const uint8_t *, size_t);
japic_status_t japic_ipc_rpc_get_u32(japic_ipc_rpc_reader_t *, uint32_t *);
japic_status_t japic_ipc_rpc_get_u64(japic_ipc_rpc_reader_t *, uint64_t *);
japic_status_t japic_ipc_rpc_get_bytes(japic_ipc_rpc_reader_t *, const uint8_t **, size_t *);

#ifdef __cplusplus
}
#endif
#endif /* JAPIC_IPC_RPC_CODEC_H */
