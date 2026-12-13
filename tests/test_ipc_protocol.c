#include "japic_ipc.h"

#include <string.h>

#define CHECK(condition) do { if (!(condition)) return 1; } while (0)

typedef struct memory_io_t {
    uint8_t data[256];
    size_t size;
    size_t offset;
} memory_io_t;

static japic_status_t memory_write(void *userdata, const uint8_t *data,
                                   size_t size, size_t *written)
{
    memory_io_t *memory = (memory_io_t *)userdata;
    size_t chunk = size > 3 ? 3 : size;
    if (memory->size + chunk > sizeof(memory->data))
        return JAPIC_ERR_PROTOCOL;
    memcpy(memory->data + memory->size, data, chunk);
    memory->size += chunk;
    *written = chunk;
    return JAPIC_OK;
}

static japic_status_t memory_read(void *userdata, uint8_t *data,
                                  size_t size, size_t *read_size)
{
    memory_io_t *memory = (memory_io_t *)userdata;
    size_t available = memory->size - memory->offset;
    size_t chunk = size > 2 ? 2 : size;
    if (available == 0) return JAPIC_ERR_PROTOCOL;
    if (chunk > available) chunk = available;
    memcpy(data, memory->data + memory->offset, chunk);
    memory->offset += chunk;
    *read_size = chunk;
    return JAPIC_OK;
}

int main(void)
{
    static const uint8_t payload[] = {'a', 0, 'b', 'c'};
    memory_io_t memory;
    japic_ipc_io_t io;
    japic_ipc_frame_t frame;
    japic_status_t status;

    memset(&memory, 0, sizeof(memory));
    memset(&io, 0, sizeof(io));
    io.userdata = &memory;
    io.read = memory_read;
    io.write = memory_write;

    status = japic_ipc_write_frame(&io, 7, 3, 99, payload, sizeof(payload));
    CHECK(status == JAPIC_OK);
    memory.offset = 0;
    memset(&frame, 0, sizeof(frame));
    status = japic_ipc_read_frame(&io, &frame);
    CHECK(status == JAPIC_OK);
    CHECK(frame.opcode == 7 && frame.flags == 3 && frame.request_id == 99);
    CHECK(frame.payload_size == sizeof(payload));
    CHECK(memcmp(frame.payload, payload, sizeof(payload)) == 0);
    japic_ipc_frame_dispose(&frame);
    return 0;
}
