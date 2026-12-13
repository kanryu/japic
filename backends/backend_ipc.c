#include "japic_ipc_backend.h"
#include "japic_ipc_rpc.h"
#include "japic_ipc_rpc_codec.h"

#include <stdlib.h>
#include <string.h>

typedef struct japic_ipc_state_t {
    japic_ipc_transport_t *transport;
    japic_request_id_t next_request_id;
    struct japic_ipc_callback_t *callbacks;
    size_t callback_count;
    size_t callback_capacity;
    uint64_t next_callback_id;
} japic_ipc_state_t;

typedef struct japic_ipc_callback_t {
    uint64_t id;
    japic_native_callback_fn callback;
    void *user_data;
} japic_ipc_callback_t;

static japic_status_t unsupported_value(japic_env_t *env, japic_handle_t h, japic_value_t *v)
{ (void)env; (void)h; (void)v; return JAPIC_ERR_UNSUPPORTED; }
static japic_status_t unsupported_property(japic_env_t *env, japic_handle_t o, const char *n, size_t z, japic_handle_t v)
{ (void)env; (void)o; (void)n; (void)z; (void)v; return JAPIC_ERR_UNSUPPORTED; }
static japic_status_t unsupported_throw(japic_env_t *env, const uint8_t *m, size_t z)
{ (void)env; (void)m; (void)z; return JAPIC_ERR_UNSUPPORTED; }
static japic_status_t unsupported_attach(japic_env_t *env, japic_handle_t o, void *p, void (*f)(void *))
{ (void)env; (void)o; (void)p; (void)f; return JAPIC_ERR_UNSUPPORTED; }
static japic_status_t unsupported_external(japic_env_t *env, japic_handle_t o, void **p)
{ (void)env; (void)o; (void)p; return JAPIC_ERR_UNSUPPORTED; }

struct japic_handle_scope_t { japic_handle_t remote_scope; };

static japic_ipc_callback_t *find_callback(japic_ipc_state_t *state, uint64_t id)
{
    size_t i;
    for (i = 0; i < state->callback_count; ++i)
        if (state->callbacks[i].id == id) return &state->callbacks[i];
    return NULL;
}

static japic_status_t ipc_wait_response(japic_env_t *env, uint16_t opcode,
                                        japic_request_id_t request_id,
                                        japic_ipc_frame_t *out_frame);

static japic_status_t ipc_invoke_callback(japic_env_t *env,
                                          const japic_ipc_frame_t *frame)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    japic_ipc_rpc_reader_t reader;
    uint64_t callback_id, this_value; uint32_t argc;
    japic_handle_t result = JAPIC_INVALID_HANDLE;
    japic_handle_t *argv = NULL; size_t i;
    japic_status_t status;
    uint8_t response[12]; japic_ipc_rpc_writer_t writer;
    japic_ipc_callback_t *entry;
    if (state == NULL || frame->payload_size < 20) return JAPIC_ERR_PROTOCOL;
    japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
    status = japic_ipc_rpc_get_u64(&reader, &callback_id);
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &this_value);
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_u32(&reader, &argc);
    if (status != JAPIC_OK || argc > (reader.size - reader.offset) / 8) return JAPIC_ERR_PROTOCOL;
    argv = argc ? (japic_handle_t *)calloc(argc, sizeof(*argv)) : NULL;
    if (argc != 0 && argv == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    for (i = 0; status == JAPIC_OK && i < argc; ++i) {
        uint64_t value; status = japic_ipc_rpc_get_u64(&reader, &value); argv[i] = (japic_handle_t)value;
    }
    if (status == JAPIC_OK && reader.offset != reader.size) status = JAPIC_ERR_PROTOCOL;
    entry = status == JAPIC_OK ? find_callback(state, callback_id) : NULL;
    if (status == JAPIC_OK && entry == NULL) status = JAPIC_ERR_INVALID_ARGUMENT;
    if (status == JAPIC_OK)
        status = entry->callback(env, (japic_handle_t)this_value, argv, argc, &result, entry->user_data);
    free(argv);
    japic_ipc_rpc_writer_init(&writer, response, sizeof(response));
    if (japic_ipc_rpc_put_u32(&writer, (uint32_t)(int32_t)status) != JAPIC_OK ||
        japic_ipc_rpc_put_u64(&writer, result) != JAPIC_OK) return JAPIC_ERR_PROTOCOL;
    return japic_ipc_write_frame(&state->transport->io, JAPIC_IPC_OP_INVOKE_CALLBACK,
        (uint16_t)(JAPIC_IPC_FLAG_RESPONSE | (status == JAPIC_OK ? 0 : JAPIC_IPC_FLAG_ERROR)),
        frame->request_id, response, writer.size);
}

