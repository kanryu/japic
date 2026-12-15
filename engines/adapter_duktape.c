#include "japic_duktape.h"
#include "duktape.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct duktape_slot_t { uint64_t serial; } duktape_slot_t;
typedef struct duktape_external_t duktape_external_t;
typedef struct duktape_state_t duktape_state_t;
struct duktape_state_t {
    duk_context *context;
    duktape_slot_t *slots;
    duktape_external_t **externals;
    size_t capacity;
    uint64_t serial;
    char *scratch;
    char *pending_error;
    japic_env_t *env;
};
struct japic_handle_scope_t { uint64_t start_serial; };
typedef struct duktape_binding_t { japic_native_callback_fn callback; void *user_data; } duktape_binding_t;
struct duktape_external_t {
    void *pointer;
    void (*finalizer)(void *);
};

static duktape_state_t *active_state;
static const char binding_key[] = "\xffjapic_binding";
static const char external_key[] = "__japic_external";

static int get_slot(duktape_state_t *state, japic_handle_t handle)
{ return state != NULL && handle != JAPIC_INVALID_HANDLE && handle < state->capacity && state->slots[handle].serial != 0; }

static void delete_slot(duktape_state_t *state, japic_handle_t handle)
{
    char key[32];
    if (!get_slot(state, handle)) return;
    snprintf(key, sizeof(key), "%llu", (unsigned long long)handle);
    duk_push_global_stash(state->context);
    duk_del_prop_string(state->context, -1, key);
    duk_pop(state->context);
    state->slots[handle].serial = 0;
}

static void release_newer(duktape_state_t *state, uint64_t serial)
{ size_t i; for (i = 1; state != NULL && i < state->capacity; ++i) if (state->slots[i].serial > serial) delete_slot(state, (japic_handle_t)i); }

