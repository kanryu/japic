#include "japic_jerryscript.h"
#include "jerryscript.h"

#include <stdlib.h>
#include <string.h>

typedef struct jerry_state_t jerry_state_t;
typedef struct jerry_binding_t {
    japic_native_callback_fn callback;
    void *user_data;
} jerry_binding_t;

struct jerry_state_t {
    jerry_value_t *slots;
    uint64_t *serials;
    size_t capacity;
    uint64_t serial;
    char *scratch;
    char *pending_error;
    japic_env_t *env;
};
struct japic_handle_scope_t { uint64_t start_serial; };
static jerry_state_t *active_state;

static void binding_free(void *pointer, jerry_object_native_info_t *info)
{ (void)info; free(pointer); }
static const jerry_object_native_info_t binding_info = {binding_free, 0, 0};
typedef struct { void *pointer; void (*finalizer)(void *); } jerry_external_t;
static void external_free(void *pointer, jerry_object_native_info_t *info)
{ jerry_external_t *external = (jerry_external_t *)pointer; (void)info; if (external) { if (external->finalizer) external->finalizer(external->pointer); free(external); } }
static const jerry_object_native_info_t external_info = {external_free, 0, 0};

static int get_slot(jerry_state_t *state, japic_handle_t handle, jerry_value_t *value)
{
    if (state == NULL || handle == JAPIC_INVALID_HANDLE || handle >= state->capacity || state->serials[handle] == 0) return 0;
    *value = state->slots[handle]; return 1;
}
static japic_status_t store_value(jerry_state_t *state, jerry_value_t value, japic_handle_t *result)
{
    size_t i;
    if (state == NULL || result == NULL) { jerry_value_free(value); return JAPIC_ERR_INVALID_ARGUMENT; }
    for (i = 1; i < state->capacity; ++i) if (state->serials[i] == 0) {
        state->slots[i] = value; state->serials[i] = ++state->serial; *result = (japic_handle_t)i; return JAPIC_OK;
    }
    {
        size_t old = state->capacity, next = old * 2u;
        jerry_value_t *slots = (jerry_value_t *)realloc(state->slots, next * sizeof(*slots));
        uint64_t *serials = (uint64_t *)realloc(state->serials, next * sizeof(*serials));
        if (slots == NULL || serials == NULL) { if (slots) state->slots = slots; if (serials) state->serials = serials; jerry_value_free(value); return JAPIC_ERR_OUT_OF_MEMORY; }
        state->slots = slots; state->serials = serials; memset(serials + old, 0, (next - old) * sizeof(*serials)); state->capacity = next;
        state->slots[old] = value; state->serials[old] = ++state->serial; *result = (japic_handle_t)old; return JAPIC_OK;
    }
}
static void release_handle(jerry_state_t *state, japic_handle_t handle)
{ jerry_value_t value; if (get_slot(state, handle, &value)) { jerry_value_free(value); state->serials[handle] = 0; } }
static void release_newer(jerry_state_t *state, uint64_t serial)
{ size_t i; for (i = 1; state != NULL && i < state->capacity; ++i) if (state->serials[i] > serial) release_handle(state, (japic_handle_t)i); }