static japic_status_t ipc_wait_response(japic_env_t *env, uint16_t opcode,
                                        japic_request_id_t request_id,
                                        japic_ipc_frame_t *out_frame)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    japic_status_t status;
    for (;;) {
        status = japic_ipc_read_frame(&state->transport->io, out_frame);
        if (status != JAPIC_OK) return status;
        if ((out_frame->flags & JAPIC_IPC_FLAG_REQUEST) != 0 &&
            out_frame->opcode == JAPIC_IPC_OP_INVOKE_CALLBACK) {
            status = ipc_invoke_callback(env, out_frame);
            japic_ipc_frame_dispose(out_frame);
            if (status != JAPIC_OK) return status;
            continue;
        }
        if ((out_frame->flags & JAPIC_IPC_FLAG_RESPONSE) != 0 &&
            out_frame->opcode == opcode && out_frame->request_id == request_id)
            return JAPIC_OK;
        japic_ipc_frame_dispose(out_frame);
        return JAPIC_ERR_PROTOCOL;
    }
}

static japic_status_t ipc_create_string(japic_env_t *env, const uint8_t *data,
                                        size_t size, japic_handle_t *result)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    uint8_t *payload; size_t capacity = 4 + size; japic_ipc_rpc_writer_t writer;
    japic_ipc_frame_t frame; japic_status_t status; uint32_t raw_status; uint64_t handle;
    if (state == NULL || result == NULL || size > JAPIC_IPC_MAX_PAYLOAD - 4) return JAPIC_ERR_INVALID_ARGUMENT;
    payload = (uint8_t *)malloc(capacity);
    if (payload == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    japic_ipc_rpc_writer_init(&writer, payload, capacity);
    if (japic_ipc_rpc_put_bytes(&writer, data, size) != JAPIC_OK) { free(payload); return JAPIC_ERR_PROTOCOL; }
    memset(&frame, 0, sizeof(frame));
    {
        japic_request_id_t id = state->next_request_id++;
        status = japic_ipc_write_frame(&state->transport->io, JAPIC_IPC_OP_CREATE_STRING,
                                       JAPIC_IPC_FLAG_REQUEST, id, payload, writer.size);
        if (status == JAPIC_OK) status = ipc_wait_response(env, JAPIC_IPC_OP_CREATE_STRING, id, &frame);
        if (status != JAPIC_OK) { free(payload); return status; }
        if (frame.opcode != JAPIC_IPC_OP_CREATE_STRING || frame.request_id != id ||
            (frame.flags & JAPIC_IPC_FLAG_RESPONSE) == 0) { free(payload); japic_ipc_frame_dispose(&frame); return JAPIC_ERR_PROTOCOL; }
    }
    free(payload);
    japic_ipc_rpc_reader_t reader; japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
    status = japic_ipc_rpc_get_u32(&reader, &raw_status);
    if (status == JAPIC_OK && raw_status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &handle);
    if (status == JAPIC_OK && raw_status != JAPIC_OK) status = (japic_status_t)(int32_t)raw_status;
    if (status == JAPIC_OK) *result = (japic_handle_t)handle;
    japic_ipc_frame_dispose(&frame);
    return status;
}