static japic_status_t store_top(duktape_state_t *state, japic_handle_t *result)
{
    size_t i;
    char key[32];
    if (state == NULL || result == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    for (i = 1; i < state->capacity && state->slots[i].serial != 0; ++i) {}
    if (i == state->capacity) {
        size_t next = state->capacity == 0 ? 64u : state->capacity * 2u;
        duktape_slot_t *slots = (duktape_slot_t *)realloc(state->slots, next * sizeof(*slots));
        duktape_external_t **externals = (duktape_external_t **)realloc(
            state->externals, next * sizeof(*externals));
        if (slots == NULL || externals == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
        memset(slots + state->capacity, 0, (next - state->capacity) * sizeof(*slots));
        memset(externals + state->capacity, 0, (next - state->capacity) * sizeof(*externals));
        state->slots = slots; state->externals = externals; state->capacity = next;
    }
    snprintf(key, sizeof(key), "%llu", (unsigned long long)i);
    duk_push_global_stash(state->context);
    duk_dup(state->context, -2);
    duk_put_prop_string(state->context, -2, key);
    duk_pop(state->context);
    state->slots[i].serial = ++state->serial;
    *result = (japic_handle_t)i;
    return JAPIC_OK;
}

static int push_handle(duktape_state_t *state, japic_handle_t handle)
{
    char key[32];
    if (!get_slot(state, handle)) return 0;
    snprintf(key, sizeof(key), "%llu", (unsigned long long)handle);
    duk_push_global_stash(state->context);
    duk_get_prop_string(state->context, -1, key);
    duk_remove(state->context, -2);
    return 1;
}

static japic_status_t dt_begin(japic_env_t *env, japic_handle_scope_t **scope)
{ struct japic_handle_scope_t *s; duktape_state_t *state = (duktape_state_t *)env->backend_data; if (!state || !scope) return JAPIC_ERR_INVALID_ARGUMENT; s = (struct japic_handle_scope_t *)malloc(sizeof(*s)); if (!s) return JAPIC_ERR_OUT_OF_MEMORY; s->start_serial = state->serial; *scope = s; return JAPIC_OK; }
static void dt_end(japic_env_t *env, japic_handle_scope_t *scope)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; if (state && scope) release_newer(state, scope->start_serial); free(scope); }
static japic_status_t dt_object(japic_env_t *env, japic_handle_t *result)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; duk_push_object(state->context); if (store_top(state, result) != JAPIC_OK) { duk_pop(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } duk_pop(state->context); return JAPIC_OK; }
static japic_status_t dt_string(japic_env_t *env, const uint8_t *data, size_t size, japic_handle_t *result)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; if (!data && size) return JAPIC_ERR_INVALID_ARGUMENT; duk_push_lstring(state->context, (const char *)data, size); if (store_top(state, result) != JAPIC_OK) { duk_pop(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } duk_pop(state->context); return JAPIC_OK; }
static japic_status_t dt_boolean(japic_env_t *env, int value, japic_handle_t *result)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT; duk_push_boolean(state->context, value != 0); if (store_top(state, result) != JAPIC_OK) { duk_pop(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } duk_pop(state->context); return JAPIC_OK; }
static japic_status_t dt_number(japic_env_t *env, double value, japic_handle_t *result)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT; duk_push_number(state->context, value); if (store_top(state, result) != JAPIC_OK) { duk_pop(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } duk_pop(state->context); return JAPIC_OK; }
static japic_status_t dt_integer(japic_env_t *env, int64_t value, japic_handle_t *result)
{ return dt_number(env, (double)value, result); }
static japic_status_t dt_bytes(japic_env_t *env, const uint8_t *data, size_t size, japic_handle_t *result)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; void *buffer; if (!state || !result || (!data && size)) return JAPIC_ERR_INVALID_ARGUMENT; buffer = duk_push_fixed_buffer(state->context, (duk_size_t)size); if (size) memcpy(buffer, data, size); duk_push_buffer_object(state->context, -1, 0, (duk_size_t)size, DUK_BUFOBJ_UINT8ARRAY); if (store_top(state, result) != JAPIC_OK) { duk_pop_2(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } duk_pop_3(state->context); return JAPIC_OK; }
static japic_status_t dt_promise(japic_env_t *env, japic_handle_t *promise, japic_handle_t *resolve, japic_handle_t *reject)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; duk_context *ctx; if (!state || !promise || !resolve || !reject) return JAPIC_ERR_INVALID_ARGUMENT; ctx = state->context; if (duk_peval_string(ctx, "(function(){var s=0,v,ok=[],bad=[];function settle(n,x){if(s)return;s=n;v=x;(n===1?ok:bad).forEach(function(f){f(v);});}var p={then:function(a,b){var f=s===2?b:a;if(typeof f!=='function')return p;if(s)f(v);else(s===1?ok:bad).push(f);return p;}};return {p:p,r:function(x){settle(1,x);},j:function(x){settle(2,x);}};})()") != 0) { duk_pop(ctx); return JAPIC_ERR_ENGINE; } duk_get_prop_string(ctx, -1, "p"); if (store_top(state, promise) != JAPIC_OK) { duk_set_top(ctx, 0); return JAPIC_ERR_OUT_OF_MEMORY; } duk_pop(ctx); duk_get_prop_string(ctx, -1, "r"); if (store_top(state, resolve) != JAPIC_OK) { duk_set_top(ctx, 0); return JAPIC_ERR_OUT_OF_MEMORY; } duk_pop(ctx); duk_get_prop_string(ctx, -1, "j"); if (store_top(state, reject) != JAPIC_OK) { duk_set_top(ctx, 0); return JAPIC_ERR_OUT_OF_MEMORY; } duk_pop_2(ctx); return JAPIC_OK; }
static japic_status_t dt_settle(japic_env_t *env, japic_handle_t resolver, japic_handle_t value)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; if (!state || !push_handle(state, resolver)) return JAPIC_ERR_INVALID_ARGUMENT; if (value == JAPIC_INVALID_HANDLE) duk_push_undefined(state->context); else if (!push_handle(state, value)) { duk_pop(state->context); return JAPIC_ERR_INVALID_ARGUMENT; } if (duk_pcall(state->context, 1) != 0) { duk_pop(state->context); return JAPIC_ERR_ENGINE; } duk_pop(state->context); return JAPIC_OK; }
static japic_status_t dt_resolve(japic_env_t *env, japic_handle_t resolver, japic_handle_t value) { return dt_settle(env, resolver, value); }
static japic_status_t dt_reject(japic_env_t *env, japic_handle_t resolver, japic_handle_t value) { return dt_settle(env, resolver, value); }
static japic_status_t dt_get(japic_env_t *env, japic_handle_t handle, japic_value_t *result)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; duk_size_t size; const char *data; if (!result || !push_handle(state, handle)) return JAPIC_ERR_INVALID_ARGUMENT; memset(result, 0, sizeof(*result)); if (duk_is_undefined(state->context, -1)) result->type = JAPIC_VALUE_UNDEFINED; else if (duk_is_null(state->context, -1)) result->type = JAPIC_VALUE_NULL; else if (duk_is_boolean(state->context, -1)) { result->type = JAPIC_VALUE_BOOLEAN; result->as.boolean = duk_get_boolean(state->context, -1); } else if (duk_is_number(state->context, -1)) { result->type = JAPIC_VALUE_NUMBER; result->as.number = duk_get_number(state->context, -1); } else if (duk_is_string(state->context, -1)) { data = duk_get_lstring(state->context, -1, &size); state->scratch = (char *)realloc(state->scratch, size + 1u); if (!state->scratch) { duk_pop(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } memcpy(state->scratch, data, size); state->scratch[size] = 0; result->type = JAPIC_VALUE_STRING; result->as.string.data = (const uint8_t *)state->scratch; result->as.string.size = size; } else if (duk_is_object(state->context, -1) && duk_get_prop_string(state->context, -1, "byteLength") && duk_is_number(state->context, -1)) { duk_uarridx_t i; size = (duk_size_t)duk_get_uint(state->context, -1); duk_pop(state->context); state->scratch = (char *)realloc(state->scratch, size == 0 ? 1u : size); if (!state->scratch) { duk_pop(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } for (i = 0; i < size; ++i) { duk_get_prop_index(state->context, -1, i); if (!duk_is_number(state->context, -1)) { duk_pop_2(state->context); return JAPIC_ERR_ENGINE; } state->scratch[i] = (char)duk_get_uint(state->context, -1); duk_pop(state->context); } result->type = JAPIC_VALUE_BYTES; result->as.string.data = (const uint8_t *)state->scratch; result->as.string.size = size; } else { if (duk_is_object(state->context, -1)) duk_pop(state->context); result->type = duk_is_function(state->context, -1) ? JAPIC_VALUE_FUNCTION : JAPIC_VALUE_OBJECT; result->as.handle = handle; } duk_pop(state->context); return JAPIC_OK; }
static japic_status_t dt_set(japic_env_t *env, japic_handle_t object, const char *name, size_t size, japic_handle_t value)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; char *key; if (!push_handle(state, object) || !push_handle(state, value) || !name) return JAPIC_ERR_INVALID_ARGUMENT; key = (char *)malloc(size + 1u); if (!key) { duk_pop_2(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } memcpy(key, name, size); key[size] = 0; duk_put_prop_lstring(state->context, -2, key, size); free(key); duk_pop(state->context); return JAPIC_OK; }

static duk_ret_t native_handler(duk_context *ctx)
{
    duktape_state_t *state = active_state; duktape_binding_t *binding; japic_handle_t self = 0, result_handle = 0, *argv = NULL; size_t argc, i; uint64_t serial; japic_status_t status;
    duk_push_current_function(ctx); duk_get_prop_string(ctx, -1, binding_key); binding = (duktape_binding_t *)duk_get_pointer(ctx, -1); duk_pop_2(ctx);
    if (!state || !binding) return duk_error(ctx, DUK_ERR_ERROR, "invalid japic callback");
    serial = state->serial; duk_push_this(ctx); if (store_top(state, &self) != JAPIC_OK) return duk_error(ctx, DUK_ERR_ERROR, "out of memory"); duk_pop(ctx);
    argc = (size_t)duk_get_top(ctx); if (argc) { argv = (japic_handle_t *)calloc(argc, sizeof(*argv)); if (!argv) { release_newer(state, serial); return duk_error(ctx, DUK_ERR_ERROR, "out of memory"); } for (i = 0; i < argc; ++i) { duk_dup(ctx, (duk_idx_t)i); if (store_top(state, &argv[i]) != JAPIC_OK) { free(argv); release_newer(state, serial); return duk_error(ctx, DUK_ERR_ERROR, "out of memory"); } duk_pop(ctx); } }
    free(state->pending_error); state->pending_error = NULL;
    status = binding->callback(state->env, self, argv, argc, &result_handle, binding->user_data);
    free(argv);
    if (status != JAPIC_OK) { const char *message = state->pending_error ? state->pending_error : "japic callback failed"; release_newer(state, serial); duk_error(ctx, DUK_ERR_ERROR, "%s", message); }
    if (result_handle == JAPIC_INVALID_HANDLE || !push_handle(state, result_handle)) duk_push_undefined(ctx);
    release_newer(state, serial);
    return 1;
}

static japic_status_t dt_define(japic_env_t *env, japic_handle_t object, const japic_property_def_t *defs, size_t count)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; size_t i; if (!push_handle(state, object) || (!defs && count)) return JAPIC_ERR_INVALID_ARGUMENT; for (i = 0; i < count; ++i) { duktape_binding_t *binding = (duktape_binding_t *)malloc(sizeof(*binding)); if (!binding) { duk_pop(state->context); return JAPIC_ERR_OUT_OF_MEMORY; } binding->callback = defs[i].callback; binding->user_data = defs[i].user_data; duk_push_c_function(state->context, native_handler, DUK_VARARGS); duk_push_pointer(state->context, binding); duk_put_prop_string(state->context, -2, binding_key); duk_put_prop_lstring(state->context, -2, defs[i].name, defs[i].name_size); } duk_pop(state->context); return JAPIC_OK; }
static japic_status_t dt_call(japic_env_t *env, japic_handle_t function, japic_handle_t self, const japic_handle_t *argv, size_t argc, japic_handle_t *result)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; duk_idx_t top = duk_get_top(state->context); size_t i; if (!result || !push_handle(state, function) || !push_handle(state, self)) { duk_set_top(state->context, top); return JAPIC_ERR_INVALID_ARGUMENT; } for (i = 0; i < argc; ++i) if (!push_handle(state, argv[i])) { duk_set_top(state->context, top); return JAPIC_ERR_INVALID_ARGUMENT; } if (duk_pcall_method(state->context, (duk_idx_t)argc) != 0) { duk_set_top(state->context, top); return JAPIC_ERR_ENGINE; } if (store_top(state, result) != JAPIC_OK) { duk_set_top(state->context, top); return JAPIC_ERR_OUT_OF_MEMORY; } duk_set_top(state->context, top); return JAPIC_OK; }
static japic_status_t dt_throw(japic_env_t *env, const uint8_t *message, size_t size)
{ duktape_state_t *state = (duktape_state_t *)env->backend_data; char *copy; if (!state || (!message && size)) return JAPIC_ERR_INVALID_ARGUMENT; copy = (char *)malloc(size + 1u); if (!copy) return JAPIC_ERR_OUT_OF_MEMORY; memcpy(copy, message, size); copy[size] = 0; free(state->pending_error); state->pending_error = copy; return JAPIC_ERR_ENGINE; }