static japic_status_t js_begin(japic_env_t *env, japic_handle_scope_t **scope)
{ japic_handle_scope_t *s; jerry_state_t *state = (jerry_state_t *)env->backend_data; if (!state || !scope) return JAPIC_ERR_INVALID_ARGUMENT; s = (japic_handle_scope_t *)calloc(1, sizeof(*s)); if (!s) return JAPIC_ERR_OUT_OF_MEMORY; s->start_serial = state->serial; *scope = s; return JAPIC_OK; }
static void js_end(japic_env_t *env, japic_handle_scope_t *scope)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; if (state && scope) release_newer(state, scope->start_serial); free(scope); }
static japic_status_t js_object(japic_env_t *env, japic_handle_t *result)
{ return store_value((jerry_state_t *)env->backend_data, jerry_object(), result); }
static japic_status_t js_string(japic_env_t *env, const uint8_t *data, size_t size, japic_handle_t *result)
{ if (data == NULL && size) return JAPIC_ERR_INVALID_ARGUMENT; return store_value((jerry_state_t *)env->backend_data, jerry_string((const jerry_char_t *)data, (jerry_size_t)size, JERRY_ENCODING_UTF8), result); }
static japic_status_t js_boolean(japic_env_t *env, int value, japic_handle_t *result)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT; return store_value(state, jerry_boolean(value != 0), result); }
static japic_status_t js_number(japic_env_t *env, double value, japic_handle_t *result)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT; return store_value(state, jerry_number(value), result); }
static japic_status_t js_integer(japic_env_t *env, int64_t value, japic_handle_t *result)
{ return js_number(env, (double)value, result); }
static japic_status_t js_bytes(japic_env_t *env, const uint8_t *data, size_t size, japic_handle_t *result)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t typed, buffer; jerry_size_t offset = 0, length = 0; if (!state || !result || (!data && size)) return JAPIC_ERR_INVALID_ARGUMENT; typed = jerry_typedarray(JERRY_TYPEDARRAY_UINT8, (jerry_length_t)size); if (jerry_value_is_exception(typed)) return JAPIC_ERR_ENGINE; buffer = jerry_typedarray_buffer(typed, &offset, &length); if (jerry_value_is_exception(buffer) || length != size || (size != 0u && !jerry_arraybuffer_write(buffer, offset, data, (jerry_size_t)size))) { jerry_value_free(buffer); jerry_value_free(typed); return JAPIC_ERR_ENGINE; } jerry_value_free(buffer); return store_value(state, typed, result); }
static japic_status_t js_promise(japic_env_t *env, japic_handle_t *promise, japic_handle_t *resolve, japic_handle_t *reject)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t object, value; if (!state || !promise || !resolve || !reject) return JAPIC_ERR_INVALID_ARGUMENT; object = jerry_eval((const jerry_char_t *)"(function(){var r,j;var p=new Promise(function(a,b){r=a;j=b;});return {p:p,r:r,j:j};})()", 88u, JERRY_PARSE_NO_OPTS); if (jerry_value_is_exception(object)) { jerry_value_free(object); return JAPIC_ERR_ENGINE; } value = jerry_object_get_sz(object, "p"); if (store_value(state, value, promise) != JAPIC_OK) { jerry_value_free(object); return JAPIC_ERR_OUT_OF_MEMORY; } value = jerry_object_get_sz(object, "r"); if (store_value(state, value, resolve) != JAPIC_OK) { jerry_value_free(object); return JAPIC_ERR_OUT_OF_MEMORY; } value = jerry_object_get_sz(object, "j"); if (store_value(state, value, reject) != JAPIC_OK) { jerry_value_free(object); return JAPIC_ERR_OUT_OF_MEMORY; } jerry_value_free(object); return JAPIC_OK; }
static japic_status_t js_settle(japic_env_t *env, japic_handle_t resolver, japic_handle_t value)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t fn, arg, ret; if (!state || !get_slot(state, resolver, &fn)) return JAPIC_ERR_INVALID_ARGUMENT; if (value == JAPIC_INVALID_HANDLE) arg = jerry_undefined(); else if (!get_slot(state, value, &arg)) return JAPIC_ERR_INVALID_ARGUMENT; else arg = jerry_value_copy(arg); ret = jerry_call(fn, jerry_undefined(), &arg, 1); jerry_value_free(arg); if (jerry_value_is_exception(ret)) { jerry_value_free(ret); return JAPIC_ERR_ENGINE; } jerry_value_free(ret); return JAPIC_OK; }
static japic_status_t js_resolve(japic_env_t *env, japic_handle_t resolver, japic_handle_t value) { return js_settle(env, resolver, value); }
static japic_status_t js_reject(japic_env_t *env, japic_handle_t resolver, japic_handle_t value) { return js_settle(env, resolver, value); }
static japic_status_t js_get(japic_env_t *env, japic_handle_t handle, japic_value_t *result)
{
    jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t value;
    if (!result || !get_slot(state, handle, &value)) return JAPIC_ERR_INVALID_ARGUMENT; memset(result, 0, sizeof(*result));
    if (jerry_typedarray_type(value) == JERRY_TYPEDARRAY_UINT8) {
        jerry_size_t offset = 0, byte_length = 0;
        jerry_value_t buffer = jerry_typedarray_buffer(value, &offset, &byte_length);
        if (jerry_value_is_exception(buffer)) return JAPIC_ERR_ENGINE;
        char *copy = (char *)realloc(state->scratch, byte_length == 0 ? 1u : byte_length);
        if (!copy) { jerry_value_free(buffer); return JAPIC_ERR_OUT_OF_MEMORY; }
        state->scratch = copy;
        if (byte_length != 0u && jerry_arraybuffer_read(buffer, offset, (uint8_t *)copy, byte_length) != byte_length) {
            jerry_value_free(buffer); return JAPIC_ERR_ENGINE;
        }
        jerry_value_free(buffer);
        result->type = JAPIC_VALUE_BYTES;
        result->as.string.data = (const uint8_t *)copy;
        result->as.string.size = byte_length;
        return JAPIC_OK;
    }
    switch (jerry_value_type(value)) {
    case JERRY_TYPE_UNDEFINED: result->type = JAPIC_VALUE_UNDEFINED; break;
    case JERRY_TYPE_NULL: result->type = JAPIC_VALUE_NULL; break;
    case JERRY_TYPE_BOOLEAN: result->type = JAPIC_VALUE_BOOLEAN; result->as.boolean = jerry_value_is_true(value); break;
    case JERRY_TYPE_NUMBER: { jerry_value_t n = jerry_value_to_number(value); result->type = JAPIC_VALUE_NUMBER; result->as.number = jerry_value_as_number(n); jerry_value_free(n); break; }
    case JERRY_TYPE_STRING: { jerry_size_t size = jerry_string_size(value, JERRY_ENCODING_UTF8); char *buf = (char *)realloc(state->scratch, size + 1u); if (!buf) return JAPIC_ERR_OUT_OF_MEMORY; state->scratch = buf; result->as.string.size = jerry_string_to_buffer(value, JERRY_ENCODING_UTF8, (jerry_char_t *)buf, size); buf[result->as.string.size] = 0; result->type = JAPIC_VALUE_STRING; result->as.string.data = (const uint8_t *)buf; break; }
    case JERRY_TYPE_FUNCTION: result->type = JAPIC_VALUE_FUNCTION; result->as.handle = handle; break;
    default: result->type = JAPIC_VALUE_OBJECT; result->as.handle = handle; break;
    } return JAPIC_OK;
}
static japic_status_t js_set(japic_env_t *env, japic_handle_t object, const char *name, size_t size, japic_handle_t value)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t obj, val, ret; char *key; if (!get_slot(state, object, &obj) || !get_slot(state, value, &val) || !name || !size) return JAPIC_ERR_INVALID_ARGUMENT; key = (char *)malloc(size + 1u); if (!key) return JAPIC_ERR_OUT_OF_MEMORY; memcpy(key, name, size); key[size] = 0; ret = jerry_object_set_sz(obj, key, val); free(key); if (jerry_value_is_exception(ret)) { jerry_value_free(ret); return JAPIC_ERR_ENGINE; } jerry_value_free(ret); return JAPIC_OK; }

