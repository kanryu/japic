#include "japic_xs.h"

#include "xs.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct xs_state_t xs_state_t;
typedef struct xs_callback_ref_t xs_callback_ref_t;

struct japic_handle_scope_t { uint64_t serial; };
struct xs_callback_ref_t {
    xs_state_t *state;
    japic_native_callback_fn callback;
    void *user_data;
};
struct xs_state_t {
    xsMachine *machine;
    xsSlot *slots;
    uint64_t *serials;
    size_t capacity;
    uint64_t serial;
    char *scratch;
    char *pending_error;
    japic_env_t *env;
    xs_callback_ref_t **callbacks;
    size_t callback_count;
    size_t callback_capacity;
};

static xs_state_t *state_from_machine(xsMachine *machine)
{
    return machine ? (xs_state_t *)xsGetContext(machine) : NULL;
}

static int valid_handle(xs_state_t *state, japic_handle_t handle)
{
    return state != NULL && handle != JAPIC_INVALID_HANDLE &&
        handle < state->capacity && state->serials[handle] != 0;
}

static japic_status_t grow_handles(xs_state_t *state)
{
    size_t next = state->capacity ? state->capacity * 2u : 64u;
    xsSlot *slots = (xsSlot *)realloc(state->slots, next * sizeof(*slots));
    uint64_t *serials = (uint64_t *)realloc(state->serials,
                                             next * sizeof(*serials));
    if (!slots || !serials) {
        free(slots);
        free(serials);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    memset(slots + state->capacity, 0,
           (next - state->capacity) * sizeof(*slots));
    memset(serials + state->capacity, 0,
           (next - state->capacity) * sizeof(*serials));
    state->slots = slots;
    state->serials = serials;
    state->capacity = next;
    return JAPIC_OK;
}

static japic_status_t store_slot(xs_state_t *state, const xsSlot *value,
                                 japic_handle_t *result)
{
    size_t i;
    if (!state || !value || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    for (i = 1; i < state->capacity && state->serials[i]; ++i) {}
    if (i >= state->capacity && grow_handles(state) != JAPIC_OK)
        return JAPIC_ERR_OUT_OF_MEMORY;
    fxRemember(state->machine, &state->slots[i]);
    state->slots[i] = *value;
    /* The host object retains the value while it is exposed through a handle. */
    state->serials[i] = ++state->serial;
    *result = (japic_handle_t)i;
    return JAPIC_OK;
}

static void release_newer(xs_state_t *state, uint64_t serial)
{
    size_t i;
    if (!state) return;
    for (i = 1; i < state->capacity; ++i) {
        if (state->serials[i] > serial) {
            fxForget(state->machine, &state->slots[i]);
            memset(&state->slots[i], 0, sizeof(state->slots[i]));
            state->serials[i] = 0;
        }
    }
}

static xs_callback_ref_t *callback_from_function(xsMachine *the,
                                                 xs_state_t *state)
{
    xsSlot id_slot = xsGet(xsFunction, fxID(the, "__japic_callback_id"));
    xsIntegerValue id = xsToInteger(id_slot);
    if (id <= 0 || (size_t)id > state->callback_count) return NULL;
    return state->callbacks[(size_t)id - 1u];
}

static japic_status_t xs_begin(japic_env_t *env, japic_handle_scope_t **scope)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    struct japic_handle_scope_t *created;
    if (!state || !scope) return JAPIC_ERR_INVALID_ARGUMENT;
    created = (struct japic_handle_scope_t *)malloc(sizeof(*created));
    if (!created) return JAPIC_ERR_OUT_OF_MEMORY;
    created->serial = state->serial;
    *scope = created;
    return JAPIC_OK;
}

static void xs_end(japic_env_t *env, japic_handle_scope_t *scope)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    if (state && scope) release_newer(state, scope->serial);
    free(scope);
}