static duk_ret_t external_finalizer(duk_context *ctx)
{ duktape_external_t *external; duk_get_prop_lstring(ctx, 0, external_key, sizeof(external_key) - 1u); external = (duktape_external_t *)duk_get_pointer(ctx, -1); duk_pop(ctx); if (external) { if (external->finalizer) external->finalizer(external->pointer); free(external); } return 0; }

static japic_status_t dt_attach(japic_env_t *env, japic_handle_t object, void *pointer, void (*finalizer)(void *))
{
    duktape_state_t *state = (duktape_state_t *)env->backend_data;
    duktape_external_t *external;
    if (!pointer || !push_handle(state, object)) return JAPIC_ERR_INVALID_ARGUMENT;
    external = (duktape_external_t *)malloc(sizeof(*external));
    if (!external) { duk_pop(state->context); return JAPIC_ERR_OUT_OF_MEMORY; }
    external->pointer = pointer; external->finalizer = finalizer;
    state->externals[object] = external;
    duk_push_pointer(state->context, external);
    duk_put_prop_lstring(state->context, -2, external_key,
                         sizeof(external_key) - 1u);
    duk_pop(state->context);
    return JAPIC_OK;
}
static japic_status_t dt_external(japic_env_t *env, japic_handle_t object, void **pointer)
{
    duktape_state_t *state = (duktape_state_t *)env->backend_data;
    if (!pointer || !get_slot(state, object) || state->externals[object] == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    *pointer = state->externals[object]->pointer;
    return *pointer ? JAPIC_OK : JAPIC_ERR_INVALID_ARGUMENT;
}

static const japic_vtable_t duktape_vtable = {JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_vtable_t), dt_begin, dt_end, dt_object, dt_string, dt_get, dt_set, dt_define, dt_call, dt_throw, dt_attach, dt_external, dt_boolean, dt_number, dt_integer, dt_bytes, dt_promise, dt_resolve, dt_reject};

