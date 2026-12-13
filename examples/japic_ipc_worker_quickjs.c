#include "japic_quickjs.h"
#include "japic_loader.h"
#include "japic_permissions.h"
#include "japic_ipc_rpc.h"
#include "japic_ipc_rpc_codec.h"
#include "japic_ipc_transport.h"
#include "quickjs.h"

#include <stdlib.h>
#include <string.h>

typedef struct quickjs_worker_t quickjs_worker_t;
typedef struct quickjs_callback_ref_t { quickjs_worker_t *worker; uint64_t callback_id; } quickjs_callback_ref_t;
struct quickjs_worker_t {
    japic_quickjs_t quickjs; japic_ipc_transport_t transport;
    japic_handle_scope_t *scopes[32]; quickjs_callback_ref_t **callbacks;
    size_t callback_count; japic_request_id_t next_request_id;
    japic_plugin_handle_t *plugins; size_t plugin_count;
    japic_permissions_t permissions;
};

static japic_status_t send_result(const japic_ipc_io_t *io, uint16_t opcode,
                                  japic_request_id_t id, japic_status_t status,
                                  japic_handle_t handle)
{
    uint8_t payload[12]; japic_ipc_rpc_writer_t writer;
    japic_ipc_rpc_writer_init(&writer, payload, sizeof(payload));
    if (japic_ipc_rpc_put_u32(&writer, (uint32_t)(int32_t)status) != JAPIC_OK ||
        japic_ipc_rpc_put_u64(&writer, handle) != JAPIC_OK) return JAPIC_ERR_PROTOCOL;
    return japic_ipc_write_frame(io, opcode, (uint16_t)(JAPIC_IPC_FLAG_RESPONSE |
        (status == JAPIC_OK ? 0 : JAPIC_IPC_FLAG_ERROR)), id, payload, writer.size);
}

