#ifndef JAPIC_IPC_RPC_H
#define JAPIC_IPC_RPC_H

#include "japic_ipc.h"

#ifdef __cplusplus
extern "C" {
#endif

#define JAPIC_IPC_FLAG_REQUEST  0x0001u
#define JAPIC_IPC_FLAG_RESPONSE 0x0002u
#define JAPIC_IPC_FLAG_ERROR    0x0004u

#define JAPIC_IPC_OP_HELLO      0x0001u
#define JAPIC_IPC_OP_PING       0x0002u
#define JAPIC_IPC_OP_SHUTDOWN   0x0003u
#define JAPIC_IPC_OP_SET_PERMISSIONS 0x0004u

typedef struct japic_ipc_hello_request_t {
    uint32_t abi_version;
    uint32_t vtable_size;
    uint32_t capabilities;
    japic_request_id_t request_id;
} japic_ipc_hello_request_t;

typedef struct japic_ipc_hello_response_t {
    japic_status_t status;
    uint32_t abi_version;
    uint32_t vtable_size;
    uint32_t capabilities;
    japic_request_id_t request_id;
} japic_ipc_hello_response_t;

typedef struct japic_ipc_control_message_t {
    uint16_t opcode;
    uint16_t flags;
    japic_request_id_t request_id;
} japic_ipc_control_message_t;

japic_status_t japic_ipc_rpc_send_hello_request(
    const japic_ipc_io_t *io, uint32_t abi_version, uint32_t vtable_size,
    uint32_t capabilities, japic_request_id_t request_id);
japic_status_t japic_ipc_rpc_read_hello_request(
    const japic_ipc_io_t *io, japic_ipc_hello_request_t *request);
japic_status_t japic_ipc_rpc_send_hello_response(
    const japic_ipc_io_t *io, const japic_ipc_hello_response_t *response);
japic_status_t japic_ipc_rpc_read_hello_response(
    const japic_ipc_io_t *io, japic_ipc_hello_response_t *response);

japic_status_t japic_ipc_rpc_send_ping(
    const japic_ipc_io_t *io, japic_request_id_t request_id);
japic_status_t japic_ipc_rpc_read_ping(
    const japic_ipc_io_t *io, japic_ipc_control_message_t *message);
japic_status_t japic_ipc_rpc_send_pong(
    const japic_ipc_io_t *io, japic_request_id_t request_id);
japic_status_t japic_ipc_rpc_read_pong(
    const japic_ipc_io_t *io, japic_ipc_control_message_t *message);

japic_status_t japic_ipc_rpc_send_shutdown(
    const japic_ipc_io_t *io, japic_request_id_t request_id);
japic_status_t japic_ipc_rpc_read_shutdown(
    const japic_ipc_io_t *io, japic_ipc_control_message_t *message);
japic_status_t japic_ipc_rpc_send_shutdown_ack(
    const japic_ipc_io_t *io, japic_request_id_t request_id);
japic_status_t japic_ipc_rpc_read_shutdown_ack(
    const japic_ipc_io_t *io, japic_ipc_control_message_t *message);

#ifdef __cplusplus
}
#endif

#endif /* JAPIC_IPC_RPC_H */