static jerry_value_t native_handler(const jerry_call_info_t *call_info, const jerry_value_t args[], const jerry_length_t count)
{
    jerry_binding_t *binding = (jerry_binding_t *)jerry_object_get_native_ptr(call_info->function, &binding_info);
    japic_handle_t self = JAPIC_INVALID_HANDLE, result_handle = JAPIC_INVALID_HANDLE, *handles = NULL; uint64_t serial = active_state->serial; size_t i; jerry_value_t result, value;
    if (!binding || store_value(active_state, jerry_value_copy(call_info->this_value), &self) != JAPIC_OK) return jerry_throw_sz(JERRY_ERROR_COMMON, "invalid japic callback");
    if (count) { handles = (japic_handle_t *)calloc(count, sizeof(*handles)); if (!handles) { release_handle(active_state, self); return jerry_throw_sz(JERRY_ERROR_COMMON, "out of memory"); } for (i = 0; i < count; ++i) if (store_value(active_state, jerry_value_copy(args[i]), &handles[i]) != JAPIC_OK) { free(handles); release_newer(active_state, serial); return jerry_throw_sz(JERRY_ERROR_COMMON, "out of memory"); } }
    free(active_state->pending_error); active_state->pending_error = NULL;
    if (binding->callback(active_state->env, self, handles, count, &result_handle, binding->user_data) != JAPIC_OK) { const char *message = active_state->pending_error ? active_state->pending_error : "japic callback failed"; result = jerry_throw_sz(JERRY_ERROR_COMMON, message); free(active_state->pending_error); active_state->pending_error = NULL; free(handles); release_newer(active_state, serial); return result; }
    if (result_handle == JAPIC_INVALID_HANDLE) result = jerry_undefined(); else if (get_slot(active_state, result_handle, &value)) result = jerry_value_copy(value); else result = jerry_throw_sz(JERRY_ERROR_COMMON, "invalid callback result");
    free(handles); release_newer(active_state, serial); return result;
}
static japic_status_t js_define(japic_env_t *env, japic_handle_t object, const japic_property_def_t *defs, size_t count)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t obj, fn, name, ret; size_t i; if (!get_slot(state, object, &obj) || (!defs && count)) return JAPIC_ERR_INVALID_ARGUMENT; for (i = 0; i < count; ++i) { jerry_binding_t *binding = (jerry_binding_t *)malloc(sizeof(*binding)); if (!binding) return JAPIC_ERR_OUT_OF_MEMORY; binding->callback = defs[i].callback; binding->user_data = defs[i].user_data; fn = jerry_function_external(native_handler); jerry_object_set_native_ptr(fn, &binding_info, binding); name = jerry_string((const jerry_char_t *)defs[i].name, (jerry_size_t)defs[i].name_size, JERRY_ENCODING_UTF8); ret = jerry_object_set(obj, name, fn); jerry_value_free(name); jerry_value_free(fn); if (jerry_value_is_exception(ret)) { jerry_value_free(ret); return JAPIC_ERR_ENGINE; } jerry_value_free(ret); } return JAPIC_OK; }
static japic_status_t js_call(japic_env_t *env, japic_handle_t function, japic_handle_t self, const japic_handle_t *argv, size_t argc, japic_handle_t *result)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t fn, this_value, *args = NULL, ret; size_t i; if (!result || !get_slot(state, function, &fn) || !get_slot(state, self, &this_value)) return JAPIC_ERR_INVALID_ARGUMENT; if (argc) { args = (jerry_value_t *)calloc(argc, sizeof(*args)); if (!args) return JAPIC_ERR_OUT_OF_MEMORY; for (i = 0; i < argc; ++i) if (!get_slot(state, argv[i], &args[i])) { free(args); return JAPIC_ERR_INVALID_ARGUMENT; } } ret = jerry_call(fn, this_value, args, (jerry_size_t)argc); free(args); if (jerry_value_is_exception(ret)) { jerry_value_free(ret); return JAPIC_ERR_ENGINE; } return store_value(state, ret, result); }
static japic_status_t js_throw(japic_env_t *env, const uint8_t *message, size_t size)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; char *copy; if (!state || (message == NULL && size)) return JAPIC_ERR_INVALID_ARGUMENT; copy = (char *)malloc(size + 1u); if (!copy) return JAPIC_ERR_OUT_OF_MEMORY; memcpy(copy, message, size); copy[size] = 0; free(state->pending_error); state->pending_error = copy; return JAPIC_ERR_ENGINE; }
static japic_status_t js_attach_external(japic_env_t *env, japic_handle_t object, void *pointer, void (*finalizer)(void *))
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t value; jerry_external_t *external; if (!get_slot(state, object, &value) || !pointer) return JAPIC_ERR_INVALID_ARGUMENT; external = (jerry_external_t *)malloc(sizeof(*external)); if (!external) return JAPIC_ERR_OUT_OF_MEMORY; external->pointer = pointer; external->finalizer = finalizer; jerry_object_set_native_ptr(value, &external_info, external); return JAPIC_OK; }
static japic_status_t js_get_external(japic_env_t *env, japic_handle_t object, void **pointer)
{ jerry_state_t *state = (jerry_state_t *)env->backend_data; jerry_value_t value; jerry_external_t *external; if (!pointer || !get_slot(state, object, &value)) return JAPIC_ERR_INVALID_ARGUMENT; external = (jerry_external_t *)jerry_object_get_native_ptr(value, &external_info); if (!external) return JAPIC_ERR_INVALID_ARGUMENT; *pointer = external->pointer; return JAPIC_OK; }