static japic_status_t ipc_simple_result(japic_env_t *env, uint16_t opcode,
                                        const uint8_t *payload, size_t size,
                                        japic_handle_t *result)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    japic_ipc_frame_t frame; japic_status_t status; uint32_t raw_status; uint64_t handle;
    japic_ipc_rpc_reader_t reader; japic_request_id_t id;
    memset(&frame, 0, sizeof(frame)); id = state->next_request_id++;
    status = japic_ipc_write_frame(&state->transport->io, opcode, JAPIC_IPC_FLAG_REQUEST,
                                   id, payload, size);
    if (status == JAPIC_OK) status = ipc_wait_response(env, opcode, id, &frame);
    if (status != JAPIC_OK) return status;
    if (frame.opcode != opcode || frame.request_id != id ||
        (frame.flags & JAPIC_IPC_FLAG_RESPONSE) == 0) {
        japic_ipc_frame_dispose(&frame); return JAPIC_ERR_PROTOCOL;
    }
    japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
    status = japic_ipc_rpc_get_u32(&reader, &raw_status);
    if (status == JAPIC_OK && raw_status == JAPIC_OK)
        status = japic_ipc_rpc_get_u64(&reader, &handle);
    if (status == JAPIC_OK && raw_status != JAPIC_OK)
        status = (japic_status_t)(int32_t)raw_status;
    if (status == JAPIC_OK && result != NULL) *result = (japic_handle_t)handle;
    japic_ipc_frame_dispose(&frame); return status;
}

static japic_status_t ipc_begin_scope(japic_env_t *env, japic_handle_scope_t **scope)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    struct japic_handle_scope_t *local; japic_handle_t remote; japic_status_t status;
    if (state == NULL || scope == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    status = ipc_simple_result(env, JAPIC_IPC_OP_BEGIN_SCOPE, NULL, 0, &remote);
    if (status != JAPIC_OK) return status;
    local = (struct japic_handle_scope_t *)calloc(1, sizeof(*local));
    if (local == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    local->remote_scope = remote; *scope = local; return JAPIC_OK;
}

static void ipc_end_scope(japic_env_t *env, japic_handle_scope_t *scope)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    uint8_t payload[8]; japic_ipc_rpc_writer_t writer;
    if (state != NULL && scope != NULL) {
        japic_ipc_rpc_writer_init(&writer, payload, sizeof(payload));
        if (japic_ipc_rpc_put_u64(&writer, scope->remote_scope) == JAPIC_OK)
            (void)ipc_simple_result(env, JAPIC_IPC_OP_END_SCOPE,
                                    payload, writer.size, NULL);
    }
    free(scope);
}

static japic_status_t ipc_create_object(japic_env_t *env, japic_handle_t *result)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    if (state == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    return ipc_simple_result(env, JAPIC_IPC_OP_CREATE_OBJECT, NULL, 0, result);
}

