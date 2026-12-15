#include "japic_quickjs.h"

#include "quickjs.h"

#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define JAPIC_QUICKJS_INITIAL_HANDLES 64u

typedef struct japic_quickjs_state_t {
    JSContext *context;
    JSValue *slots;
    unsigned char *used;
    uint64_t *slot_serial;
    size_t capacity;
    uint64_t allocation_serial;
    size_t next_slot;
    char *scratch;
    size_t scratch_size;
    JSClassID external_class_id;
} japic_quickjs_state_t;

typedef struct japic_quickjs_external_t {
    void *pointer;
    void (*finalizer)(void *);
} japic_quickjs_external_t;

static void quickjs_external_finalizer(JSRuntime *runtime, JSValue value)
{
    JSClassID class_id = JS_GetClassID(value);
    japic_quickjs_external_t *external =
        (japic_quickjs_external_t *)JS_GetOpaque(value, class_id);
    (void)runtime;
    if (external != NULL) {
        if (external->finalizer != NULL) {
            external->finalizer(external->pointer);
        }
        free(external);
    }
}

struct japic_handle_scope_t {
    uint64_t start_serial;
};

static japic_quickjs_state_t *state_from_env(japic_env_t *env)
{
    return env == NULL ? NULL : (japic_quickjs_state_t *)env->backend_data;
}

static int get_slot(japic_quickjs_state_t *state, japic_handle_t handle,
                    JSValue **value)
{
    if (state == NULL || handle == JAPIC_INVALID_HANDLE ||
        handle >= state->capacity || !state->used[handle]) {
        return 0;
    }
    *value = &state->slots[handle];
    return 1;
}

static japic_status_t store_value(japic_quickjs_state_t *state, JSValue value,
                                  japic_handle_t *result)
{
    size_t i;
    for (i = 1; i < state->capacity; ++i) {
        size_t base = state->next_slot == 0 ? 0 : state->next_slot - 1;
        size_t slot = (base + i) % (state->capacity - 1u) + 1u;
        if (!state->used[slot]) {
            state->slots[slot] = value;
            state->used[slot] = 1;
            state->slot_serial[slot] = ++state->allocation_serial;
            state->next_slot = slot;
            *result = (japic_handle_t)slot;
            return JAPIC_OK;
        }
    }
    {
        size_t old_capacity = state->capacity;
        size_t new_capacity = old_capacity * 2u;
        JSValue *new_slots = (JSValue *)realloc(state->slots,
                                                  new_capacity * sizeof(*new_slots));
        unsigned char *new_used = (unsigned char *)realloc(state->used,
                                                   new_capacity * sizeof(*new_used));
        uint64_t *new_serial = (uint64_t *)realloc(state->slot_serial,
                                                   new_capacity * sizeof(*new_serial));
        if (new_slots == NULL || new_used == NULL || new_serial == NULL) {
            state->slots = new_slots != NULL ? new_slots : state->slots;
            state->used = new_used != NULL ? new_used : state->used;
            state->slot_serial = new_serial != NULL ? new_serial : state->slot_serial;
            JS_FreeValue(state->context, value);
            return JAPIC_ERR_OUT_OF_MEMORY;
        }
        state->slots = new_slots;
        state->used = new_used;
        state->slot_serial = new_serial;
        memset(state->used + old_capacity, 0,
               (new_capacity - old_capacity) * sizeof(*state->used));
        memset(state->slot_serial + old_capacity, 0,
               (new_capacity - old_capacity) * sizeof(*state->slot_serial));
        state->capacity = new_capacity;
        state->slots[old_capacity] = value;
        state->used[old_capacity] = 1;
        state->slot_serial[old_capacity] = ++state->allocation_serial;
        state->next_slot = old_capacity;
        *result = (japic_handle_t)old_capacity;
        return JAPIC_OK;
    }
}

