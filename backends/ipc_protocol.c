#include "japic_ipc.h"

#include <stdlib.h>
#include <string.h>

static void put_u16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)(value & 0xffu);
    p[1] = (uint8_t)((value >> 8) & 0xffu);
}

static void put_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value & 0xffu);
    p[1] = (uint8_t)((value >> 8) & 0xffu);
    p[2] = (uint8_t)((value >> 16) & 0xffu);
    p[3] = (uint8_t)((value >> 24) & 0xffu);
}

static void put_u64(uint8_t *p, uint64_t value)
{
    size_t i;
    for (i = 0; i < 8; ++i) p[i] = (uint8_t)(value >> (i * 8));
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t get_u64(const uint8_t *p)
{
    uint64_t value = 0;
    size_t i;
    for (i = 0; i < 8; ++i) value |= (uint64_t)p[i] << (i * 8);
    return value;
}

static japic_status_t write_all(const japic_ipc_io_t *io,
                                const uint8_t *data, size_t size)
{
    size_t offset = 0;
    if (io == NULL || io->write == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    while (offset < size) {
        size_t written = 0;
        japic_status_t status = io->write(io->userdata, data + offset,
                                          size - offset, &written);
        if (status != JAPIC_OK || written == 0 || written > size - offset)
            return status == JAPIC_OK ? JAPIC_ERR_PROTOCOL : status;
        offset += written;
    }
    return JAPIC_OK;
}

static japic_status_t read_all(const japic_ipc_io_t *io,
                               uint8_t *data, size_t size)
{
    size_t offset = 0;
    if (io == NULL || io->read == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    while (offset < size) {
        size_t received = 0;
        japic_status_t status = io->read(io->userdata, data + offset,
                                         size - offset, &received);
        if (status != JAPIC_OK || received == 0 || received > size - offset)
            return status == JAPIC_OK ? JAPIC_ERR_PROTOCOL : status;
        offset += received;
    }
    return JAPIC_OK;
}

japic_status_t japic_ipc_write_frame(const japic_ipc_io_t *io,
                                      uint16_t opcode, uint16_t flags,
                                      japic_request_id_t request_id,
                                      const uint8_t *payload,
                                      size_t payload_size)
{
    uint8_t header[JAPIC_IPC_HEADER_SIZE];
    if (payload_size > JAPIC_IPC_MAX_PAYLOAD ||
        (payload_size != 0 && payload == NULL))
        return JAPIC_ERR_INVALID_ARGUMENT;

    put_u32(header + 0, (uint32_t)payload_size);
    put_u16(header + 4, JAPIC_IPC_PROTOCOL_VERSION);
    put_u16(header + 6, opcode);
    put_u16(header + 8, flags);
    put_u16(header + 10, 0);
    put_u64(header + 12, request_id);

    if (write_all(io, header, sizeof(header)) != JAPIC_OK)
        return JAPIC_ERR_PROTOCOL;
    return write_all(io, payload, payload_size);
}

japic_status_t japic_ipc_read_frame(const japic_ipc_io_t *io,
                                     japic_ipc_frame_t *frame)
{
    uint8_t header[JAPIC_IPC_HEADER_SIZE];
    uint32_t payload_size;
    uint16_t version;
    japic_status_t status;

    if (frame == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    memset(frame, 0, sizeof(*frame));
    status = read_all(io, header, sizeof(header));
    if (status != JAPIC_OK) return status;
    payload_size = get_u32(header + 0);
    version = get_u16(header + 4);
    if (version != JAPIC_IPC_PROTOCOL_VERSION ||
        payload_size > JAPIC_IPC_MAX_PAYLOAD)
        return JAPIC_ERR_PROTOCOL;

    frame->opcode = get_u16(header + 6);
    frame->flags = get_u16(header + 8);
    frame->request_id = get_u64(header + 12);
    frame->payload_size = (size_t)payload_size;
    if (payload_size != 0) {
        frame->payload = (uint8_t *)malloc(payload_size);
        if (frame->payload == NULL) {
            memset(frame, 0, sizeof(*frame));
            return JAPIC_ERR_OUT_OF_MEMORY;
        }
        status = read_all(io, frame->payload, payload_size);
        if (status != JAPIC_OK) {
            japic_ipc_frame_dispose(frame);
            return status;
        }
    }
    return JAPIC_OK;
}

void japic_ipc_frame_dispose(japic_ipc_frame_t *frame)
{
    if (frame == NULL) return;
    free(frame->payload);
    memset(frame, 0, sizeof(*frame));
}