static japic_status_t ipc_define_properties(japic_env_t *env, japic_handle_t object,
                                            const japic_property_def_t *defs, size_t count)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    uint8_t *payload; size_t capacity = 12, i; uint64_t *ids;
    japic_ipc_rpc_writer_t writer; japic_handle_t ignored; japic_status_t status;
    if (state == NULL || (count != 0 && defs == NULL)) return JAPIC_ERR_INVALID_ARGUMENT;
    ids = count ? (uint64_t *)calloc(count, sizeof(*ids)) : NULL;
    if (count != 0 && ids == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    for (i = 0; i < count; ++i) {
        if (defs[i].name == NULL || defs[i].callback == NULL || defs[i].name_size > UINT32_MAX) {
            free(ids); return JAPIC_ERR_INVALID_ARGUMENT;
        }
        if (capacity > SIZE_MAX - 12 - defs[i].name_size - 8) {
            free(ids); return JAPIC_ERR_OUT_OF_MEMORY;
        }
        capacity += 12 + defs[i].name_size;
    }
    if (capacity > JAPIC_IPC_MAX_PAYLOAD) { free(ids); return JAPIC_ERR_INVALID_ARGUMENT; }
    payload = (uint8_t *)malloc(capacity);
    if (payload == NULL) { free(ids); return JAPIC_ERR_OUT_OF_MEMORY; }
    japic_ipc_rpc_writer_init(&writer, payload, capacity);
    status = japic_ipc_rpc_put_u64(&writer, object);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_u32(&writer, (uint32_t)count);
    for (i = 0; status == JAPIC_OK && i < count; ++i) {
        ids[i] = state->next_callback_id++;
        status = japic_ipc_rpc_put_bytes(&writer, (const uint8_t *)defs[i].name, defs[i].name_size);
        if (status == JAPIC_OK) status = japic_ipc_rpc_put_u64(&writer, ids[i]);
    }
    if (status == JAPIC_OK) {
        japic_ipc_callback_t *grown;
        if (state->callback_count > SIZE_MAX - count) status = JAPIC_ERR_OUT_OF_MEMORY;
        else {
            grown = (japic_ipc_callback_t *)realloc(state->callbacks,
                (state->callback_count + count) * sizeof(*grown));
            if (grown == NULL && count != 0) status = JAPIC_ERR_OUT_OF_MEMORY;
            else if (count != 0) {
                state->callbacks = grown;
                for (i = 0; i < count; ++i) {
                    state->callbacks[state->callback_count + i].id = ids[i];
                    state->callbacks[state->callback_count + i].callback = defs[i].callback;
                    state->callbacks[state->callback_count + i].user_data = defs[i].user_data;
                }
                state->callback_count += count;
            }
        }
    }
    if (status == JAPIC_OK) status = ipc_simple_result(env, JAPIC_IPC_OP_DEFINE_PROPERTIES,
                                                        payload, writer.size, &ignored);
    free(ids); free(payload); return status;
}

static japic_status_t ipc_call(japic_env_t *env, japic_handle_t function,
                               japic_handle_t this_value, const japic_handle_t *argv,
                               size_t argc, japic_handle_t *result)
{
    japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
    uint8_t *payload; size_t capacity = 20 + argc * 8; japic_ipc_rpc_writer_t writer;
    japic_ipc_frame_t frame; japic_status_t status; uint32_t raw_status; uint64_t handle; size_t i;
    if (state == NULL || result == NULL || argc > (SIZE_MAX - 20) / 8) return JAPIC_ERR_INVALID_ARGUMENT;
    payload = (uint8_t *)malloc(capacity); if (payload == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    japic_ipc_rpc_writer_init(&writer, payload, capacity);
    status = japic_ipc_rpc_put_u64(&writer, function);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_u64(&writer, this_value);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_u32(&writer, (uint32_t)argc);
    for (i = 0; status == JAPIC_OK && i < argc; ++i) status = japic_ipc_rpc_put_u64(&writer, argv[i]);
    memset(&frame, 0, sizeof(frame));
    if (status == JAPIC_OK) {
        japic_request_id_t id = state->next_request_id++;
        status = japic_ipc_write_frame(&state->transport->io, JAPIC_IPC_OP_CALL, JAPIC_IPC_FLAG_REQUEST, id, payload, writer.size);
        if (status == JAPIC_OK) status = ipc_wait_response(env, JAPIC_IPC_OP_CALL, id, &frame);
        if (status == JAPIC_OK && (frame.opcode != JAPIC_IPC_OP_CALL || frame.request_id != id || (frame.flags & JAPIC_IPC_FLAG_RESPONSE) == 0)) status = JAPIC_ERR_PROTOCOL;
    }
    free(payload); if (status != JAPIC_OK) { japic_ipc_frame_dispose(&frame); return status; }
    japic_ipc_rpc_reader_t reader; japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
    status = japic_ipc_rpc_get_u32(&reader, &raw_status);
    if (status == JAPIC_OK && raw_status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &handle);
    if (status == JAPIC_OK && raw_status != JAPIC_OK) status = (japic_status_t)(int32_t)raw_status;
    if (status == JAPIC_OK) *result = (japic_handle_t)handle;
    japic_ipc_frame_dispose(&frame); return status;
}

static const japic_vtable_t ipc_vtable = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_vtable_t),
    ipc_begin_scope, ipc_end_scope, ipc_create_object, ipc_create_string,
    unsupported_value, unsupported_property, ipc_define_properties, ipc_call,
    unsupported_throw, unsupported_attach, unsupported_external
};