static japic_status_t xs_object(japic_env_t *env, japic_handle_t *result)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    japic_status_t status;
    if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    xsBeginHost(state->machine);
    xsSlot value = xsNewObject();
    status = store_slot(state, &value, result);
    xsEndHost(state->machine);
    return status;
}

static japic_status_t xs_string(japic_env_t *env, const uint8_t *data,
                                size_t size, japic_handle_t *result)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    japic_status_t status;
    char *copy;
    if (!state || (!data && size) || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    copy = (char *)malloc(size + 1u);
    if (!copy) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(copy, data, size);
    copy[size] = 0;
    xsBeginHost(state->machine);
    xsSlot value = xsStringBuffer(copy, (xsIntegerValue)size);
    status = store_slot(state, &value, result);
    xsEndHost(state->machine);
    free(copy);
    return status;
}

static japic_status_t xs_get(japic_env_t *env, japic_handle_t handle,
                             japic_value_t *result)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    xsType type;
    const char *text;
    size_t size;
    japic_status_t status = JAPIC_OK;
    if (!state || !valid_handle(state, handle) || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    xsBeginHost(state->machine);
    type = xsTypeOf(state->slots[handle]);
    if (type == xsUndefinedType) result->type = JAPIC_VALUE_UNDEFINED;
    else if (type == xsNullType) result->type = JAPIC_VALUE_NULL;
    else if (type == xsBooleanType) {
        result->type = JAPIC_VALUE_BOOLEAN;
        result->as.boolean = xsToBoolean(state->slots[handle]);
    }
    else if (type == xsIntegerType || type == xsNumberType) {
        result->type = JAPIC_VALUE_NUMBER;
        result->as.number = xsToNumber(state->slots[handle]);
    }
    else if (type == xsStringType || type == xsStringXType) {
        text = xsToString(state->slots[handle]);
        size = text ? strlen(text) : 0;
        state->scratch = (char *)realloc(state->scratch, size + 1u);
        if (!state->scratch) {
            status = JAPIC_ERR_OUT_OF_MEMORY;
        }
        else {
            memcpy(state->scratch, text, size);
            state->scratch[size] = 0;
            result->type = JAPIC_VALUE_STRING;
            result->as.string.data = (const uint8_t *)state->scratch;
            result->as.string.size = size;
        }
    }
    else {
        result->type = xsIsCallable(state->slots[handle]) ?
            JAPIC_VALUE_FUNCTION : JAPIC_VALUE_OBJECT;
        result->as.handle = handle;
    }
    xsEndHost(state->machine);
    return status;
}

static japic_status_t xs_set(japic_env_t *env, japic_handle_t object,
                             const char *name, size_t name_size,
                             japic_handle_t value)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    char *copy;
    if (!state || !valid_handle(state, object) || !valid_handle(state, value) ||
        (!name && name_size)) return JAPIC_ERR_INVALID_ARGUMENT;
    copy = (char *)malloc(name_size + 1u);
    if (!copy) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(copy, name, name_size); copy[name_size] = 0;
    xsBeginHost(state->machine);
    xsSet(state->slots[object], fxID(state->machine, copy), state->slots[value]);
    xsEndHost(state->machine);
    free(copy);
    return JAPIC_OK;
}