japic_status_t japic_duktape_init_with_permissions(japic_duktape_t *instance, const japic_permissions_t *permissions)
{ duktape_state_t *state; if (!instance) return JAPIC_ERR_INVALID_ARGUMENT; memset(instance, 0, sizeof(*instance)); state = (duktape_state_t *)calloc(1, sizeof(*state)); if (!state) return JAPIC_ERR_OUT_OF_MEMORY; state->context = duk_create_heap_default(); if (!state->context) { free(state); return JAPIC_ERR_OUT_OF_MEMORY; } state->capacity = 64; state->slots = (duktape_slot_t *)calloc(state->capacity, sizeof(*state->slots)); state->externals = (duktape_external_t **)calloc(state->capacity, sizeof(*state->externals)); if (!state->slots || !state->externals) { free(state->slots); free(state->externals); duk_destroy_heap(state->context); free(state); return JAPIC_ERR_OUT_OF_MEMORY; } instance->context = state->context; instance->adapter_data = state; if (japic_direct_init_with_permissions(&instance->env, &duktape_vtable, permissions) != JAPIC_OK) { japic_duktape_shutdown(instance); return JAPIC_ERR_ENGINE; } instance->env.backend_data = state; instance->env.permissions = permissions; state->env = &instance->env; active_state = state; return JAPIC_OK; }
japic_status_t japic_duktape_init(japic_duktape_t *instance) { return japic_duktape_init_with_permissions(instance, NULL); }
void japic_duktape_shutdown(japic_duktape_t *instance)
{ duktape_state_t *state; size_t i; if (!instance) return; state = (duktape_state_t *)instance->adapter_data; if (state) { for (i = 1; i < state->capacity; ++i) if (state->externals[i]) { if (state->externals[i]->finalizer) state->externals[i]->finalizer(state->externals[i]->pointer); free(state->externals[i]); state->externals[i] = NULL; } if (state->context) duk_destroy_heap(state->context); free(state->slots); free(state->externals); free(state->scratch); free(state->pending_error); free(state); } if (active_state == state) active_state = NULL; memset(instance, 0, sizeof(*instance)); }
japic_status_t japic_duktape_publish_global(japic_duktape_t *instance, const char *name, japic_handle_t value)
{ duktape_state_t *state = (duktape_state_t *)instance->adapter_data; if (!state || !name || !push_handle(state, value)) return JAPIC_ERR_INVALID_ARGUMENT; duk_put_global_string(state->context, name); return JAPIC_OK; }
japic_status_t japic_duktape_eval_bool(japic_duktape_t *instance, const char *source, int *result)
{ duktape_state_t *state = (duktape_state_t *)instance->adapter_data; if (!state || !source || !result) return JAPIC_ERR_INVALID_ARGUMENT; if (duk_peval_string(state->context, source) != 0) { duk_pop(state->context); return JAPIC_ERR_ENGINE; } *result = duk_get_boolean(state->context, -1); duk_pop(state->context); return JAPIC_OK; }