static const japic_vtable_t jerry_vtable = {JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_vtable_t), js_begin, js_end, js_object, js_string, js_get, js_set, js_define, js_call, js_throw, js_attach_external, js_get_external, js_boolean, js_number, js_integer, js_bytes, js_promise, js_resolve, js_reject};

japic_status_t japic_jerryscript_init_with_permissions(japic_jerryscript_t *instance, const japic_permissions_t *permissions)
{ japic_status_t status; jerry_state_t *state; if (!instance) return JAPIC_ERR_INVALID_ARGUMENT; memset(instance, 0, sizeof(*instance)); jerry_init(JERRY_INIT_EMPTY); state = (jerry_state_t *)calloc(1, sizeof(*state)); if (!state) { jerry_cleanup(); return JAPIC_ERR_OUT_OF_MEMORY; } state->capacity = 64; state->slots = (jerry_value_t *)calloc(state->capacity, sizeof(*state->slots)); state->serials = (uint64_t *)calloc(state->capacity, sizeof(*state->serials)); if (!state->slots || !state->serials) { free(state->slots); free(state->serials); free(state); jerry_cleanup(); return JAPIC_ERR_OUT_OF_MEMORY; } instance->adapter_data = state; status = japic_direct_init_with_permissions(&instance->env, &jerry_vtable, permissions); if (status != JAPIC_OK) { free(state->slots); free(state->serials); free(state); jerry_cleanup(); memset(instance, 0, sizeof(*instance)); return status; } instance->env.backend_data = state; instance->env.permissions = permissions; state->env = &instance->env; active_state = state; return JAPIC_OK; }
japic_status_t japic_jerryscript_init(japic_jerryscript_t *instance) { return japic_jerryscript_init_with_permissions(instance, NULL); }
japic_status_t japic_jerryscript_publish_global(japic_jerryscript_t *instance, const char *name, japic_handle_t value)
{ jerry_state_t *state = (jerry_state_t *)instance->adapter_data; jerry_value_t global, js_value, ret; if (!state || !name || !get_slot(state, value, &js_value)) return JAPIC_ERR_INVALID_ARGUMENT; global = jerry_current_realm(); ret = jerry_object_set_sz(global, name, js_value); jerry_value_free(global); if (jerry_value_is_exception(ret)) { jerry_value_free(ret); return JAPIC_ERR_ENGINE; } jerry_value_free(ret); return JAPIC_OK; }
japic_status_t japic_jerryscript_eval_bool(japic_jerryscript_t *instance, const char *source, int *result)
{ jerry_value_t value; if (!instance || !instance->adapter_data || !source || !result) return JAPIC_ERR_INVALID_ARGUMENT; value = jerry_eval((const jerry_char_t *)source, strlen(source), JERRY_PARSE_NO_OPTS); if (jerry_value_is_exception(value)) { jerry_value_free(value); return JAPIC_ERR_ENGINE; } *result = jerry_value_is_true(value); jerry_value_free(value); return JAPIC_OK; }
japic_status_t japic_jerryscript_run_pending_jobs(japic_jerryscript_t *instance)
{ jerry_value_t result; if (!instance || !instance->adapter_data) return JAPIC_ERR_INVALID_ARGUMENT; do { result = jerry_run_jobs(); if (jerry_value_is_exception(result)) { jerry_value_free(result); return JAPIC_ERR_ENGINE; } } while (!jerry_value_is_undefined(result)); jerry_value_free(result); return JAPIC_OK; }
void japic_jerryscript_shutdown(japic_jerryscript_t *instance)
{ jerry_state_t *state; size_t i; if (!instance) return; state = (jerry_state_t *)instance->adapter_data; if (state) { for (i = 1; i < state->capacity; ++i) if (state->serials[i]) jerry_value_free(state->slots[i]); free(state->slots); free(state->serials); free(state->scratch); free(state->pending_error); free(state); } if (active_state == state) active_state = NULL; jerry_cleanup(); memset(instance, 0, sizeof(*instance)); }