static void xs_native_callback(xsMachine *the)
{
    xs_state_t *state = state_from_machine(the);
    xs_callback_ref_t *ref = state ? callback_from_function(the, state) : NULL;
    japic_handle_t self = JAPIC_INVALID_HANDLE, result = JAPIC_INVALID_HANDLE;
    japic_handle_t *argv = NULL;
    size_t argc, i;
    uint64_t serial;
    japic_status_t status;
    if (!ref || !state) return;
    serial = state->serial;
    if (store_slot(state, &xsThis, &self) != JAPIC_OK) return;
    argc = (size_t)fxArgc(the);
    if (argc) {
        argv = (japic_handle_t *)calloc(argc, sizeof(*argv));
        if (!argv) { release_newer(state, serial); return; }
        for (i = 0; i < argc; ++i) {
            if (store_slot(state, &xsArg((xsIntegerValue)i), &argv[i]) != JAPIC_OK) {
                free(argv); release_newer(state, serial); return;
            }
        }
    }
    free(state->pending_error); state->pending_error = NULL;
    status = ref->callback(state->env, self, argv, argc, &result, ref->user_data);
    if (status != JAPIC_OK) {
        const char *message = state->pending_error ? state->pending_error :
                              "native callback failed";
        xsSlot exception = xsStringBuffer((xsStringValue)message,
                                          (xsIntegerValue)strlen(message));
        free(argv);
        release_newer(state, serial);
        free(state->pending_error);
        state->pending_error = NULL;
        xsThrow(exception);
    }
    free(argv);
    if (result != JAPIC_INVALID_HANDLE && valid_handle(state, result))
        xsResult = state->slots[result];
    else
        xsResult = xsUndefined;
    release_newer(state, serial);
}

static japic_status_t xs_define(japic_env_t *env, japic_handle_t object,
                                const japic_property_def_t *defs, size_t count)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    size_t i;
    japic_status_t status = JAPIC_OK;
    if (!state || !valid_handle(state, object) || (!defs && count))
        return JAPIC_ERR_INVALID_ARGUMENT;
    xsBeginHost(state->machine);
    for (i = 0; i < count; ++i) {
        xs_callback_ref_t *ref = (xs_callback_ref_t *)calloc(1, sizeof(*ref));
        char *name;
        xsSlot function;
        if (!ref) { status = JAPIC_ERR_OUT_OF_MEMORY; break; }
        name = (char *)malloc(defs[i].name_size + 1u);
        if (!name) { free(ref); status = JAPIC_ERR_OUT_OF_MEMORY; break; }
        memcpy(name, defs[i].name, defs[i].name_size); name[defs[i].name_size] = 0;
        if (state->callback_count == state->callback_capacity) {
            size_t next = state->callback_capacity ? state->callback_capacity * 2u : 16u;
            xs_callback_ref_t **callbacks = (xs_callback_ref_t **)realloc(
                state->callbacks, next * sizeof(*callbacks));
            if (!callbacks) { free(name); free(ref); status = JAPIC_ERR_OUT_OF_MEMORY; break; }
            state->callbacks = callbacks;
            state->callback_capacity = next;
        }
        ref->state = state; ref->callback = defs[i].callback; ref->user_data = defs[i].user_data;
        state->callbacks[state->callback_count++] = ref;
        function = xsNewHostFunction(xs_native_callback, 0);
        xsSet(function, fxID(state->machine, "__japic_callback_id"),
              xsInteger((xsIntegerValue)state->callback_count));
        xsSet(state->slots[object], fxID(state->machine, name), function);
        free(name);
    }
    xsEndHost(state->machine);
    return status;
}