japic_status_t japic_ipc_init(japic_env_t *env, japic_ipc_transport_t *transport)
{
    japic_ipc_state_t *state;
    if (env == NULL || transport == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    state = (japic_ipc_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    state->transport = transport; state->next_request_id = 100; state->next_callback_id = 1;
    memset(env, 0, sizeof(*env)); env->abi_version = JAPIC_ABI_VERSION;
    env->struct_size = (uint32_t)sizeof(*env); env->api = &ipc_vtable; env->backend_data = state;
    return JAPIC_OK;
}

japic_status_t japic_ipc_init_with_permissions(
    japic_env_t *env, japic_ipc_transport_t *transport,
    const japic_permissions_t *permissions)
{
    uint8_t *payload;
    size_t capacity = 8u + 2u * JAPIC_MAX_PERMISSION_RULES *
        (4u + JAPIC_PERMISSION_TEXT_SIZE);
    size_t i;
    japic_ipc_rpc_writer_t writer;
    japic_status_t status;
    japic_handle_t ignored;

    status = japic_ipc_init(env, transport);
    if (status != JAPIC_OK || permissions == NULL) return status;
    if (permissions->fs_count > JAPIC_MAX_PERMISSION_RULES ||
        permissions->net_count > JAPIC_MAX_PERMISSION_RULES) {
        japic_ipc_shutdown(env);
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    payload = (uint8_t *)malloc(capacity);
    if (payload == NULL) {
        japic_ipc_shutdown(env);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    japic_ipc_rpc_writer_init(&writer, payload, capacity);
    status = japic_ipc_rpc_put_u32(&writer, (uint32_t)permissions->fs_count);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_u32(&writer, (uint32_t)permissions->net_count);
    for (i = 0; status == JAPIC_OK && i < permissions->fs_count; ++i)
        status = japic_ipc_rpc_put_bytes(&writer,
            (const uint8_t *)permissions->fs_roots[i], strlen(permissions->fs_roots[i]));
    for (i = 0; status == JAPIC_OK && i < permissions->net_count; ++i)
        status = japic_ipc_rpc_put_bytes(&writer,
            (const uint8_t *)permissions->net_hosts[i], strlen(permissions->net_hosts[i]));
    if (status == JAPIC_OK)
        status = ipc_simple_result(env, JAPIC_IPC_OP_SET_PERMISSIONS,
                                   payload, writer.size, &ignored);
    free(payload);
    if (status != JAPIC_OK) japic_ipc_shutdown(env);
    return status;
}

void japic_ipc_shutdown(japic_env_t *env)
{
    if (env == NULL) return;
    if (env->backend_data != NULL) {
        japic_ipc_state_t *state = (japic_ipc_state_t *)env->backend_data;
        free(state->callbacks); free(state);
    }
    env->backend_data = NULL; env->api = NULL;
}

japic_status_t japic_ipc_load_plugin(japic_env_t *env, const char *path,
                                     japic_handle_t *exports)
{
    japic_ipc_state_t *state = env == NULL ? NULL :
        (japic_ipc_state_t *)env->backend_data;
    size_t path_size;
    uint8_t *payload;
    japic_ipc_rpc_writer_t writer;
    japic_ipc_frame_t frame;
    japic_ipc_rpc_reader_t reader;
    japic_request_id_t id;
    uint32_t raw_status;
    uint64_t handle = JAPIC_INVALID_HANDLE;
    japic_status_t status;

    if (state == NULL || path == NULL || exports == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    path_size = strlen(path);
    if (path_size > JAPIC_IPC_MAX_PAYLOAD - 4u) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    payload = (uint8_t *)malloc(4u + path_size);
    if (payload == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    japic_ipc_rpc_writer_init(&writer, payload, 4u + path_size);
    status = japic_ipc_rpc_put_bytes(&writer, (const uint8_t *)path, path_size);
    memset(&frame, 0, sizeof(frame));
    id = state->next_request_id++;
    if (status == JAPIC_OK) {
        status = japic_ipc_write_frame(&state->transport->io,
            JAPIC_IPC_OP_LOAD_PLUGIN, JAPIC_IPC_FLAG_REQUEST, id,
            payload, writer.size);
    }
    free(payload);
    if (status == JAPIC_OK) {
        status = ipc_wait_response(env, JAPIC_IPC_OP_LOAD_PLUGIN, id, &frame);
    }
    if (status != JAPIC_OK) return status;
    if (frame.opcode != JAPIC_IPC_OP_LOAD_PLUGIN ||
        frame.request_id != id ||
        (frame.flags & JAPIC_IPC_FLAG_RESPONSE) == 0) {
        japic_ipc_frame_dispose(&frame);
        return JAPIC_ERR_PROTOCOL;
    }
    japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
    status = japic_ipc_rpc_get_u32(&reader, &raw_status);
    if (status == JAPIC_OK && raw_status == JAPIC_OK) {
        status = japic_ipc_rpc_get_u64(&reader, &handle);
    }
    if (status == JAPIC_OK && raw_status != JAPIC_OK) {
        status = (japic_status_t)(int32_t)raw_status;
    }
    if (status == JAPIC_OK && reader.offset != reader.size) {
        status = JAPIC_ERR_PROTOCOL;
    }
    if (status == JAPIC_OK) *exports = (japic_handle_t)handle;
    japic_ipc_frame_dispose(&frame);
    return status;
}

japic_status_t japic_ipc_eval(japic_env_t *env, japic_handle_t target_object,
                              const uint8_t *script, size_t script_size,
                              uint8_t **result, size_t *result_size)
{
    japic_ipc_state_t *state = env == NULL ? NULL : (japic_ipc_state_t *)env->backend_data;
    uint8_t *payload; size_t capacity = 12 + script_size; japic_ipc_rpc_writer_t writer;
    japic_ipc_frame_t frame; japic_ipc_rpc_reader_t reader; uint32_t raw_status;
    const uint8_t *bytes; size_t size; japic_status_t status; japic_request_id_t id;
    if (state == NULL || result == NULL || result_size == NULL || script_size > JAPIC_IPC_MAX_PAYLOAD - 12 ||
        (script_size != 0 && script == NULL)) return JAPIC_ERR_INVALID_ARGUMENT;
    *result = NULL; *result_size = 0; payload = (uint8_t *)malloc(capacity);
    if (payload == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    japic_ipc_rpc_writer_init(&writer, payload, capacity);
    status = japic_ipc_rpc_put_u64(&writer, target_object);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_bytes(&writer, script, script_size);
    id = state->next_request_id++; memset(&frame, 0, sizeof(frame));
    if (status == JAPIC_OK) status = japic_ipc_write_frame(&state->transport->io, JAPIC_IPC_OP_EVAL, JAPIC_IPC_FLAG_REQUEST, id, payload, writer.size);
    free(payload); if (status == JAPIC_OK) status = ipc_wait_response(env, JAPIC_IPC_OP_EVAL, id, &frame);
    if (status != JAPIC_OK) return status;
    if (frame.payload_size < 4) { japic_ipc_frame_dispose(&frame); return JAPIC_ERR_PROTOCOL; }
    japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
    status = japic_ipc_rpc_get_u32(&reader, &raw_status);
    if (status == JAPIC_OK && raw_status != JAPIC_OK) status = (japic_status_t)(int32_t)raw_status;
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_bytes(&reader, &bytes, &size);
    if (status == JAPIC_OK) {
        *result = (uint8_t *)malloc(size + 1); if (*result == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
        else { memcpy(*result, bytes, size); (*result)[size] = 0; *result_size = size; }
    }
    japic_ipc_frame_dispose(&frame); return status;
}
