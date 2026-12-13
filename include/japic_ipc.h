#ifndef JAPIC_IPC_H
#define JAPIC_IPC_H

#include "japic.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JAPIC_IPC_PROTOCOL_VERSION 1u
#define JAPIC_IPC_HEADER_SIZE 20u
#define JAPIC_IPC_MAX_PAYLOAD (16u * 1024u * 1024u)

typedef struct japic_ipc_io_t japic_ipc_io_t;

typedef japic_status_t (*japic_ipc_read_fn)(
    void *userdata, uint8_t *buffer, size_t size, size_t *read_size);
typedef japic_status_t (*japic_ipc_write_fn)(
    void *userdata, const uint8_t *buffer, size_t size, size_t *written_size);
typedef void (*japic_ipc_close_fn)(void *userdata);

struct japic_ipc_io_t {
    void *userdata;
    japic_ipc_read_fn read;
    japic_ipc_write_fn write;
    japic_ipc_close_fn close;
};

typedef struct japic_ipc_frame_t {
    uint16_t opcode;
    uint16_t flags;
    japic_request_id_t request_id;
    uint8_t *payload;
    size_t payload_size;
} japic_ipc_frame_t;

japic_status_t japic_ipc_write_frame(
    const japic_ipc_io_t *io,
    uint16_t opcode,
    uint16_t flags,
    japic_request_id_t request_id,
    const uint8_t *payload,
    size_t payload_size);

japic_status_t japic_ipc_read_frame(
    const japic_ipc_io_t *io,
    japic_ipc_frame_t *frame);

void japic_ipc_frame_dispose(japic_ipc_frame_t *frame);

#ifdef __cplusplus
}
#endif

#endif /* JAPIC_IPC_H */