static japic_status_t xs_call(japic_env_t *env, japic_handle_t function,
                              japic_handle_t self, const japic_handle_t *argv,
                              size_t argc, japic_handle_t *result)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    xsSlot value;
    japic_status_t status;
    if (!state || !valid_handle(state, function) || !valid_handle(state, self) ||
        argc > 8u || (!argv && argc) || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    xsBeginHost(state->machine);
    switch (argc) {
    case 0: value = xsCallFunction0(state->slots[function], state->slots[self]); break;
    case 1: value = xsCallFunction1(state->slots[function], state->slots[self], state->slots[argv[0]]); break;
    case 2: value = xsCallFunction2(state->slots[function], state->slots[self], state->slots[argv[0]], state->slots[argv[1]]); break;
    case 3: value = xsCallFunction3(state->slots[function], state->slots[self], state->slots[argv[0]], state->slots[argv[1]], state->slots[argv[2]]); break;
    case 4: value = xsCallFunction4(state->slots[function], state->slots[self], state->slots[argv[0]], state->slots[argv[1]], state->slots[argv[2]], state->slots[argv[3]]); break;
    case 5: value = xsCallFunction5(state->slots[function], state->slots[self], state->slots[argv[0]], state->slots[argv[1]], state->slots[argv[2]], state->slots[argv[3]], state->slots[argv[4]]); break;
    case 6: value = xsCallFunction6(state->slots[function], state->slots[self], state->slots[argv[0]], state->slots[argv[1]], state->slots[argv[2]], state->slots[argv[3]], state->slots[argv[4]], state->slots[argv[5]]); break;
    case 7: value = xsCallFunction7(state->slots[function], state->slots[self], state->slots[argv[0]], state->slots[argv[1]], state->slots[argv[2]], state->slots[argv[3]], state->slots[argv[4]], state->slots[argv[5]], state->slots[argv[6]]); break;
    default: value = xsCallFunction8(state->slots[function], state->slots[self], state->slots[argv[0]], state->slots[argv[1]], state->slots[argv[2]], state->slots[argv[3]], state->slots[argv[4]], state->slots[argv[5]], state->slots[argv[6]], state->slots[argv[7]]); break;
    }
    status = store_slot(state, &value, result);
    xsEndHost(state->machine);
    return status;
}

static japic_status_t xs_throw(japic_env_t *env, const uint8_t *message,
                               size_t size)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    char *copy;
    if (!state || (!message && size)) return JAPIC_ERR_INVALID_ARGUMENT;
    copy = (char *)malloc(size + 1u);
    if (!copy) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(copy, message, size); copy[size] = 0;
    free(state->pending_error); state->pending_error = copy;
    return JAPIC_ERR_ENGINE;
}

static japic_status_t xs_eval_host(xsMachine *the, const char *copy,
                                   size_t script_size, uint8_t **result,
                                   size_t *result_size)
{
    const char *text;
    size_t size;
    japic_status_t status = JAPIC_OK;
    xsTry {
        xsSlot source = xsStringBuffer((xsStringValue)copy,
                                       (xsIntegerValue)script_size);
        xsSlot value = xsCall1(xsGlobal, fxID(the, "eval"), source);
        text = xsToString(value);
        size = text ? strlen(text) : 0;
        *result = (uint8_t *)malloc(size + 1u);
        if (!*result) {
            status = JAPIC_ERR_OUT_OF_MEMORY;
        }
        else {
            memcpy(*result, text, size);
            (*result)[size] = 0;
            *result_size = size;
        }
    }
    xsCatch {
        status = JAPIC_ERR_ENGINE;
    }
    return status;
}

static japic_status_t xs_attach(japic_env_t *env, japic_handle_t object,
                                void *pointer, void (*finalizer)(void *))
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    if (!state || !valid_handle(state, object) || !pointer)
        return JAPIC_ERR_INVALID_ARGUMENT;
    xsBeginHost(state->machine);
    xsSetHostData(state->slots[object], pointer);
    xsSetHostDestructor(state->slots[object], finalizer);
    xsEndHost(state->machine);
    return JAPIC_OK;
}

static japic_status_t xs_external(japic_env_t *env, japic_handle_t object,
                                  void **pointer)
{
    xs_state_t *state = env ? (xs_state_t *)env->backend_data : NULL;
    if (!state || !valid_handle(state, object) || !pointer)
        return JAPIC_ERR_INVALID_ARGUMENT;
    xsBeginHost(state->machine);
    *pointer = xsGetHostDataIf(state->slots[object]);
    xsEndHost(state->machine);
    return *pointer ? JAPIC_OK : JAPIC_ERR_INVALID_ARGUMENT;
}

static const japic_vtable_t xs_vtable = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_vtable_t), xs_begin, xs_end,
    xs_object, xs_string, xs_get, xs_set, xs_define, xs_call, xs_throw,
    xs_attach, xs_external
};

