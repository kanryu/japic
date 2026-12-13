#include "japic_ipc_rpc.h"
#include "japic_ipc_rpc_codec.h"
#include "japic_ipc_transport.h"

#include <string.h>

static japic_status_t send_result(const japic_ipc_io_t *io, uint16_t opcode,
                                  japic_request_id_t request_id,
                                  japic_status_t result, japic_handle_t handle)
{
    uint8_t payload[12]; japic_ipc_rpc_writer_t writer;
    japic_ipc_rpc_writer_init(&writer, payload, sizeof(payload));
    if (japic_ipc_rpc_put_u32(&writer, (uint32_t)(int32_t)result) != JAPIC_OK)
        return JAPIC_ERR_PROTOCOL;
    if (japic_ipc_rpc_put_u64(&writer, handle) != JAPIC_OK)
        return JAPIC_ERR_PROTOCOL;
    return japic_ipc_write_frame(io, opcode, (uint16_t)(JAPIC_IPC_FLAG_RESPONSE |
        (result == JAPIC_OK ? 0 : JAPIC_IPC_FLAG_ERROR)), request_id,
        payload, writer.size);
}

static int worker_loop(const char *endpoint)
{
    japic_ipc_transport_t transport;
    japic_ipc_hello_request_t hello;
    japic_ipc_hello_response_t response;
    japic_ipc_frame_t frame;
    japic_status_t status;
    uint64_t registered_callback_id = 0;
    memset(&transport, 0, sizeof(transport));
    status = japic_ipc_connect(endpoint, &transport);
    if (status != JAPIC_OK) return 2;
    memset(&hello, 0, sizeof(hello));
    status = japic_ipc_rpc_read_hello_request(&transport.io, &hello);
    if (status != JAPIC_OK) { japic_ipc_transport_close(&transport); return 3; }
    memset(&response, 0, sizeof(response));
    response.status = (hello.abi_version == JAPIC_ABI_VERSION &&
                       hello.vtable_size >= sizeof(uint32_t) * 2)
                        ? JAPIC_OK : JAPIC_ERR_UNSUPPORTED;
    response.abi_version = JAPIC_ABI_VERSION;
    response.vtable_size = (uint32_t)sizeof(japic_vtable_t);
    response.request_id = hello.request_id;
    if (japic_ipc_rpc_send_hello_response(&transport.io, &response) != JAPIC_OK ||
        response.status != JAPIC_OK) {
        japic_ipc_transport_close(&transport); return 4;
    }
    for (;;) {
        memset(&frame, 0, sizeof(frame));
        status = japic_ipc_read_frame(&transport.io, &frame);
        if (status != JAPIC_OK) { japic_ipc_transport_close(&transport); return 5; }
        if ((frame.flags & JAPIC_IPC_FLAG_REQUEST) == 0) {
            japic_ipc_frame_dispose(&frame); japic_ipc_transport_close(&transport); return 6;
        }
        if (frame.opcode == JAPIC_IPC_OP_PING) {
            status = japic_ipc_rpc_send_pong(&transport.io, frame.request_id);
        } else if (frame.opcode == JAPIC_IPC_OP_BEGIN_SCOPE) {
            status = send_result(&transport.io, frame.opcode, frame.request_id,
                                 frame.payload_size == 0 ? JAPIC_OK : JAPIC_ERR_PROTOCOL,
                                 0x2000u);
        } else if (frame.opcode == JAPIC_IPC_OP_END_SCOPE) {
            japic_ipc_rpc_reader_t reader; uint64_t remote_scope;
            japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
            status = japic_ipc_rpc_get_u64(&reader, &remote_scope);
            if (status == JAPIC_OK && reader.offset != frame.payload_size)
                status = JAPIC_ERR_PROTOCOL;
            (void)remote_scope;
            status = send_result(&transport.io, frame.opcode, frame.request_id,
                                 status,
                                 0);
        } else if (frame.opcode == JAPIC_IPC_OP_CREATE_OBJECT) {
            status = send_result(&transport.io, frame.opcode, frame.request_id,
                                 frame.payload_size == 0 ? JAPIC_OK : JAPIC_ERR_PROTOCOL,
                                 0x3000u);
        } else if (frame.opcode == JAPIC_IPC_OP_DEFINE_PROPERTIES) {
            japic_ipc_rpc_reader_t reader; uint64_t object, callback_id;
            uint32_t count; const uint8_t *name; size_t name_size; uint32_t i;
            japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
            status = japic_ipc_rpc_get_u64(&reader, &object);
            if (status == JAPIC_OK) status = japic_ipc_rpc_get_u32(&reader, &count);
            for (i = 0; status == JAPIC_OK && i < count; ++i) {
                status = japic_ipc_rpc_get_bytes(&reader, &name, &name_size);
                if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &callback_id);
                if (status == JAPIC_OK && i == 0) registered_callback_id = callback_id;
            }
            if (status == JAPIC_OK && reader.offset != frame.payload_size)
                status = JAPIC_ERR_PROTOCOL;
            (void)object; (void)name; (void)name_size;
            status = send_result(&transport.io, frame.opcode, frame.request_id,
                                 status, 0);
        } else if (frame.opcode == JAPIC_IPC_OP_CREATE_STRING) {
            japic_ipc_rpc_reader_t reader; const uint8_t *data; size_t size;
            japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
            status = japic_ipc_rpc_get_bytes(&reader, &data, &size);
            if (status == JAPIC_OK && reader.offset != frame.payload_size)
                status = JAPIC_ERR_PROTOCOL;
            if (status == JAPIC_OK)
                status = send_result(&transport.io, frame.opcode, frame.request_id,
                                     JAPIC_OK, (japic_handle_t)(0x1000u + size));
        } else if (frame.opcode == JAPIC_IPC_OP_CALL) {
            japic_ipc_rpc_reader_t reader; uint64_t function, this_value, argument;
            uint32_t argc; size_t i;
            japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
            status = japic_ipc_rpc_get_u64(&reader, &function);
            if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &this_value);
            if (status == JAPIC_OK) status = japic_ipc_rpc_get_u32(&reader, &argc);
            for (i = 0; status == JAPIC_OK && i < argc; ++i)
                status = japic_ipc_rpc_get_u64(&reader, &argument);
            if (status == JAPIC_OK && reader.offset != frame.payload_size)
                status = JAPIC_ERR_PROTOCOL;
            if (status == JAPIC_OK && registered_callback_id != 0) {
                uint8_t invoke_payload[20]; japic_ipc_rpc_writer_t invoke_writer;
                japic_ipc_frame_t callback_response; japic_handle_t nested_result = 0;
                japic_request_id_t invoke_id = 9000;
                japic_ipc_rpc_writer_init(&invoke_writer, invoke_payload, sizeof(invoke_payload));
                status = japic_ipc_rpc_put_u64(&invoke_writer, registered_callback_id);
                if (status == JAPIC_OK) status = japic_ipc_rpc_put_u64(&invoke_writer, 0);
                if (status == JAPIC_OK) status = japic_ipc_rpc_put_u32(&invoke_writer, 0);
                if (status == JAPIC_OK) status = japic_ipc_write_frame(&transport.io,
                    JAPIC_IPC_OP_INVOKE_CALLBACK, JAPIC_IPC_FLAG_REQUEST, invoke_id,
                    invoke_payload, invoke_writer.size);
                memset(&callback_response, 0, sizeof(callback_response));
                if (status == JAPIC_OK) status = japic_ipc_read_frame(&transport.io, &callback_response);
                if (status == JAPIC_OK && callback_response.opcode == JAPIC_IPC_OP_CREATE_STRING &&
                    (callback_response.flags & JAPIC_IPC_FLAG_REQUEST) != 0) {
                    status = send_result(&transport.io, JAPIC_IPC_OP_CREATE_STRING,
                                         callback_response.request_id, JAPIC_OK, 0x5000u);
                    japic_ipc_frame_dispose(&callback_response);
                    if (status == JAPIC_OK) status = japic_ipc_read_frame(&transport.io, &callback_response);
                }
                if (status == JAPIC_OK && callback_response.opcode == JAPIC_IPC_OP_INVOKE_CALLBACK &&
                    (callback_response.flags & JAPIC_IPC_FLAG_RESPONSE) != 0 &&
                    callback_response.request_id == invoke_id && callback_response.payload_size >= 12) {
                    japic_ipc_rpc_reader_t callback_reader; uint32_t callback_status;
                    japic_ipc_rpc_reader_init(&callback_reader, callback_response.payload, callback_response.payload_size);
                    status = japic_ipc_rpc_get_u32(&callback_reader, &callback_status);
                    if (status == JAPIC_OK && callback_status != JAPIC_OK)
                        status = (japic_status_t)(int32_t)callback_status;
                    if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&callback_reader, &nested_result);
                } else if (status == JAPIC_OK) status = JAPIC_ERR_PROTOCOL;
                japic_ipc_frame_dispose(&callback_response);
                if (status == JAPIC_OK) status = send_result(&transport.io, frame.opcode,
                    frame.request_id, JAPIC_OK, nested_result);
            } else if (status == JAPIC_OK) {
                status = send_result(&transport.io, frame.opcode, frame.request_id,
                                     JAPIC_OK, (japic_handle_t)(function + 1));
            }
            (void)this_value;
        } else if (frame.opcode == JAPIC_IPC_OP_SHUTDOWN) {
            status = japic_ipc_rpc_send_shutdown_ack(&transport.io, frame.request_id);
            japic_ipc_frame_dispose(&frame); japic_ipc_transport_close(&transport);
            return status == JAPIC_OK ? 0 : 7;
        } else {
            status = JAPIC_ERR_UNSUPPORTED;
        }
        japic_ipc_frame_dispose(&frame);
        if (status != JAPIC_OK) { japic_ipc_transport_close(&transport); return 8; }
    }
}

int main(int argc, char **argv)
{
    if (argc != 3 || strcmp(argv[1], "--endpoint") != 0) return 1;
    return worker_loop(argv[2]);
}