static japic_status_t quickjs_begin_scope(japic_env_t *env,
                                          japic_handle_scope_t **scope)
{
    japic_quickjs_state_t *state = state_from_env(env);
    japic_handle_scope_t *new_scope;
    if (state == NULL || scope == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    new_scope = (japic_handle_scope_t *)calloc(1, sizeof(*new_scope));
    if (new_scope == NULL) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    new_scope->start_serial = state->allocation_serial;
    *scope = new_scope;
    return JAPIC_OK;
}

static void quickjs_end_scope(japic_env_t *env, japic_handle_scope_t *scope)
{
    japic_quickjs_state_t *state = state_from_env(env);
    size_t i;
    if (state == NULL || scope == NULL) {
        free(scope);
        return;
    }
    for (i = 1; i < state->capacity; ++i) {
        if (state->used[i] && state->slot_serial[i] > scope->start_serial) {
            JS_FreeValue(state->context, state->slots[i]);
            state->used[i] = 0;
            state->slot_serial[i] = 0;
        }
    }
    free(scope);
}

static japic_status_t quickjs_create_object(japic_env_t *env,
                                            japic_handle_t *result)
{
    japic_quickjs_state_t *state = state_from_env(env);
    if (state == NULL || result == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    return store_value(state, JS_NewObject(state->context), result);
}

static japic_status_t quickjs_create_string(japic_env_t *env,
                                            const uint8_t *data, size_t size,
                                            japic_handle_t *result)
{
    japic_quickjs_state_t *state = state_from_env(env);
    if (state == NULL || result == NULL || (data == NULL && size != 0)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    return store_value(state, JS_NewStringLen(state->context,
                                              (const char *)data, size), result);
}

static japic_status_t quickjs_create_boolean(japic_env_t *env, int value,
                                             japic_handle_t *result)
{
    japic_quickjs_state_t *state = state_from_env(env);
    if (state == NULL || result == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    return store_value(state, JS_NewBool(state->context, value != 0), result);
}

static japic_status_t quickjs_create_number(japic_env_t *env, double value,
                                            japic_handle_t *result)
{
    japic_quickjs_state_t *state = state_from_env(env);
    if (state == NULL || result == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    return store_value(state, JS_NewFloat64(state->context, value), result);
}

static japic_status_t quickjs_create_integer(japic_env_t *env, int64_t value,
                                             japic_handle_t *result)
{
    japic_quickjs_state_t *state = state_from_env(env);
    if (state == NULL || result == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    return store_value(state, JS_NewInt64(state->context, value), result);
}

static japic_status_t quickjs_create_bytes(japic_env_t *env,
                                           const uint8_t *data, size_t size,
                                           japic_handle_t *result)
{
    japic_quickjs_state_t *state = state_from_env(env);
    if (state == NULL || result == NULL || (data == NULL && size != 0)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    return store_value(state,
                       JS_NewUint8ArrayCopy(state->context, data, size),
                       result);
}

static japic_status_t quickjs_create_promise(japic_env_t *env,
                                             japic_handle_t *promise,
                                             japic_handle_t *resolve,
                                             japic_handle_t *reject)
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue resolving[2];
    japic_status_t status;
    if (state == NULL || promise == NULL || resolve == NULL || reject == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    resolving[0] = JS_UNDEFINED;
    resolving[1] = JS_UNDEFINED;
    *promise = *resolve = *reject = JAPIC_INVALID_HANDLE;
    status = store_value(state, JS_NewPromiseCapability(state->context, resolving),
                         promise);
    if (status != JAPIC_OK) {
        JS_FreeValue(state->context, resolving[0]);
        JS_FreeValue(state->context, resolving[1]);
        return status;
    }
    status = store_value(state, resolving[0], resolve);
    if (status != JAPIC_OK) {
        JS_FreeValue(state->context, resolving[1]);
        return status;
    }
    status = store_value(state, resolving[1], reject);
    if (status != JAPIC_OK) {
        return status;
    }
    return JAPIC_OK;
}

static japic_status_t quickjs_promise_settle(japic_env_t *env,
                                             japic_handle_t resolver,
                                             japic_handle_t value)
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue *resolver_value;
    JSValue *value_handle = NULL;
    JSValueConst settle_value = JS_UNDEFINED;
    JSValue result;
    if (state == NULL || !get_slot(state, resolver, &resolver_value) ||
        (value != JAPIC_INVALID_HANDLE && !get_slot(state, value, &value_handle))) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    if (value_handle != NULL) settle_value = *value_handle;
    result = JS_Call(state->context, *resolver_value, JS_UNDEFINED, 1,
                     &settle_value);
    if (JS_IsException(result)) {
        JS_FreeValue(state->context, result);
        return JAPIC_ERR_ENGINE;
    }
    JS_FreeValue(state->context, result);
    return JAPIC_OK;
}

static japic_status_t quickjs_promise_resolve(japic_env_t *env,
                                              japic_handle_t resolver,
                                              japic_handle_t value)
{
    return quickjs_promise_settle(env, resolver, value);
}

static japic_status_t quickjs_promise_reject(japic_env_t *env,
                                             japic_handle_t resolver,
                                             japic_handle_t value)
{
    return quickjs_promise_settle(env, resolver, value);
}

static japic_status_t quickjs_get_value(japic_env_t *env, japic_handle_t handle,
                                         japic_value_t *result)
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue *value;
    if (result == NULL || !get_slot(state, handle, &value)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    memset(result, 0, sizeof(*result));
    if (JS_IsUndefined(*value)) {
        result->type = JAPIC_VALUE_UNDEFINED;
    } else if (JS_IsNull(*value)) {
        result->type = JAPIC_VALUE_NULL;
    } else if (JS_IsBool(*value)) {
        result->type = JAPIC_VALUE_BOOLEAN;
        result->as.boolean = JS_ToBool(state->context, *value);
    } else if (JS_IsNumber(*value)) {
        result->type = JAPIC_VALUE_NUMBER;
        if (JS_ToFloat64(state->context, &result->as.number, *value) < 0) {
            return JAPIC_ERR_ENGINE;
        }
    } else if (JS_IsString(*value)) {
        size_t length;
        const char *text = JS_ToCStringLen(state->context, &length, *value);
        if (text == NULL) {
            return JAPIC_ERR_ENGINE;
        }
        free(state->scratch);
        state->scratch = (char *)malloc(length + 1u);
        if (state->scratch == NULL) {
            JS_FreeCString(state->context, text);
            return JAPIC_ERR_OUT_OF_MEMORY;
        }
        memcpy(state->scratch, text, length + 1u);
        state->scratch_size = length;
        JS_FreeCString(state->context, text);
        result->type = JAPIC_VALUE_STRING;
        result->as.string.data = (const uint8_t *)state->scratch;
        result->as.string.size = state->scratch_size;
    } else if (JS_GetTypedArrayType(*value) == JS_TYPED_ARRAY_UINT8) {
        JSValue buffer;
        size_t offset = 0;
        size_t length = 0;
        size_t element_size = 0;
        size_t buffer_size = 0;
        uint8_t *buffer_data;
        buffer = JS_GetTypedArrayBuffer(state->context, *value, &offset,
                                        &length, &element_size);
        if (JS_IsException(buffer)) return JAPIC_ERR_ENGINE;
        buffer_data = JS_GetArrayBuffer(state->context, &buffer_size, buffer);
        if (buffer_data == NULL || offset > buffer_size ||
            length > buffer_size - offset) {
            JS_FreeValue(state->context, buffer);
            return JAPIC_ERR_ENGINE;
        }
        free(state->scratch);
        state->scratch = (char *)malloc(length == 0 ? 1u : length);
        if (state->scratch == NULL) {
            JS_FreeValue(state->context, buffer);
            return JAPIC_ERR_OUT_OF_MEMORY;
        }
        memcpy(state->scratch, buffer_data + offset, length);
        state->scratch_size = length;
        JS_FreeValue(state->context, buffer);
        result->type = JAPIC_VALUE_BYTES;
        result->as.string.data = (const uint8_t *)state->scratch;
        result->as.string.size = state->scratch_size;
    } else if (JS_IsFunction(state->context, *value)) {
        result->type = JAPIC_VALUE_FUNCTION;
        result->as.handle = handle;
    } else {
        result->type = JAPIC_VALUE_OBJECT;
        result->as.handle = handle;
    }
    return JAPIC_OK;
}

static japic_status_t quickjs_set_property(japic_env_t *env,
                                           japic_handle_t object,
                                           const char *name, size_t name_size,
                                           japic_handle_t value)
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue *object_value;
    JSValue *property_value;
    JSAtom atom;
    int result;
    if (name == NULL || name_size == 0 ||
        !get_slot(state, object, &object_value) ||
        !get_slot(state, value, &property_value)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    atom = JS_NewAtomLen(state->context, name, name_size);
    if (atom == JS_ATOM_NULL) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    result = JS_SetProperty(state->context, *object_value, atom,
                            JS_DupValue(state->context, *property_value));
    JS_FreeAtom(state->context, atom);
    return result < 0 ? JAPIC_ERR_ENGINE : JAPIC_OK;
}

static void release_handle(japic_quickjs_state_t *state, japic_handle_t handle)
{
    if (state != NULL && handle != JAPIC_INVALID_HANDLE &&
        handle < state->capacity && state->used[handle]) {
        JS_FreeValue(state->context, state->slots[handle]);
        state->used[handle] = 0;
        state->slot_serial[handle] = 0;
    }
}

static void release_newer_handles(japic_quickjs_state_t *state,
                                   uint64_t start_serial)
{
    size_t i;
    if (state == NULL) {
        return;
    }
    for (i = 1; i < state->capacity; ++i) {
        if (state->used[i] && state->slot_serial[i] > start_serial) {
            JS_FreeValue(state->context, state->slots[i]);
            state->used[i] = 0;
            state->slot_serial[i] = 0;
        }
    }
}

static JSValue quickjs_native_trampoline(JSContext *context, JSValueConst this_value,
                                         int argc, JSValueConst *argv, int magic,
                                         JSValueConst *func_data)
{
    japic_env_t *env = (japic_env_t *)JS_GetContextOpaque(context);
    japic_quickjs_state_t *state = state_from_env(env);
    japic_native_callback_fn callback;
    void *user_data;
    japic_handle_t this_handle = JAPIC_INVALID_HANDLE;
    japic_handle_t *arguments = NULL;
    japic_handle_t result_handle = JAPIC_INVALID_HANDLE;
    JSValue result = JS_UNDEFINED;
    int64_t callback_bits;
    int64_t user_data_bits;
    int i;
    japic_status_t status;
    uint64_t callback_start_serial;
    (void)magic;

    if (state == NULL || JS_ToInt64(context, &callback_bits, func_data[0]) < 0 ||
        JS_ToInt64(context, &user_data_bits, func_data[1]) < 0) {
        return JS_ThrowInternalError(context, "invalid japic callback data");
    }
    callback = (japic_native_callback_fn)(intptr_t)callback_bits;
    user_data = (void *)(intptr_t)user_data_bits;
    if (store_value(state, JS_DupValue(context, this_value), &this_handle) != JAPIC_OK) {
        return JS_ThrowInternalError(context, "japic handle table is full");
    }
    if (argc > 0) {
        arguments = (japic_handle_t *)calloc((size_t)argc, sizeof(*arguments));
        if (arguments == NULL) {
            release_handle(state, this_handle);
            return JS_ThrowOutOfMemory(context);
        }
        for (i = 0; i < argc; ++i) {
            if (store_value(state, JS_DupValue(context, argv[i]), &arguments[i]) != JAPIC_OK) {
                while (i-- > 0) {
                    release_handle(state, arguments[i]);
                }
                free(arguments);
                release_handle(state, this_handle);
                return JS_ThrowInternalError(context, "japic handle table is full");
            }
        }
    }
    callback_start_serial = state->allocation_serial;
    status = callback(env, this_handle, arguments, (size_t)argc,
                      &result_handle, user_data);
    if (status == JAPIC_OK && result_handle != JAPIC_INVALID_HANDLE) {
        JSValue *value;
        if (!get_slot(state, result_handle, &value)) {
            status = JAPIC_ERR_INVALID_ARGUMENT;
        } else {
            result = JS_DupValue(context, *value);
        }
    }
    release_newer_handles(state, callback_start_serial);
    for (i = 0; i < argc; ++i) {
        release_handle(state, arguments[i]);
    }
    free(arguments);
    release_handle(state, this_handle);
    if (status != JAPIC_OK) {
        return JS_ThrowInternalError(context, "japic native callback failed");
    }
    return result;
}

static japic_status_t quickjs_define_properties(japic_env_t *env,
                                                japic_handle_t object,
                                                const japic_property_def_t *defs,
                                                size_t count)
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue *object_value;
    size_t i;
    if (state == NULL || !get_slot(state, object, &object_value) ||
        (defs == NULL && count != 0)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    for (i = 0; i < count; ++i) {
        JSValue data[2];
        JSValue function;
        JSAtom atom;
        if (defs[i].name == NULL || defs[i].name_size == 0 ||
            defs[i].callback == NULL) {
            return JAPIC_ERR_INVALID_ARGUMENT;
        }
        data[0] = JS_NewInt64(state->context,
                              (int64_t)(intptr_t)defs[i].callback);
        data[1] = JS_NewInt64(state->context,
                              (int64_t)(intptr_t)defs[i].user_data);
        function = JS_NewCFunctionData(state->context, quickjs_native_trampoline,
                                       0, 0, 2, data);
        JS_FreeValue(state->context, data[0]);
        JS_FreeValue(state->context, data[1]);
        if (JS_IsException(function)) {
            return JAPIC_ERR_OUT_OF_MEMORY;
        }
        atom = JS_NewAtomLen(state->context, defs[i].name, defs[i].name_size);
        if (atom == JS_ATOM_NULL ||
            JS_SetProperty(state->context, *object_value, atom, function) < 0) {
            if (atom != JS_ATOM_NULL) {
                JS_FreeAtom(state->context, atom);
            }
            JS_FreeValue(state->context, function);
            return JAPIC_ERR_ENGINE;
        }
        JS_FreeAtom(state->context, atom);
    }
    return JAPIC_OK;
}

static japic_status_t quickjs_call(japic_env_t *env, japic_handle_t function,
                                   japic_handle_t this_value,
                                   const japic_handle_t *argv, size_t argc,
                                   japic_handle_t *result)
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue *function_value;
    JSValue *this_value_ptr;
    JSValue *arguments;
    JSValue returned;
    size_t i;
    if (state == NULL || result == NULL || (argv == NULL && argc != 0) ||
        !get_slot(state, function, &function_value) ||
        !get_slot(state, this_value, &this_value_ptr)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    arguments = (JSValue *)calloc(argc == 0 ? 1 : argc, sizeof(*arguments));
    if (arguments == NULL) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    for (i = 0; i < argc; ++i) {
        JSValue *argument;
        if (!get_slot(state, argv[i], &argument)) {
            free(arguments);
            return JAPIC_ERR_INVALID_ARGUMENT;
        }
        arguments[i] = *argument;
    }
    returned = JS_Call(state->context, *function_value, *this_value_ptr,
                       (int)argc, arguments);
    free(arguments);
    if (JS_IsException(returned)) {
        JS_FreeValue(state->context, returned);
        return JAPIC_ERR_ENGINE;
    }
    return store_value(state, returned, result);
}

static japic_status_t quickjs_throw_error(japic_env_t *env,
                                          const uint8_t *message,
                                          size_t message_size)
{
    japic_quickjs_state_t *state = state_from_env(env);
    char *text;
    if (state == NULL || (message == NULL && message_size != 0)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    text = (char *)malloc(message_size + 1u);
    if (text == NULL) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    memcpy(text, message, message_size);
    text[message_size] = '\0';
    JS_ThrowInternalError(state->context, "%s", text);
    free(text);
    return JAPIC_ERR_ENGINE;
}

static japic_status_t quickjs_attach_external(japic_env_t *env,
                                              japic_handle_t object,
                                              void *pointer,
                                              void (*finalizer)(void *))
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue *object_value;
    JSValue holder;
    japic_quickjs_external_t *external;
    if (state == NULL || pointer == NULL ||
        !get_slot(state, object, &object_value)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    external = (japic_quickjs_external_t *)calloc(1, sizeof(*external));
    if (external == NULL) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    external->pointer = pointer;
    external->finalizer = finalizer;
    holder = JS_NewObjectClass(state->context, state->external_class_id);
    if (JS_IsException(holder)) {
        free(external);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    JS_SetOpaque(holder, external);
    if (JS_DefinePropertyValueStr(state->context, *object_value,
                                  "__japic_external", holder,
                                  0) < 0) {
        /* JS_DefinePropertyValueStr consumes holder on both paths. */
        return JAPIC_ERR_ENGINE;
    }
    return JAPIC_OK;
}

static japic_status_t quickjs_get_external(japic_env_t *env,
                                           japic_handle_t object,
                                           void **pointer)
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue *object_value;
    JSValue holder;
    japic_quickjs_external_t *external;
    if (state == NULL || pointer == NULL ||
        !get_slot(state, object, &object_value)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *pointer = NULL;
    holder = JS_GetPropertyStr(state->context, *object_value,
                               "__japic_external");
    if (JS_IsException(holder)) {
        return JAPIC_ERR_ENGINE;
    }
    external = (japic_quickjs_external_t *)JS_GetOpaque(
        holder, state->external_class_id);
    JS_FreeValue(state->context, holder);
    if (external == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *pointer = external->pointer;
    return JAPIC_OK;
}

static const japic_vtable_t quickjs_vtable = {
    JAPIC_ABI_VERSION,
    (uint32_t)sizeof(japic_vtable_t),
    quickjs_begin_scope,
    quickjs_end_scope,
    quickjs_create_object,
    quickjs_create_string,
    quickjs_get_value,
    quickjs_set_property,
    quickjs_define_properties,
    quickjs_call,
    quickjs_throw_error,
    quickjs_attach_external,
    quickjs_get_external,
    quickjs_create_boolean,
    quickjs_create_number,
    quickjs_create_integer,
    quickjs_create_bytes,
    quickjs_create_promise,
    quickjs_promise_resolve,
    quickjs_promise_reject
};

japic_status_t japic_quickjs_adapter_bind(japic_quickjs_t *instance)
{
    japic_quickjs_state_t *state;
    if (instance == NULL || instance->context == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    state = (japic_quickjs_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    state->context = (JSContext *)instance->context;
    JS_NewClassID(&state->external_class_id);
    if (JS_NewClass((JSRuntime *)instance->runtime, state->external_class_id,
                    &(JSClassDef){"JapicExternal", quickjs_external_finalizer,
                                  NULL, NULL, NULL}) < 0) {
        free(state);
        return JAPIC_ERR_ENGINE;
    }
    state->capacity = JAPIC_QUICKJS_INITIAL_HANDLES;
    state->slots = (JSValue *)calloc(state->capacity, sizeof(*state->slots));
    state->used = (unsigned char *)calloc(state->capacity, sizeof(*state->used));
    state->slot_serial = (uint64_t *)calloc(state->capacity,
                                             sizeof(*state->slot_serial));
    if (state->slots == NULL || state->used == NULL || state->slot_serial == NULL) {
        free(state->slots);
        free(state->used);
        free(state->slot_serial);
        free(state);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    instance->adapter_data = state;
    instance->env.api = &quickjs_vtable;
    instance->env.engine_data = instance->runtime;
    instance->env.backend_data = state;
    instance->env.abi_version = JAPIC_ABI_VERSION;
    instance->env.struct_size = (uint32_t)sizeof(instance->env);
    return JAPIC_OK;
}

void japic_quickjs_adapter_unbind(japic_quickjs_t *instance)
{
    japic_quickjs_state_t *state;
    size_t i;
    if (instance == NULL) {
        return;
    }
    state = (japic_quickjs_state_t *)instance->adapter_data;
    if (state != NULL) {
        for (i = 1; i < state->capacity; ++i) {
            if (state->used[i]) {
                JS_FreeValue(state->context, state->slots[i]);
                state->slot_serial[i] = 0;
            }
        }
        free(state->scratch);
        free(state->slots);
        free(state->used);
        free(state->slot_serial);
        free(state);
    }
    instance->adapter_data = NULL;
    instance->env.api = NULL;
    instance->env.backend_data = NULL;
}

JSValue japic_quickjs_handle_value(japic_env_t *env, japic_handle_t handle)
{
    japic_quickjs_state_t *state = state_from_env(env);
    JSValue *value;
    if (!get_slot(state, handle, &value)) {
        return JS_EXCEPTION;
    }
    return JS_DupValue(state->context, *value);
}