static japic_status_t send_eval_result(const japic_ipc_io_t *io, japic_request_id_t id,
                                       japic_status_t status, const uint8_t *data, size_t size)
{
    uint8_t *payload; japic_ipc_rpc_writer_t writer; japic_status_t result;
    payload = (uint8_t *)malloc(8 + size); if (payload == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    japic_ipc_rpc_writer_init(&writer, payload, 8 + size);
    result = japic_ipc_rpc_put_u32(&writer, (uint32_t)(int32_t)status);
    if (result == JAPIC_OK) result = japic_ipc_rpc_put_bytes(&writer, data, size);
    if (result == JAPIC_OK) result = japic_ipc_write_frame(io, JAPIC_IPC_OP_EVAL,
        (uint16_t)(JAPIC_IPC_FLAG_RESPONSE | (status == JAPIC_OK ? 0 : JAPIC_IPC_FLAG_ERROR)),
        id, payload, writer.size);
    free(payload); return result;
}

static japic_status_t handle_request(quickjs_worker_t *, const japic_ipc_frame_t *);

static japic_status_t invoke_host_callback(japic_env_t *env, japic_handle_t this_value,
                                            const japic_handle_t *argv, size_t argc,
                                            japic_handle_t *result, void *user_data)
{
    quickjs_callback_ref_t *callback = (quickjs_callback_ref_t *)user_data;
    quickjs_worker_t *worker = callback->worker; size_t capacity, i;
    uint8_t *payload; japic_ipc_rpc_writer_t writer;
    japic_ipc_frame_t frame; japic_status_t status; japic_request_id_t id;
    (void)env;
    if (argc > (SIZE_MAX - 20) / 8) return JAPIC_ERR_INVALID_ARGUMENT;
    capacity = 20 + argc * 8;
    payload = (uint8_t *)malloc(capacity);
    if (payload == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    japic_ipc_rpc_writer_init(&writer, payload, capacity);
    status = japic_ipc_rpc_put_u64(&writer, callback->callback_id);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_u64(&writer, this_value);
    if (status == JAPIC_OK) status = japic_ipc_rpc_put_u32(&writer, (uint32_t)argc);
    for (i = 0; status == JAPIC_OK && i < argc; ++i) status = japic_ipc_rpc_put_u64(&writer, argv[i]);
    id = worker->next_request_id++;
    if (status == JAPIC_OK) status = japic_ipc_write_frame(&worker->transport.io,
        JAPIC_IPC_OP_INVOKE_CALLBACK, JAPIC_IPC_FLAG_REQUEST, id, payload, writer.size);
    free(payload); if (status != JAPIC_OK) return status;
    for (;;) {
        memset(&frame, 0, sizeof(frame)); status = japic_ipc_read_frame(&worker->transport.io, &frame);
        if (status != JAPIC_OK) return status;
        if ((frame.flags & JAPIC_IPC_FLAG_REQUEST) != 0) {
            status = handle_request(worker, &frame); japic_ipc_frame_dispose(&frame);
            if (status != JAPIC_OK) return status; continue;
        }
        if (frame.opcode != JAPIC_IPC_OP_INVOKE_CALLBACK || frame.request_id != id || frame.payload_size != 12) {
            japic_ipc_frame_dispose(&frame); return JAPIC_ERR_PROTOCOL;
        }
        { japic_ipc_rpc_reader_t reader; uint32_t raw_status; uint64_t value;
          japic_ipc_rpc_reader_init(&reader, frame.payload, frame.payload_size);
          status = japic_ipc_rpc_get_u32(&reader, &raw_status);
          if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &value);
          if (status == JAPIC_OK && raw_status != JAPIC_OK) status = (japic_status_t)(int32_t)raw_status;
          if (status == JAPIC_OK) *result = (japic_handle_t)value; }
        japic_ipc_frame_dispose(&frame); return status;
    }
}

static japic_status_t define_properties(quickjs_worker_t *worker, const japic_ipc_frame_t *frame)
{
    japic_ipc_rpc_reader_t reader; uint64_t object, callback_id; uint32_t count, i;
    japic_property_def_t *defs = NULL; quickjs_callback_ref_t **new_refs = NULL, **grown;
    japic_status_t status; const uint8_t *name; size_t name_size;
    japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
    status = japic_ipc_rpc_get_u64(&reader, &object);
    if (status == JAPIC_OK) status = japic_ipc_rpc_get_u32(&reader, &count);
    if (status != JAPIC_OK || count > 1024) return JAPIC_ERR_PROTOCOL;
    defs = (japic_property_def_t *)calloc(count, sizeof(*defs));
    new_refs = count ? (quickjs_callback_ref_t **)calloc(count, sizeof(*new_refs)) : NULL;
    if ((count != 0 && defs == NULL) || (count != 0 && new_refs == NULL)) { free(defs); free(new_refs); return JAPIC_ERR_OUT_OF_MEMORY; }
    for (i = 0; status == JAPIC_OK && i < count; ++i) {
        status = japic_ipc_rpc_get_bytes(&reader, &name, &name_size);
        if (status == JAPIC_OK) status = japic_ipc_rpc_get_u64(&reader, &callback_id);
        if (status == JAPIC_OK) {
            char *copy = (char *)malloc(name_size + 1);
            if (copy == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
            else { memcpy(copy, name, name_size); copy[name_size] = '\0';
                new_refs[i] = (quickjs_callback_ref_t *)calloc(1, sizeof(*new_refs[i]));
                if (new_refs[i] == NULL) { free(copy); status = JAPIC_ERR_OUT_OF_MEMORY; }
                else { new_refs[i]->worker=worker; new_refs[i]->callback_id=callback_id;
                    defs[i].name=copy; defs[i].name_size=name_size; defs[i].callback=invoke_host_callback; defs[i].user_data=new_refs[i]; }
            }
        }
    }
    if (status == JAPIC_OK && reader.offset != frame->payload_size) status = JAPIC_ERR_PROTOCOL;
    if (status == JAPIC_OK) {
        grown = (quickjs_callback_ref_t **)realloc(worker->callbacks,
            (worker->callback_count + count) * sizeof(*grown));
        if (grown == NULL && count != 0) status = JAPIC_ERR_OUT_OF_MEMORY;
        else { worker->callbacks = grown; status = japic_define_properties(&worker->quickjs.env, (japic_handle_t)object, defs, count); }
    }
    if (status == JAPIC_OK) { for (i=0;i<count;++i) worker->callbacks[worker->callback_count+i]=new_refs[i]; worker->callback_count += count; }
    else for (i=0;i<count;++i) free(new_refs[i]);
    for (i=0;i<count;++i) free((void *)defs[i].name); free(new_refs); free(defs);
    return send_result(&worker->transport.io, frame->opcode, frame->request_id, status, 0);
}

static japic_status_t load_plugin(quickjs_worker_t *worker,
                                  const japic_ipc_frame_t *frame)
{
    japic_ipc_rpc_reader_t reader;
    const uint8_t *path_bytes;
    size_t path_size;
    char *path = NULL;
    japic_plugin_handle_t loaded;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    japic_plugin_handle_t *grown;
    japic_status_t status;

    memset(&loaded, 0, sizeof(loaded));
    japic_ipc_rpc_reader_init(&reader, frame->payload, frame->payload_size);
    status = japic_ipc_rpc_get_bytes(&reader, &path_bytes, &path_size);
    if (status == JAPIC_OK && memchr(path_bytes, '\0', path_size) != NULL) {
        status = JAPIC_ERR_INVALID_ARGUMENT;
    }
    if (status == JAPIC_OK && reader.offset != reader.size) {
        status = JAPIC_ERR_PROTOCOL;
    }
    if (status == JAPIC_OK) {
        path = (char *)malloc(path_size + 1u);
        if (path == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
        else {
            memcpy(path, path_bytes, path_size);
            path[path_size] = '\0';
        }
    }
    if (status == JAPIC_OK) status = japic_plugin_load(path, &loaded);
    if (status == JAPIC_OK) {
        status = loaded.plugin->initialize(&worker->quickjs.env, &exports);
        if (status != JAPIC_OK) japic_plugin_unload(&loaded);
    }
    if (status == JAPIC_OK) {
        if (worker->plugin_count == SIZE_MAX / sizeof(*grown)) {
            japic_plugin_shutdown(loaded.plugin, &worker->quickjs.env);
            japic_plugin_unload(&loaded);
            status = JAPIC_ERR_OUT_OF_MEMORY;
        } else {
            grown = (japic_plugin_handle_t *)realloc(worker->plugins,
                (worker->plugin_count + 1u) * sizeof(*grown));
            if (grown == NULL) {
                japic_plugin_shutdown(loaded.plugin, &worker->quickjs.env);
                japic_plugin_unload(&loaded);
                status = JAPIC_ERR_OUT_OF_MEMORY;
            } else {
                worker->plugins = grown;
                worker->plugins[worker->plugin_count++] = loaded;
            }
        }
    }
    free(path);
    return send_result(&worker->transport.io, frame->opcode,
                       frame->request_id, status, exports);
}

static japic_status_t set_permissions(quickjs_worker_t *worker,
                                      const japic_ipc_frame_t *frame)
{
    japic_ipc_rpc_reader_t reader;
    japic_permissions_t parsed;
    uint32_t fs_count, net_count, i;
    const uint8_t *data;
    size_t size;
    char text[JAPIC_PERMISSION_TEXT_SIZE];
    japic_status_t status;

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
        if (status == JAPIC_OK) { memcpy(text, data, size); text[size] = '\0';
            if (!japic_permissions_allow_fs(&parsed, text)) status = JAPIC_ERR_INVALID_ARGUMENT; }
    }
    for (i = 0; status == JAPIC_OK && i < net_count; ++i) {
        status = japic_ipc_rpc_get_bytes(&reader, &data, &size);
        if (status == JAPIC_OK && (size >= sizeof(text) || memchr(data, 0, size) != NULL))
            status = JAPIC_ERR_INVALID_ARGUMENT;
        if (status == JAPIC_OK) { memcpy(text, data, size); text[size] = '\0';
            if (!japic_permissions_allow_net(&parsed, text)) status = JAPIC_ERR_INVALID_ARGUMENT; }
    }
    if (status == JAPIC_OK && reader.offset != reader.size) status = JAPIC_ERR_PROTOCOL;
    if (status == JAPIC_OK) {
        worker->permissions = parsed;
        worker->quickjs.env.permissions = &worker->permissions;
    }
    return send_result(&worker->transport.io, frame->opcode, frame->request_id, status, 0);
}

static japic_status_t handle_request(quickjs_worker_t *worker, const japic_ipc_frame_t *frame)
{
    japic_status_t status; japic_handle_t handle=JAPIC_INVALID_HANDLE;
    if (frame->opcode==JAPIC_IPC_OP_PING) return japic_ipc_rpc_send_pong(&worker->transport.io,frame->request_id);
    if (frame->opcode==JAPIC_IPC_OP_SHUTDOWN) return japic_ipc_rpc_send_shutdown_ack(&worker->transport.io,frame->request_id);
    if (frame->opcode==JAPIC_IPC_OP_LOAD_PLUGIN) return load_plugin(worker, frame);
    if (frame->opcode==JAPIC_IPC_OP_SET_PERMISSIONS) return set_permissions(worker, frame);
    if (frame->opcode==JAPIC_IPC_OP_DEFINE_PROPERTIES) return define_properties(worker,frame);
    if (frame->opcode==JAPIC_IPC_OP_EVAL) {
        japic_ipc_rpc_reader_t r; uint64_t target; const uint8_t *script; uint8_t *source = NULL; size_t script_size;
        JSValue value = JS_UNDEFINED; const char *text = NULL; size_t text_size = 0;
        japic_ipc_rpc_reader_init(&r, frame->payload, frame->payload_size);
        status = japic_ipc_rpc_get_u64(&r, &target);
        if (status == JAPIC_OK) status = japic_ipc_rpc_get_bytes(&r, &script, &script_size);
        if (status == JAPIC_OK && r.offset != frame->payload_size) status = JAPIC_ERR_PROTOCOL;
        if (status == JAPIC_OK) {
            source = (uint8_t *)malloc(script_size + 1);
            if (source == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
            else { memcpy(source, script, script_size); source[script_size] = 0; }
        }
        if (status == JAPIC_OK && target != JAPIC_INVALID_HANDLE)
            status = japic_quickjs_publish_global(&worker->quickjs, "__japic_eval_target", (japic_handle_t)target);
        if (status == JAPIC_OK) {
            value = JS_Eval((JSContext *)worker->quickjs.context, (const char *)source, script_size,
                            "<japic-ipc>", JS_EVAL_TYPE_GLOBAL);
            if (JS_IsException(value)) status = JAPIC_ERR_ENGINE;
            else { text = JS_ToCStringLen((JSContext *)worker->quickjs.context, &text_size, value); if (text == NULL) status = JAPIC_ERR_ENGINE; }
            if (status == JAPIC_OK) status = send_eval_result(&worker->transport.io, frame->request_id, JAPIC_OK, (const uint8_t *)text, text_size);
            else status = send_eval_result(&worker->transport.io, frame->request_id, status, NULL, 0);
            if (text != NULL) JS_FreeCString((JSContext *)worker->quickjs.context, text);
            JS_FreeValue((JSContext *)worker->quickjs.context, value);
        } else status = send_eval_result(&worker->transport.io, frame->request_id, status, NULL, 0);
        free(source);
        return status;
    }
    if (frame->opcode==JAPIC_IPC_OP_BEGIN_SCOPE) {
        size_t i; japic_handle_scope_t *scope=NULL; if(frame->payload_size!=0)status=JAPIC_ERR_PROTOCOL; else status=japic_begin_scope(&worker->quickjs.env,&scope);
        if(status==JAPIC_OK)for(i=0;i<32;++i)if(worker->scopes[i]==NULL){worker->scopes[i]=scope;return send_result(&worker->transport.io,frame->opcode,frame->request_id,JAPIC_OK,(japic_handle_t)(i+1));}
        if(status==JAPIC_OK){japic_end_scope(&worker->quickjs.env,scope);status=JAPIC_ERR_OUT_OF_MEMORY;} return send_result(&worker->transport.io,frame->opcode,frame->request_id,status,0);
    }
    if (frame->opcode==JAPIC_IPC_OP_END_SCOPE) { uint64_t id; japic_ipc_rpc_reader_t r; japic_ipc_rpc_reader_init(&r,frame->payload,frame->payload_size); status=japic_ipc_rpc_get_u64(&r,&id); if(status==JAPIC_OK&&(id==0||id>32||r.offset!=frame->payload_size||worker->scopes[id-1]==NULL))status=JAPIC_ERR_PROTOCOL; if(status==JAPIC_OK){japic_end_scope(&worker->quickjs.env,worker->scopes[id-1]);worker->scopes[id-1]=NULL;} return send_result(&worker->transport.io,frame->opcode,frame->request_id,status,0); }
    if (frame->opcode==JAPIC_IPC_OP_CREATE_OBJECT) { status=frame->payload_size==0?japic_create_object(&worker->quickjs.env,&handle):JAPIC_ERR_PROTOCOL; return send_result(&worker->transport.io,frame->opcode,frame->request_id,status,handle); }
    if (frame->opcode==JAPIC_IPC_OP_CREATE_STRING) { japic_ipc_rpc_reader_t r;const uint8_t*d;size_t n;japic_ipc_rpc_reader_init(&r,frame->payload,frame->payload_size);status=japic_ipc_rpc_get_bytes(&r,&d,&n);if(status==JAPIC_OK&&r.offset!=frame->payload_size)status=JAPIC_ERR_PROTOCOL;if(status==JAPIC_OK)status=japic_create_string(&worker->quickjs.env,d,n,&handle);return send_result(&worker->transport.io,frame->opcode,frame->request_id,status,handle); }
    if (frame->opcode==JAPIC_IPC_OP_CALL) { japic_ipc_rpc_reader_t r;uint64_t function,this_value,arg;uint32_t argc;size_t i;japic_handle_t*argv=NULL;japic_ipc_rpc_reader_init(&r,frame->payload,frame->payload_size);status=japic_ipc_rpc_get_u64(&r,&function);if(status==JAPIC_OK)status=japic_ipc_rpc_get_u64(&r,&this_value);if(status==JAPIC_OK)status=japic_ipc_rpc_get_u32(&r,&argc);if(status==JAPIC_OK&&argc>(r.size-r.offset)/8)status=JAPIC_ERR_PROTOCOL;if(status==JAPIC_OK&&argc)argv=(japic_handle_t*)calloc(argc,sizeof(*argv));if(status==JAPIC_OK&&argc&&argv==NULL)status=JAPIC_ERR_OUT_OF_MEMORY;for(i=0;status==JAPIC_OK&&i<argc;++i){status=japic_ipc_rpc_get_u64(&r,&arg);argv[i]=(japic_handle_t)arg;}if(status==JAPIC_OK&&r.offset!=frame->payload_size)status=JAPIC_ERR_PROTOCOL;if(status==JAPIC_OK)status=japic_call(&worker->quickjs.env,(japic_handle_t)function,(japic_handle_t)this_value,argv,argc,&handle);free(argv);return send_result(&worker->transport.io,frame->opcode,frame->request_id,status,handle); }
    return send_result(&worker->transport.io,frame->opcode,frame->request_id,JAPIC_ERR_UNSUPPORTED,0);
}

static int worker_loop(const char *endpoint)
{
    quickjs_worker_t worker; japic_ipc_hello_request_t hello; japic_ipc_hello_response_t response; japic_ipc_frame_t frame; japic_status_t status; int shutdown_requested=0; size_t i;
    memset(&worker,0,sizeof(worker));worker.next_request_id=1000;japic_permissions_init(&worker.permissions);if(japic_ipc_connect(endpoint,&worker.transport)!=JAPIC_OK)return 2;if(japic_quickjs_init(&worker.quickjs)!=JAPIC_OK)return 3;
    status=japic_ipc_rpc_read_hello_request(&worker.transport.io,&hello);memset(&response,0,sizeof(response));response.request_id=hello.request_id;response.abi_version=JAPIC_ABI_VERSION;response.vtable_size=(uint32_t)sizeof(japic_vtable_t);response.status=status==JAPIC_OK&&hello.abi_version==JAPIC_ABI_VERSION?JAPIC_OK:JAPIC_ERR_UNSUPPORTED;if(japic_ipc_rpc_send_hello_response(&worker.transport.io,&response)!=JAPIC_OK||response.status!=JAPIC_OK)return 4;
    for(;;){memset(&frame,0,sizeof(frame));status=japic_ipc_read_frame(&worker.transport.io,&frame);if(status!=JAPIC_OK||(frame.flags&JAPIC_IPC_FLAG_REQUEST)==0){japic_ipc_frame_dispose(&frame);break;}if(frame.opcode==JAPIC_IPC_OP_SHUTDOWN)shutdown_requested=1;status=handle_request(&worker,&frame);japic_ipc_frame_dispose(&frame);if(shutdown_requested||status!=JAPIC_OK)break;}
    for(i=0;i<32;++i)if(worker.scopes[i]!=NULL)japic_end_scope(&worker.quickjs.env,worker.scopes[i]);
    for(i=0;i<worker.plugin_count;++i){size_t index=worker.plugin_count-1-i;if(worker.plugins[index].plugin!=NULL)japic_plugin_shutdown(worker.plugins[index].plugin,&worker.quickjs.env);japic_plugin_unload(&worker.plugins[index]);}
    free(worker.plugins);for(i=0;i<worker.callback_count;++i)free(worker.callbacks[i]);free(worker.callbacks);japic_quickjs_shutdown(&worker.quickjs);japic_ipc_transport_close(&worker.transport);return shutdown_requested&&status==JAPIC_OK?0:5;
}
int main(int argc,char**argv){return argc==3&&strcmp(argv[1],"--endpoint")==0?worker_loop(argv[2]):1;}
