#include "japic_ipc_rpc.h"

#include <string.h>

static void put_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value; p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16); p[3] = (uint8_t)(value >> 24);
}

static void put_u64(uint8_t *p, uint64_t value)
{
    size_t i;
    for (i = 0; i < 8; ++i) p[i] = (uint8_t)(value >> (i * 8));
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t get_u64(const uint8_t *p)
{
    uint64_t value = 0; size_t i;
    for (i = 0; i < 8; ++i) value |= (uint64_t)p[i] << (i * 8);
    return value;
}

static japic_status_t read_control(const japic_ipc_io_t *io,
                                   uint16_t opcode, uint16_t flags,
                                   japic_ipc_control_message_t *message)
{
    japic_ipc_frame_t frame;
    japic_status_t status;
    memset(&frame, 0, sizeof(frame));
    if (message == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    status = japic_ipc_read_frame(io, &frame);
    if (status != JAPIC_OK) return status;
    if (frame.opcode != opcode || frame.flags != flags || frame.payload_size != 0) {
        japic_ipc_frame_dispose(&frame); return JAPIC_ERR_PROTOCOL;
    }
    message->opcode = frame.opcode;
    message->flags = frame.flags;
    message->request_id = frame.request_id;
    japic_ipc_frame_dispose(&frame);
    return JAPIC_OK;
}

japic_status_t japic_ipc_rpc_send_hello_request(
    const japic_ipc_io_t *io, uint32_t abi_version, uint32_t vtable_size,
    uint32_t capabilities, japic_request_id_t request_id)
{
    uint8_t payload[12];
    put_u32(payload + 0, abi_version); put_u32(payload + 4, vtable_size);
    put_u32(payload + 8, capabilities);
    return japic_ipc_write_frame(io, JAPIC_IPC_OP_HELLO,
                                 JAPIC_IPC_FLAG_REQUEST, request_id,
                                 payload, sizeof(payload));
}

japic_status_t japic_ipc_rpc_read_hello_request(
    const japic_ipc_io_t *io, japic_ipc_hello_request_t *request)
{
    japic_ipc_frame_t frame; japic_status_t status;
    memset(&frame, 0, sizeof(frame));
    if (request == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    status = japic_ipc_read_frame(io, &frame);
    if (status != JAPIC_OK) return status;
    if (frame.opcode != JAPIC_IPC_OP_HELLO ||
        frame.flags != JAPIC_IPC_FLAG_REQUEST || frame.payload_size != 12) {
        japic_ipc_frame_dispose(&frame); return JAPIC_ERR_PROTOCOL;
    }
    request->abi_version = get_u32(frame.payload + 0);
    request->vtable_size = get_u32(frame.payload + 4);
    request->capabilities = get_u32(frame.payload + 8);
    request->request_id = frame.request_id;
    japic_ipc_frame_dispose(&frame);
    return JAPIC_OK;
}

japic_status_t japic_ipc_rpc_send_hello_response(
    const japic_ipc_io_t *io, const japic_ipc_hello_response_t *response)
{
    uint8_t payload[16];
    if (response == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    put_u32(payload + 0, (uint32_t)(int32_t)response->status);
    put_u32(payload + 4, response->abi_version);
    put_u32(payload + 8, response->vtable_size);
    put_u32(payload + 12, response->capabilities);
    return japic_ipc_write_frame(io, JAPIC_IPC_OP_HELLO,
                                 (uint16_t)(JAPIC_IPC_FLAG_RESPONSE |
                                     (response->status == JAPIC_OK ? 0 : JAPIC_IPC_FLAG_ERROR)),
                                 response->request_id, payload, sizeof(payload));
}

japic_status_t japic_ipc_rpc_read_hello_response(
    const japic_ipc_io_t *io, japic_ipc_hello_response_t *response)
{
    japic_ipc_frame_t frame; japic_status_t status;
    memset(&frame, 0, sizeof(frame));
    if (response == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    status = japic_ipc_read_frame(io, &frame);
    if (status != JAPIC_OK) return status;
    if (frame.opcode != JAPIC_IPC_OP_HELLO ||
        (frame.flags & JAPIC_IPC_FLAG_RESPONSE) == 0 ||
        (frame.flags & ~(JAPIC_IPC_FLAG_RESPONSE | JAPIC_IPC_FLAG_ERROR)) != 0 ||
        frame.payload_size != 16) {
        japic_ipc_frame_dispose(&frame); return JAPIC_ERR_PROTOCOL;
    }
    response->status = (japic_status_t)(int32_t)get_u32(frame.payload + 0);
    response->abi_version = get_u32(frame.payload + 4);
    response->vtable_size = get_u32(frame.payload + 8);
    response->capabilities = get_u32(frame.payload + 12);
    response->request_id = frame.request_id;
    japic_ipc_frame_dispose(&frame);
    return JAPIC_OK;
}

japic_status_t japic_ipc_rpc_send_ping(const japic_ipc_io_t *io,
                                       japic_request_id_t request_id)
{
    return japic_ipc_write_frame(io, JAPIC_IPC_OP_PING,
                                 JAPIC_IPC_FLAG_REQUEST, request_id, NULL, 0);
}

japic_status_t japic_ipc_rpc_read_ping(const japic_ipc_io_t *io,
                                       japic_ipc_control_message_t *message)
{
    return read_control(io, JAPIC_IPC_OP_PING, JAPIC_IPC_FLAG_REQUEST, message);
}

japic_status_t japic_ipc_rpc_send_pong(const japic_ipc_io_t *io,
                                       japic_request_id_t request_id)
{
    return japic_ipc_write_frame(io, JAPIC_IPC_OP_PING,
                                 JAPIC_IPC_FLAG_RESPONSE, request_id, NULL, 0);
}

japic_status_t japic_ipc_rpc_read_pong(const japic_ipc_io_t *io,
                                       japic_ipc_control_message_t *message)
{
    return read_control(io, JAPIC_IPC_OP_PING, JAPIC_IPC_FLAG_RESPONSE, message);
}

japic_status_t japic_ipc_rpc_send_shutdown(const japic_ipc_io_t *io,
                                           japic_request_id_t request_id)
{
    return japic_ipc_write_frame(io, JAPIC_IPC_OP_SHUTDOWN,
                                 JAPIC_IPC_FLAG_REQUEST, request_id, NULL, 0);
}

japic_status_t japic_ipc_rpc_read_shutdown(const japic_ipc_io_t *io,
                                           japic_ipc_control_message_t *message)
{
    return read_control(io, JAPIC_IPC_OP_SHUTDOWN,
                        JAPIC_IPC_FLAG_REQUEST, message);
}

japic_status_t japic_ipc_rpc_send_shutdown_ack(const japic_ipc_io_t *io,
                                                japic_request_id_t request_id)
{
    return japic_ipc_write_frame(io, JAPIC_IPC_OP_SHUTDOWN,
                                 JAPIC_IPC_FLAG_RESPONSE, request_id, NULL, 0);
}

japic_status_t japic_ipc_rpc_read_shutdown_ack(
    const japic_ipc_io_t *io, japic_ipc_control_message_t *message)
{
    return read_control(io, JAPIC_IPC_OP_SHUTDOWN,
                        JAPIC_IPC_FLAG_RESPONSE, message);
}