japic_status_t japic_xs_init_with_permissions(japic_xs_t *instance,
                                               const japic_permissions_t *permissions)
{
    xs_state_t *state;
    xsCreation creation;
    if (!instance) return JAPIC_ERR_INVALID_ARGUMENT;
    memset(instance, 0, sizeof(*instance));
    state = (xs_state_t *)calloc(1, sizeof(*state));
    if (!state) return JAPIC_ERR_OUT_OF_MEMORY;
    memset(&creation, 0, sizeof(creation));
    creation.initialChunkSize = 8 * 1024 * 1024;
    creation.incrementalChunkSize = 1024 * 1024;
    creation.initialHeapCount = 256 * 1024;
    creation.incrementalHeapCount = 64 * 1024;
    creation.stackCount = 1024;
    creation.initialKeyCount = 2048;
    creation.incrementalKeyCount = 512;
    creation.nameModulo = 1993;
    creation.symbolModulo = 127;
    creation.parserBufferSize = 64 * 1024;
    creation.parserTableModulo = 127;
    creation.nativeStackSize = 64 * 1024;
    state->machine = fxCreateMachine(&creation, (xsStringValue)"japic", state, 0);
    if (!state->machine) { free(state); return JAPIC_ERR_OUT_OF_MEMORY; }
    instance->machine = state->machine;
    instance->adapter_data = state;
    if (japic_direct_init_with_permissions(&instance->env, &xs_vtable, permissions) != JAPIC_OK) {
        japic_xs_shutdown(instance); return JAPIC_ERR_ENGINE;
    }
    instance->env.backend_data = state;
    instance->env.permissions = permissions;
    state->env = &instance->env;
    return JAPIC_OK;
}

japic_status_t japic_xs_init(japic_xs_t *instance)
{ return japic_xs_init_with_permissions(instance, NULL); }

void japic_xs_shutdown(japic_xs_t *instance)
{
    xs_state_t *state;
    size_t i;
    if (!instance) return;
    state = (xs_state_t *)instance->adapter_data;
    if (state) {
        if (state->machine) {
            for (i = 1; i < state->capacity; ++i)
                if (state->serials[i]) fxForget(state->machine, &state->slots[i]);
            fxDeleteMachine(state->machine);
        }
        free(state->slots); free(state->serials); free(state->scratch);
        for (i = 0; i < state->callback_count; ++i) free(state->callbacks[i]);
        free(state->callbacks); free(state->pending_error); free(state);
    }
    memset(instance, 0, sizeof(*instance));
}

japic_status_t japic_xs_eval(japic_xs_t *instance, japic_handle_t target,
                             const char *script, size_t script_size,
                             uint8_t **result, size_t *result_size)
{
    xs_state_t *state = instance ? (xs_state_t *)instance->adapter_data : NULL;
    char *copy;
    japic_status_t status = JAPIC_OK;
    if (!state || (!script && script_size) || !result || !result_size)
        return JAPIC_ERR_INVALID_ARGUMENT;
    *result = NULL;
    *result_size = 0;
    copy = (char *)malloc(script_size + 1u);
    if (!copy) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(copy, script, script_size);
    copy[script_size] = 0;
    xsBeginHost(state->machine);
    if (target != JAPIC_INVALID_HANDLE && valid_handle(state, target))
        xsSet(xsGlobal, fxID(state->machine, "__japic_eval_target"),
              state->slots[target]);
    status = xs_eval_host(state->machine, copy, script_size, result,
                          result_size);
    xsEndHost(state->machine);
    free(copy);
    return status;
}

japic_status_t japic_xs_publish_global(japic_xs_t *instance, const char *name,
                                       japic_handle_t value)
{
    xs_state_t *state = instance ? (xs_state_t *)instance->adapter_data : NULL;
    if (!state || !name || !valid_handle(state, value)) return JAPIC_ERR_INVALID_ARGUMENT;
    xsBeginHost(state->machine);
    xsSet(xsGlobal, fxID(state->machine, name), state->slots[value]);
    xsEndHost(state->machine);
    return JAPIC_OK;
}
