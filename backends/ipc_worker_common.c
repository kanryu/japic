#include "japic_ipc_worker.h"
#include "japic_ipc_rpc.h"
#include "japic_ipc_transport.h"
#include "japic_ipc_rpc_codec.h"
#include "japic_loader.h"
#include "japic_permissions.h"

#include <stdlib.h>
#include <string.h>

static japic_status_t send_eval_result(const japic_ipc_io_t *io,
                                       japic_request_id_t request_id,
                                       japic_status_t status,
                                       const uint8_t *data, size_t size)
{
    uint8_t *payload;
    japic_ipc_rpc_writer_t writer;
    japic_status_t result;
    if (size > JAPIC_IPC_MAX_PAYLOAD - 8u) return JAPIC_ERR_INVALID_ARGUMENT;
    payload = (uint8_t *)malloc(8u + size);
    if (payload == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    japic_ipc_rpc_writer_init(&writer, payload, 8u + size);
    result = japic_ipc_rpc_put_u32(&writer, (uint32_t)(int32_t)status);
    if (result == JAPIC_OK) result = japic_ipc_rpc_put_bytes(&writer, data, size);
    if (result == JAPIC_OK) result = japic_ipc_write_frame(io, JAPIC_IPC_OP_EVAL,
        (uint16_t)(JAPIC_IPC_FLAG_RESPONSE |
                   (status == JAPIC_OK ? 0 : JAPIC_IPC_FLAG_ERROR)),
        request_id, payload, writer.size);
    free(payload);
    return result;
}

static japic_status_t send_unsupported(const japic_ipc_io_t *io,
                                       const japic_ipc_frame_t *frame)
{
    uint8_t payload[12];
    japic_ipc_rpc_writer_t writer;
    japic_ipc_rpc_writer_init(&writer, payload, sizeof(payload));
    if (japic_ipc_rpc_put_u32(&writer, (uint32_t)(int32_t)JAPIC_ERR_UNSUPPORTED) != JAPIC_OK ||
        japic_ipc_rpc_put_u64(&writer, JAPIC_INVALID_HANDLE) != JAPIC_OK)
        return JAPIC_ERR_PROTOCOL;
    return japic_ipc_write_frame(io, frame->opcode,
        JAPIC_IPC_FLAG_RESPONSE | JAPIC_IPC_FLAG_ERROR,
        frame->request_id, payload, writer.size);
}

typedef struct worker_plugin_t {
    japic_plugin_handle_t handle;
} worker_plugin_t;

typedef struct worker_state_t worker_state_t;
typedef struct worker_callback_ref_t {
    worker_state_t *state;
    uint64_t callback_id;
    void *user_data;
} worker_callback_ref_t;

struct worker_state_t {
    japic_env_t *env;
    const japic_ipc_worker_hooks_t *hooks;
    japic_ipc_transport_t *transport;
    japic_request_id_t next_request_id;
    japic_permissions_t permissions;
    worker_plugin_t *plugins;
    size_t plugin_count;
    japic_handle_scope_t *scopes[32];
    worker_callback_ref_t **callbacks;
    size_t callback_count;
    int shutdown_requested;
};

static japic_status_t send_handle_result(const japic_ipc_io_t *io,
                                         const japic_ipc_frame_t *frame,
                                         japic_status_t status,
                                         japic_handle_t handle);
static japic_status_t handle_basic_vtable(worker_state_t *state,
                                          const japic_ipc_frame_t *frame);
static japic_status_t dispatch_request(worker_state_t *state,
                                       const japic_ipc_frame_t *frame);

static japic_status_t invoke_host_callback(japic_env_t *env,
    japic_handle_t this_value, const japic_handle_t *argv, size_t argc,
    japic_handle_t *result, void *user_data)
{
    worker_callback_ref_t *ref = (worker_callback_ref_t *)user_data;
    worker_state_t *state = ref == NULL ? NULL : ref->state;
    size_t capacity, i;
    uint8_t *payload;
    japic_ipc_rpc_writer_t writer;
    japic_ipc_frame_t frame;
    japic_status_t status;
    japic_request_id_t request_id;
    if (env == NULL || state == NULL || result == NULL || argc > (SIZE_MAX - 20u) / 8u)
        return JAPIC_ERR_INVALID_ARGUMENT;
    capacity = 20u + argc * 8u;
    payload = (uint8_t *)malloc(capacity);
    if (payload == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    japic_ipc_rpc_writer_init(&writer, payload, capacity);
    status = japic_ipc_rpc_put_u64(&writer, ref->callback_id);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_u64(&writer, this_value);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_u32(&writer, (uint32_t)argc);
    for (i = 0; status == JAPIC_OK && i < argc; ++i)
        status = japic_ipc_rpc_put_u64(&writer, argv[i]);
    memset(&frame, 0, sizeof(frame));
    request_id = state->next_request_id++;
    if (status == JAPIC_OK) status = japic_ipc_write_frame(&state->transport->io,
        JAPIC_IPC_OP_INVOKE_CALLBACK, JAPIC_IPC_FLAG_REQUEST,
        request_id, payload, writer.size);
    free(payload);
    if (status != JAPIC_OK) return status;
    for (;;) {
        status = japic_ipc_read_frame(&state->transport->io, &frame);
        if (status != JAPIC_OK) break;
        if ((frame.flags & JAPIC_IPC_FLAG_REQUEST) != 0) {
            status = dispatch_request(state, &frame);
            if (status == JAPIC_ERR_UNSUPPORTED)
                status = send_unsupported(&state->transport->io, &frame);
            japic_ipc_frame_dispose(&frame);
            if (status != JAPIC_OK || state->shutdown_requested) break;
            continue;
        }
        if (frame.opcode != JAPIC_IPC_OP_INVOKE_CALLBACK ||
            frame.request_id != request_id ||
            (frame.flags & JAPIC_IPC_FLAG_RESPONSE) == 0 ||
            frame.payload_size != 12)
            status = JAPIC_ERR_PROTOCOL;
        break;
    }
    if (status == JAPIC_OK) {
        japic_ipc_rpc_reader_t reader;
        uint32_t raw_status; uint64_t value;
        japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
        status = japic_ipc_rpc_get_u32(&reader, &raw_status);
        if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &value);
        if (status == JAPIC_OK && raw_status != JAPIC_OK) status = (japic_status_t)(int32_t)raw_status;
        if (status == JAPIC_OK) *result = (japic_handle_t)value;
    }
    japic_ipc_frame_dispose(&frame);
    return status;
}

static japic_status_t handle_define_properties(worker_state_t *state,
                                               const japic_ipc_frame_t *frame)
{
    japic_ipc_rpc_reader_t reader; japic_property_def_t *defs = NULL;
    worker_callback_ref_t **refs = NULL; const uint8_t *name; size_t name_size;
    uint64_t object, callback_id; uint32_t count, i; japic_status_t status;
    japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
    status = japic_ipc_rpc_get_u64(&reader, &object);
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_u32(&reader, &count);
    if (status != JAPIC_OK || count > 1024u) return status == JAPIC_OK ? JAPIC_ERR_PROTOCOL : status;
    defs = (japic_property_def_t *)calloc(count, sizeof(*defs));
    refs = count ? (worker_callback_ref_t **)calloc(count, sizeof(*refs)) : NULL;
    if ((count != 0 && (defs == NULL || refs == NULL))) { free(defs); free(refs); return JAPIC_ERR_OUT_OF_MEMORY; }
    for (i = 0; status == JAPIC_OK && i < count; ++i) {
        status = japic_ipc_rpc_get_bytes(&reader, &name, &name_size);
        if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &callback_id);
        if (status == JAPIC_OK) {
            char *copy = (char *)malloc(name_size + 1u);
            refs[i] = (worker_callback_ref_t *)calloc(1, sizeof(*refs[i]));
            if (copy == NULL || refs[i] == NULL) { free(copy); free(refs[i]); status = JAPIC_ERR_OUT_OF_MEMORY; }
            else { memcpy(copy, name, name_size); copy[name_size] = 0; refs[i]->state = state; refs[i]->callback_id = callback_id; defs[i].name = copy; defs[i].name_size = name_size; defs[i].callback = invoke_host_callback; defs[i].user_data = refs[i]; }
        }
    }
    if (status == JAPIC_OK && reader.offset != reader.size) status = JAPIC_ERR_PROTOCOL;
    if (status == JAPIC_OK) status = japic_define_properties(state->env, (japic_handle_t)object, defs, count);
    for (i = 0; i < count; ++i) { free((void *)defs[i].name); if (status != JAPIC_OK) free(refs[i]); }
    if (status == JAPIC_OK) { worker_callback_ref_t **grown = (worker_callback_ref_t **)realloc(state->callbacks, (state->callback_count + count) * sizeof(*grown)); if (grown == NULL && count != 0) status = JAPIC_ERR_OUT_OF_MEMORY; else { state->callbacks = grown; for (i = 0; i < count; ++i) state->callbacks[state->callback_count + i] = refs[i]; state->callback_count += count; } }
    free(refs); free(defs);
    return send_handle_result(&state->transport->io, frame, status, 0);
}

static japic_status_t send_handle_result(const japic_ipc_io_t *io,
                                         const japic_ipc_frame_t *frame,
                                         japic_status_t status,
                                         japic_handle_t handle)
{
    uint8_t payload[12];
    japic_ipc_rpc_writer_t writer;
    japic_ipc_rpc_writer_init(&writer, payload, sizeof(payload));
    if (japic_ipc_rpc_put_u32(&writer, (uint32_t)(int32_t)status) != JAPIC_OK ||
        japic_ipc_rpc_put_u64(&writer, handle) != JAPIC_OK)
        return JAPIC_ERR_PROTOCOL;
    return japic_ipc_write_frame(io, frame->opcode,
        (uint16_t)(JAPIC_IPC_FLAG_RESPONSE |
                   (status == JAPIC_OK ? 0 : JAPIC_IPC_FLAG_ERROR)),
        frame->request_id, payload, writer.size);
}

static japic_status_t apply_permissions(japic_env_t *env,
                                         japic_permissions_t *active,
                                         const japic_ipc_frame_t *frame)
{
    japic_permissions_t parsed;
    japic_ipc_rpc_reader_t reader;
    uint32_t fs_count, net_count, i;
    const uint8_t *data;
    size_t size;
    char text[JAPIC_PERMISSION_TEXT_SIZE];
    japic_status_t status;
    if (env == NULL || active == NULL) return JAPIC_ERR_UNSUPPORTED;
    japic_permissions_init(&parsed);
    japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
    status = japic_ipc_rpc_get_u32(&reader, &fs_count);
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_u32(&reader, &net_count);
    if (status == JAPIC_OK && (fs_count > JAPIC_MAX_PERMISSION_RULES ||
                               net_count > JAPIC_MAX_PERMISSION_RULES))
        status = JAPIC_ERR_PROTOCOL;
    for (i = 0; status == JAPIC_OK && i < fs_count; ++i) {
        status = japic_ipc_rpc_get_bytes(&reader, &data, &size);
        if (status == JAPIC_OK && (size >= sizeof(text) || memchr(data, 0, size) != NULL))
            status = JAPIC_ERR_INVALID_ARGUMENT;
        if (status == JAPIC_OK) { memcpy(text, data, size); text[size] = 0;
            if (!japic_permissions_allow_fs(&parsed, text)) status = JAPIC_ERR_INVALID_ARGUMENT; }
    }
    for (i = 0; status == JAPIC_OK && i < net_count; ++i) {
        status = japic_ipc_rpc_get_bytes(&reader, &data, &size);
        if (status == JAPIC_OK && (size >= sizeof(text) || memchr(data, 0, size) != NULL))
            status = JAPIC_ERR_INVALID_ARGUMENT;
        if (status == JAPIC_OK) { memcpy(text, data, size); text[size] = 0;
            if (!japic_permissions_allow_net(&parsed, text)) status = JAPIC_ERR_INVALID_ARGUMENT; }
    }
    if (status == JAPIC_OK && reader.offset != reader.size) status = JAPIC_ERR_PROTOCOL;
    if (status == JAPIC_OK) { *active = parsed; env->permissions = active; }
    return status;
}

static japic_status_t load_plugin(japic_env_t *env, worker_plugin_t **plugins,
                                  size_t *count, const japic_ipc_frame_t *frame,
                                  japic_handle_t *exports)
{
    japic_ipc_rpc_reader_t reader;
    const uint8_t *bytes;
    size_t size;
    char *path = NULL;
    japic_plugin_handle_t loaded = {0};
    worker_plugin_t *grown;
    japic_status_t status;
    if (env == NULL || plugins == NULL || count == NULL || exports == NULL)
        return JAPIC_ERR_UNSUPPORTED;
    japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
    status = japic_ipc_rpc_get_bytes(&reader, &bytes, &size);
    if (status == JAPIC_OK && (memchr(bytes, 0, size) != NULL || reader.offset != reader.size))
        status = JAPIC_ERR_INVALID_ARGUMENT;
    if (status == JAPIC_OK) {
        path = (char *)malloc(size + 1u);
        if (path == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
        else { memcpy(path, bytes, size); path[size] = 0; }
    }
    if (status == JAPIC_OK) status = japic_plugin_load(path, &loaded);
    if (status == JAPIC_OK && loaded.plugin == NULL) status = JAPIC_ERR_PROTOCOL;
    if (status == JAPIC_OK) status = loaded.plugin->initialize(env, exports);
    if (status != JAPIC_OK && loaded.native_handle != NULL) japic_plugin_unload(&loaded);
    if (status == JAPIC_OK) {
        grown = (worker_plugin_t *)realloc(*plugins, (*count + 1u) * sizeof(*grown));
        if (grown == NULL) { (void)japic_plugin_shutdown(loaded.plugin, env); japic_plugin_unload(&loaded); status = JAPIC_ERR_OUT_OF_MEMORY; }
        else { *plugins = grown; (*plugins)[(*count)++].handle = loaded; }
    }
    free(path);
    return status;
}

static japic_status_t handle_basic_vtable(worker_state_t *state,
                                          const japic_ipc_frame_t *frame)
{
    japic_ipc_rpc_reader_t reader;
    japic_status_t status;
    japic_handle_t handle = JAPIC_INVALID_HANDLE;
    size_t i;
    if (frame->opcode == JAPIC_IPC_OP_BEGIN_SCOPE) {
        japic_handle_scope_t *scope = NULL;
        if (frame->payload_size != 0) status = JAPIC_ERR_PROTOCOL;
        else status = japic_begin_scope(state->env, &scope);
        if (status == JAPIC_OK) {
            for (i = 0; i < 32; ++i) {
                if (state->scopes[i] == NULL) {
                    state->scopes[i] = scope;
                    return send_handle_result(&state->transport->io, frame,
                        JAPIC_OK, (japic_handle_t)(i + 1));
                }
            }
            japic_end_scope(state->env, scope);
            status = JAPIC_ERR_OUT_OF_MEMORY;
        }
        return send_handle_result(&state->transport->io, frame, status, 0);
    }
    if (frame->opcode == JAPIC_IPC_OP_END_SCOPE) {
        uint64_t id;
        japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
        status = japic_ipc_rpc_get_u64(&reader, &id);
        if (status == JAPIC_OK && (id == 0 || id > 32 ||
            reader.offset != reader.size || state->scopes[id - 1] == NULL))
            status = JAPIC_ERR_PROTOCOL;
        if (status == JAPIC_OK) {
            japic_end_scope(state->env, state->scopes[id - 1]);
            state->scopes[id - 1] = NULL;
        }
        return send_handle_result(&state->transport->io, frame, status, 0);
    }
    if (frame->opcode == JAPIC_IPC_OP_CREATE_OBJECT) {
        status = frame->payload_size == 0
            ? japic_create_object(state->env, &handle) : JAPIC_ERR_PROTOCOL;
        return send_handle_result(&state->transport->io, frame, status, handle);
    }
    if (frame->opcode == JAPIC_IPC_OP_CREATE_STRING) {
        const uint8_t *data;
        size_t size;
        japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
        status = japic_ipc_rpc_get_bytes(&reader, &data, &size);
        if (status == JAPIC_OK && reader.offset != reader.size) status = JAPIC_ERR_PROTOCOL;
        if (status == JAPIC_OK) status = japic_create_string(state->env, data, size, &handle);
        return send_handle_result(&state->transport->io, frame, status, handle);
    }
    return JAPIC_ERR_UNSUPPORTED;
}

static japic_status_t handle_call(worker_state_t *state,
                                  const japic_ipc_frame_t *frame)
{
    japic_ipc_rpc_reader_t reader; uint64_t function, this_value, value;
    uint32_t argc; japic_handle_t *argv = NULL; size_t i; japic_status_t status;
    japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
    status = japic_ipc_rpc_get_u64(&reader, &function);
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &this_value);
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_u32(&reader, &argc);
    if (status == JAPIC_OK && argc > (reader.size - reader.offset) / 8u) status = JAPIC_ERR_PROTOCOL;
    if (status == JAPIC_OK && argc != 0) argv = (japic_handle_t *)calloc(argc, sizeof(*argv));
    if (status == JAPIC_OK && argc != 0 && argv == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
    for (i = 0; status == JAPIC_OK && i < argc; ++i) { status = japic_ipc_rpc_get_u64(&reader, &value); argv[i] = (japic_handle_t)value; }
    if (status == JAPIC_OK && reader.offset != reader.size) status = JAPIC_ERR_PROTOCOL;
    if (status == JAPIC_OK) status = japic_call(state->env, (japic_handle_t)function, (japic_handle_t)this_value, argv, argc, &value);
    free(argv);
    return send_handle_result(&state->transport->io, frame, status,
                              status == JAPIC_OK ? (japic_handle_t)value : JAPIC_INVALID_HANDLE);
}

static japic_status_t handle_eval(worker_state_t *state,
                                  const japic_ipc_frame_t *frame)
{
    japic_ipc_rpc_reader_t reader;
    const uint8_t *script_bytes;
    size_t script_size, result_size = 0;
    uint64_t target = JAPIC_INVALID_HANDLE;
    uint8_t *script = NULL, *result = NULL;
    japic_status_t status, eval_status;
    if (state->hooks == NULL || state->hooks->eval == NULL)
        return send_eval_result(&state->transport->io, frame->request_id,
                                JAPIC_ERR_UNSUPPORTED, NULL, 0);
    japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
    status = japic_ipc_rpc_get_u64(&reader, &target);
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_bytes(&reader, &script_bytes, &script_size);
    if (status == JAPIC_OK && reader.offset != reader.size) status = JAPIC_ERR_PROTOCOL;
    if (status == JAPIC_OK) {
        script = (uint8_t *)malloc(script_size + 1u);
        if (script == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
        else { memcpy(script, script_bytes, script_size); script[script_size] = 0; }
    }
    if (status == JAPIC_OK) {
        eval_status = state->hooks->eval(state->hooks->engine,
            (japic_handle_t)target, (const char *)script, script_size,
            &result, &result_size);
        status = send_eval_result(&state->transport->io, frame->request_id,
            eval_status, result, eval_status == JAPIC_OK ? result_size : 0);
    } else {
        status = send_eval_result(&state->transport->io, frame->request_id,
                                  status, NULL, 0);
    }
    free(result); free(script);
    return status;
}

static japic_status_t dispatch_request(worker_state_t *state,
                                       const japic_ipc_frame_t *frame)
{
    if (frame->opcode == JAPIC_IPC_OP_EVAL) return handle_eval(state, frame);
    if (frame->opcode == JAPIC_IPC_OP_PING)
        return japic_ipc_rpc_send_pong(&state->transport->io, frame->request_id);
    if (frame->opcode == JAPIC_IPC_OP_SHUTDOWN) {
        japic_status_t status = japic_ipc_rpc_send_shutdown_ack(
            &state->transport->io, frame->request_id);
        if (status == JAPIC_OK) state->shutdown_requested = 1;
        return status;
    }
    if (frame->opcode == JAPIC_IPC_OP_BEGIN_SCOPE ||
        frame->opcode == JAPIC_IPC_OP_END_SCOPE ||
        frame->opcode == JAPIC_IPC_OP_CREATE_OBJECT ||
        frame->opcode == JAPIC_IPC_OP_CREATE_STRING)
        return handle_basic_vtable(state, frame);
    if (frame->opcode == JAPIC_IPC_OP_DEFINE_PROPERTIES)
        return handle_define_properties(state, frame);
    if (frame->opcode == JAPIC_IPC_OP_CALL)
        return handle_call(state, frame);
    if (frame->opcode == JAPIC_IPC_OP_SET_PERMISSIONS) {
        japic_status_t status = apply_permissions(state->env, &state->permissions, frame);
        return send_handle_result(&state->transport->io, frame, status, 0);
    }
    if (frame->opcode == JAPIC_IPC_OP_LOAD_PLUGIN) {
        japic_handle_t exports = JAPIC_INVALID_HANDLE;
        japic_status_t status = load_plugin(state->env, &state->plugins,
            &state->plugin_count, frame, &exports);
        return send_handle_result(&state->transport->io, frame, status, exports);
    }
    return JAPIC_ERR_UNSUPPORTED;
}

japic_status_t japic_ipc_worker_run(const char *endpoint,
                                    const japic_ipc_worker_hooks_t *hooks)
{
    japic_ipc_transport_t transport;
    japic_ipc_hello_request_t hello;
    japic_ipc_hello_response_t response;
    japic_ipc_frame_t frame;
    japic_status_t status;
    japic_env_t *env;
    size_t i;
    worker_state_t worker_state;

    if (endpoint == NULL || hooks == NULL || hooks->init == NULL ||
        hooks->shutdown == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    memset(&transport, 0, sizeof(transport));
    memset(&hello, 0, sizeof(hello));
    if (japic_ipc_connect(endpoint, &transport) != JAPIC_OK) return JAPIC_ERR_ENGINE;
    status = hooks->init(hooks->engine);
    if (status != JAPIC_OK) { japic_ipc_transport_close(&transport); return status; }
    if (hooks->get_env != NULL && hooks->get_env(hooks->engine) == NULL) {
        hooks->shutdown(hooks->engine); japic_ipc_transport_close(&transport);
        return JAPIC_ERR_ENGINE;
    }
    env = hooks->get_env == NULL ? NULL : hooks->get_env(hooks->engine);
    memset(&worker_state, 0, sizeof(worker_state));
    worker_state.env = env;
    worker_state.hooks = hooks;
    worker_state.transport = &transport;
    worker_state.next_request_id = 1000;
    japic_permissions_init(&worker_state.permissions);
    if (env != NULL) env->permissions = &worker_state.permissions;
    status = japic_ipc_rpc_read_hello_request(&transport.io, &hello);
    memset(&response, 0, sizeof(response));
    response.request_id = hello.request_id;
    response.abi_version = JAPIC_ABI_VERSION;
    response.vtable_size = (uint32_t)sizeof(japic_vtable_t);
    response.status = status == JAPIC_OK && hello.abi_version == JAPIC_ABI_VERSION
        ? JAPIC_OK : JAPIC_ERR_UNSUPPORTED;
    status = japic_ipc_rpc_send_hello_response(&transport.io, &response);
    if (status == JAPIC_OK) status = response.status;
    worker_state.shutdown_requested = 0;
    while (status == JAPIC_OK && !worker_state.shutdown_requested) {
        memset(&frame, 0, sizeof(frame));
        status = japic_ipc_read_frame(&transport.io, &frame);
        if (status != JAPIC_OK || (frame.flags & JAPIC_IPC_FLAG_REQUEST) == 0) {
            japic_ipc_frame_dispose(&frame); break;
        }
        status = dispatch_request(&worker_state, &frame);
        if (status == JAPIC_ERR_UNSUPPORTED)
            status = send_unsupported(&transport.io, &frame);
        japic_ipc_frame_dispose(&frame);
    }
    for (i = 0; i < 32; ++i) {
        if (worker_state.scopes[i] != NULL)
            (void)japic_end_scope(env, worker_state.scopes[i]);
    }
    for (i = worker_state.plugin_count; i > 0; --i) {
        if (worker_state.plugins[i - 1].handle.plugin != NULL)
            (void)japic_plugin_shutdown(worker_state.plugins[i - 1].handle.plugin, env);
        japic_plugin_unload(&worker_state.plugins[i - 1].handle);
    }
    free(worker_state.plugins);
    for (i = 0; i < worker_state.callback_count; ++i)
        free(worker_state.callbacks[i]);
    free(worker_state.callbacks);
    hooks->shutdown(hooks->engine);
    japic_ipc_transport_close(&transport);
    return worker_state.shutdown_requested && status == JAPIC_OK ? JAPIC_OK :
        (status == JAPIC_OK ? JAPIC_ERR_ENGINE : status);
}
