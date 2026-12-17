#include "japic_espruino.h"

#include "espruino_embedded.h"

extern "C" {
JsVar *jsvNewObject(void);
JsVar *jsvObjectSetChild(JsVar *, const char *, JsVar *);
void jsvObjectSetChildAndUnLock(JsVar *, const char *, JsVar *);
JsVar *jsvObjectGetChildIfExists(JsVar *, const char *);
JsVar *jswrap_global(void);
JsVar *jsvNewNativeFunction(void (*)(void), unsigned short);
JsVar *jsvGetArrayItem(const JsVar *, JsVarInt);
JsVarInt jsvGetArrayLength(const JsVar *);
JsVarInt jsvGetInteger(const JsVar *);
JsVar *jsvLockAgainSafe(JsVar *);
JsVar *jspExecuteFunction(JsVar *, JsVar *, int, JsVar **);
bool jsvGetBool(const JsVar *);
JsVarFloat jsvGetFloat(const JsVar *);
}

#include <vector>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <limits>

struct espruino_state_t {
    struct ejs *instance { nullptr };
    std::vector<JsVar *> handles;
    struct callback_ref {
        japic_native_callback_fn callback { nullptr };
        void *user_data { nullptr };
    };
    std::vector<std::unique_ptr<callback_ref>> callbacks;
    japic_env_t *env { nullptr };
};

static espruino_state_t *active_state = nullptr;

struct japic_handle_scope_t {
    size_t mark;
};

static void activate(espruino_state_t *state)
{
    ejs_set_instance(state->instance);
    active_state = state;
}

static japic_status_t store(espruino_state_t *state, JsVar *value,
                            japic_handle_t *result)
{
    if (!state || !value || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        state->handles.push_back(value);
    } catch (const std::bad_alloc &) {
        jsvUnLock(value);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    *result = static_cast<japic_handle_t>(state->handles.size() - 1u);
    return JAPIC_OK;
}

static bool valid(espruino_state_t *state, japic_handle_t handle)
{
    return state && handle != JAPIC_INVALID_HANDLE && handle < state->handles.size();
}

static japic_status_t espruino_begin(japic_env_t *env, japic_handle_scope_t **result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!state || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    auto *scope = new (std::nothrow) japic_handle_scope_t{state->handles.size()};
    if (!scope)
        return JAPIC_ERR_OUT_OF_MEMORY;
    *result = scope;
    return JAPIC_OK;
}

static void espruino_end(japic_env_t *env, japic_handle_scope_t *scope)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!state || !scope || scope->mark > state->handles.size()) {
        delete scope;
        return;
    }
    activate(state);
    for (size_t i = state->handles.size(); i > scope->mark; --i)
        jsvUnLock(state->handles[i - 1u]);
    state->handles.resize(scope->mark);
    delete scope;
}

static japic_status_t espruino_object(japic_env_t *env, japic_handle_t *result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!state || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    return store(state, jsvNewObject(), result);
}

static japic_status_t espruino_string(japic_env_t *env, const uint8_t *data,
                                      size_t size, japic_handle_t *result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    char *copy;
    if (!state || (!data && size) || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    copy = static_cast<char *>(std::malloc(size + 1u));
    if (!copy)
        return JAPIC_ERR_OUT_OF_MEMORY;
    std::memcpy(copy, data, size);
    copy[size] = 0;
    activate(state);
    auto *value = jsvNewFromString(copy);
    std::free(copy);
    return store(state, value, result);
}

static japic_status_t espruino_boolean(japic_env_t *env, int value, japic_handle_t *result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    return store(state, jsvNewFromBool(value != 0), result);
}

static japic_status_t espruino_number(japic_env_t *env, double value, japic_handle_t *result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    return store(state, jsvNewFromFloat(static_cast<JsVarFloat>(value)), result);
}

static japic_status_t espruino_integer(japic_env_t *env, int64_t value,
                                       japic_handle_t *result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    return store(state, jsvNewFromLongInteger(static_cast<long long>(value)), result);
}

static japic_status_t espruino_eval_value(espruino_state_t *state,
                                          std::string const& source,
                                          japic_handle_t *result)
{
    activate(state);
    auto *value = ejs_exec(state->instance, source.c_str(), false);
    if (!value) return JAPIC_ERR_ENGINE;
    return store(state, value, result);
}

static japic_status_t espruino_bytes(japic_env_t *env, const uint8_t *data,
                                     size_t size, japic_handle_t *result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!state || !result || (!data && size)) return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        std::string source = "new Uint8Array([";
        for (size_t i = 0; i < size; ++i) {
            if (i) source += ',';
            source += std::to_string(static_cast<unsigned int>(data[i]));
        }
        source += "])";
        return espruino_eval_value(state, source, result);
    } catch (const std::bad_alloc &) { return JAPIC_ERR_OUT_OF_MEMORY; }
}

static japic_status_t espruino_promise(japic_env_t *env, japic_handle_t *promise,
                                       japic_handle_t *resolve, japic_handle_t *reject)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    japic_handle_t capability = JAPIC_INVALID_HANDLE;
    if (!state || !promise || !resolve || !reject) return JAPIC_ERR_INVALID_ARGUMENT;
    auto status = espruino_eval_value(
        state, "(()=>{let r,j;let p=new Promise((a,b)=>{r=a;j=b;});return {p,r,j};})()",
        &capability);
    if (status != JAPIC_OK) return status;
    auto *object = state->handles[capability];
    auto *p = jsvObjectGetChildIfExists(object, "p");
    auto *r = jsvObjectGetChildIfExists(object, "r");
    auto *j = jsvObjectGetChildIfExists(object, "j");
    if (!p || !r || !j) { if (p) jsvUnLock(p); if (r) jsvUnLock(r); if (j) jsvUnLock(j); return JAPIC_ERR_ENGINE; }
    status = store(state, p, promise);
    if (status == JAPIC_OK) status = store(state, r, resolve);
    if (status == JAPIC_OK) status = store(state, j, reject);
    return status;
}

static japic_status_t espruino_settle(japic_env_t *env, japic_handle_t resolver,
                                      japic_handle_t value)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!valid(state, resolver) || (value != JAPIC_INVALID_HANDLE && !valid(state, value)))
        return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    JsVar *argument = value == JAPIC_INVALID_HANDLE ? ejs_exec(state->instance, "undefined", false) : jsvLockAgainSafe(state->handles[value]);
    auto *returned = jspExecuteFunction(state->handles[resolver], jswrap_global(), 1, &argument);
    jsvUnLock(argument);
    if (!returned) return JAPIC_ERR_ENGINE;
    jsvUnLock(returned);
    return JAPIC_OK;
}

static japic_status_t espruino_resolve(japic_env_t *env, japic_handle_t resolver, japic_handle_t value) { return espruino_settle(env, resolver, value); }
static japic_status_t espruino_reject(japic_env_t *env, japic_handle_t resolver, japic_handle_t value) { return espruino_settle(env, resolver, value); }

static japic_status_t espruino_get(japic_env_t *env, japic_handle_t handle,
                                   japic_value_t *result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!valid(state, handle) || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    auto *value = state->handles[handle];
    std::memset(result, 0, sizeof(*result));
    if (jsvIsString(value)) {
        auto size = jsvGetStringLength(value);
        auto *copy = static_cast<uint8_t *>(std::malloc(size + 1u));
        if (!copy)
            return JAPIC_ERR_OUT_OF_MEMORY;
        jsvGetString(value, reinterpret_cast<char *>(copy), size + 1u);
        result->type = JAPIC_VALUE_STRING;
        result->as.string.data = copy;
        result->as.string.size = size;
    } else if (jsvIsBoolean(value)) {
        result->type = JAPIC_VALUE_BOOLEAN;
        result->as.boolean = jsvGetBool(value);
    } else if (jsvIsNumeric(value)) {
        result->type = JAPIC_VALUE_NUMBER;
        result->as.number = jsvGetFloat(value);
    } else if (jsvIsFunction(value)) {
        result->type = JAPIC_VALUE_FUNCTION;
        result->as.handle = handle;
    } else if (jsvIsObject(value)) {
        result->type = JAPIC_VALUE_OBJECT;
        result->as.handle = handle;
    } else if (jsvIsNull(value)) {
        result->type = JAPIC_VALUE_NULL;
    } else {
        result->type = JAPIC_VALUE_UNDEFINED;
    }
    return JAPIC_OK;
}

static japic_status_t espruino_set(japic_env_t *env, japic_handle_t object,
                                   const char *name, size_t name_size,
                                   japic_handle_t value)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!valid(state, object) || !valid(state, value) || (!name && name_size) ||
        (name && std::memchr(name, 0, name_size) != nullptr))
        return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    std::string key(name, name_size);
    jsvObjectSetChild(state->handles[object], key.c_str(), state->handles[value]);
    return JAPIC_OK;
}

static JsVar *espruino_native_invoke(JsVar *callback_id, JsVar *this_value,
                                     JsVar *arguments)
{
    auto *state = active_state;
    if (!state || !callback_id || !arguments)
        return nullptr;
    const auto id = jsvGetInteger(callback_id);
    if (id <= 0 || static_cast<size_t>(id) > state->callbacks.size())
        return nullptr;
    const auto &ref = state->callbacks[static_cast<size_t>(id) - 1u];
    if (!ref || !ref->callback)
        return nullptr;
    const size_t mark = state->handles.size();
    const auto cleanup = [state, mark]() {
        for (size_t i = state->handles.size(); i > mark; --i)
            jsvUnLock(state->handles[i - 1u]);
        state->handles.resize(mark);
    };

    japic_handle_t this_handle = JAPIC_INVALID_HANDLE;
    for (size_t i = 1; i < state->handles.size(); ++i) {
        if (state->handles[i] == this_value) {
            this_handle = static_cast<japic_handle_t>(i);
            break;
        }
    }
    std::vector<japic_handle_t> argv;
    const auto count = jsvGetArrayLength(arguments);
    try {
        argv.reserve(count > 0 ? static_cast<size_t>(count) : 0u);
        for (JsVarInt i = 0; i < count; ++i) {
            japic_handle_t handle = JAPIC_INVALID_HANDLE;
            if (store(state, jsvGetArrayItem(arguments, i), &handle) != JAPIC_OK) {
                cleanup();
                return nullptr;
            }
            argv.push_back(handle);
        }
    } catch (const std::bad_alloc &) {
        cleanup();
        return nullptr;
    }
    japic_handle_t result = JAPIC_INVALID_HANDLE;
    if (ref->callback(state->env, this_handle, argv.data(), argv.size(), &result,
                      ref->user_data) != JAPIC_OK || !valid(state, result)) {
        cleanup();
        return nullptr;
    }
    auto *return_value = jsvLockAgainSafe(state->handles[result]);
    cleanup();
    return return_value;
}

static japic_status_t espruino_define(japic_env_t *env, japic_handle_t object,
                                      const japic_property_def_t *defs,
                                      size_t count)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!valid(state, object) || (!defs && count))
        return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    for (size_t i = 0; i < count; ++i) {
        if ((!defs[i].name && defs[i].name_size) ||
            (defs[i].name && std::memchr(defs[i].name, 0, defs[i].name_size)) ||
            !defs[i].callback)
            return JAPIC_ERR_INVALID_ARGUMENT;
        auto ref = std::make_unique<espruino_state_t::callback_ref>();
        ref->callback = defs[i].callback;
        ref->user_data = defs[i].user_data;
        try {
            state->callbacks.push_back(std::move(ref));
        } catch (const std::bad_alloc &) {
            return JAPIC_ERR_OUT_OF_MEMORY;
        }
        const auto id = state->callbacks.size();
        const std::string script =
            "(function(){var id=" + std::to_string(id) +
            ";return function(){return __japic_invoke(id,this,arguments);};})()";
        auto *function = ejs_exec(state->instance, script.c_str(), false);
        if (!function) {
            state->callbacks.pop_back();
            return JAPIC_ERR_ENGINE;
        }
        std::string name(defs[i].name, defs[i].name_size);
        jsvObjectSetChildAndUnLock(state->handles[object], name.c_str(), function);
    }
    return JAPIC_OK;
}

static japic_status_t espruino_call(japic_env_t *env, japic_handle_t function,
                                    japic_handle_t this_value,
                                    const japic_handle_t *argv, size_t argc,
                                    japic_handle_t *result)
{
    auto *state = static_cast<espruino_state_t *>(env ? env->backend_data : nullptr);
    if (!valid(state, function) || !valid(state, this_value) || (!argv && argc) ||
        !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    if (argc > static_cast<size_t>(std::numeric_limits<int>::max()))
        return JAPIC_ERR_INVALID_ARGUMENT;
    std::vector<JsVar *> arguments;
    try {
        arguments.reserve(argc);
    } catch (const std::bad_alloc &) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    for (size_t i = 0; i < argc; ++i) {
        if (!valid(state, argv[i]))
            return JAPIC_ERR_INVALID_ARGUMENT;
        arguments.push_back(state->handles[argv[i]]);
    }
    activate(state);
    auto *value = jspExecuteFunction(state->handles[function],
                                     state->handles[this_value],
                                     static_cast<int>(argc), arguments.data());
    if (!value)
        return JAPIC_ERR_ENGINE;
    return store(state, value, result);
}

static japic_status_t espruino_unsupported_define(japic_env_t *, japic_handle_t,
                                                  const japic_property_def_t *, size_t)
{
    return JAPIC_ERR_UNSUPPORTED;
}

static japic_status_t espruino_unsupported_call(japic_env_t *, japic_handle_t,
                                                japic_handle_t,
                                                const japic_handle_t *, size_t,
                                                japic_handle_t *)
{
    return JAPIC_ERR_UNSUPPORTED;
}

static japic_status_t espruino_throw(japic_env_t *, const uint8_t *, size_t)
{
    return JAPIC_ERR_ENGINE;
}

static const japic_vtable_t espruino_vtable = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_vtable_t), espruino_begin,
    espruino_end, espruino_object, espruino_string, espruino_get, espruino_set,
    espruino_define, espruino_call, espruino_throw,
    nullptr, nullptr, espruino_boolean, espruino_number, espruino_integer,
    espruino_bytes, espruino_promise, espruino_resolve, espruino_reject
};

uint64_t ejs_get_microseconds()
{
    return 0;
}

void ejs_print(const char *) {}

japic_status_t japic_espruino_init_with_permissions(
    japic_espruino_t *instance, const japic_permissions_t *permissions)
{
    if (!instance)
        return JAPIC_ERR_INVALID_ARGUMENT;
    std::memset(instance, 0, sizeof(*instance));
    if (!ejs_create(16000))
        return JAPIC_ERR_ENGINE;
    auto *state = new (std::nothrow) espruino_state_t;
    if (!state) {
        ejs_destroy();
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    try {
        state->handles.push_back(nullptr);
    } catch (const std::bad_alloc &) {
        delete state;
        ejs_destroy();
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    state->instance = ejs_create_instance();
    if (!state->instance) {
        delete state;
        ejs_destroy();
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    activate(state);
    auto *bridge = jsvNewNativeFunction(
        reinterpret_cast<void (*)(void)>(espruino_native_invoke),
        static_cast<unsigned short>(1u | (1u << 3u) | (1u << 6u) |
                                    (1u << 9u)));
    if (!bridge) {
        ejs_destroy_instance(state->instance);
        delete state;
        ejs_destroy();
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    jsvObjectSetChildAndUnLock(jswrap_global(), "__japic_invoke", bridge);
    state->env = &instance->env;
    instance->instance = state->instance;
    instance->adapter_data = state;
    if (japic_direct_init_with_permissions(&instance->env, &espruino_vtable,
                                           permissions) != JAPIC_OK) {
        japic_espruino_shutdown(instance);
        return JAPIC_ERR_ENGINE;
    }
    instance->env.backend_data = state;
    instance->env.permissions = permissions;
    return JAPIC_OK;
}

japic_status_t japic_espruino_init(japic_espruino_t *instance)
{
    return japic_espruino_init_with_permissions(instance, nullptr);
}

void japic_espruino_shutdown(japic_espruino_t *instance)
{
    auto *state = instance ? static_cast<espruino_state_t *>(instance->adapter_data) : nullptr;
    if (!state)
        return;
    activate(state);
    for (size_t i = state->handles.size(); i > 1u; --i)
        jsvUnLock(state->handles[i - 1u]);
    ejs_destroy_instance(state->instance);
    delete state;
    active_state = nullptr;
    ejs_destroy();
    japic_direct_shutdown(&instance->env);
    std::memset(instance, 0, sizeof(*instance));
}

japic_status_t japic_espruino_get_property(japic_espruino_t *instance,
                                           japic_handle_t object,
                                           const char *name,
                                           size_t name_size,
                                           japic_handle_t *result)
{
    auto *state = instance ? static_cast<espruino_state_t *>(instance->adapter_data)
                           : nullptr;
    if (!valid(state, object) || (!name && name_size) ||
        (name && std::memchr(name, 0, name_size)) || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    std::string key(name, name_size);
    auto *value = jsvObjectGetChildIfExists(state->handles[object], key.c_str());
    if (!value)
        return JAPIC_ERR_ENGINE;
    return store(state, value, result);
}

japic_status_t japic_espruino_eval(japic_espruino_t *instance,
                                   japic_handle_t target, const char *script,
                                   size_t script_size, uint8_t **result,
                                   size_t *result_size)
{
    auto *state = instance ? static_cast<espruino_state_t *>(instance->adapter_data) : nullptr;
    char *copy;
    if (!state || (!script && script_size) || !result || !result_size)
        return JAPIC_ERR_INVALID_ARGUMENT;
    copy = static_cast<char *>(std::malloc(script_size + 1u));
    if (!copy)
        return JAPIC_ERR_OUT_OF_MEMORY;
    std::memcpy(copy, script, script_size);
    copy[script_size] = 0;
    activate(state);
    if (valid(state, target)) {
        auto *target_copy = jsvLockAgainSafe(state->handles[target]);
        if (!target_copy) {
            std::free(copy);
            return JAPIC_ERR_OUT_OF_MEMORY;
        }
        jsvObjectSetChildAndUnLock(jswrap_global(), "__japic_eval_target",
                                   target_copy);
    }
    auto *value = ejs_exec(state->instance, copy, false);
    std::free(copy);
    if (!value)
        return JAPIC_ERR_ENGINE;
    auto *string_value = jsvAsString(value);
    jsvUnLock(value);
    if (!string_value)
        return JAPIC_ERR_OUT_OF_MEMORY;
    auto size = jsvGetStringLength(string_value);
    *result = static_cast<uint8_t *>(std::malloc(size + 1u));
    if (!*result) {
        jsvUnLock(string_value);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    jsvGetString(string_value, reinterpret_cast<char *>(*result), size + 1u);
    (*result)[size] = 0;
    *result_size = size;
    jsvUnLock(string_value);
    return JAPIC_OK;
}

japic_status_t japic_espruino_publish_global(japic_espruino_t *instance,
                                             const char *name,
                                             japic_handle_t value)
{
    auto *state = instance ? static_cast<espruino_state_t *>(instance->adapter_data) : nullptr;
    if (!state || !name || !valid(state, value))
        return JAPIC_ERR_INVALID_ARGUMENT;
    activate(state);
    auto *global = jswrap_global();
    if (!global)
        return JAPIC_ERR_ENGINE;
    auto *copy = jsvLockAgainSafe(state->handles[value]);
    if (!copy)
        return JAPIC_ERR_ENGINE;
    jsvObjectSetChildAndUnLock(global, name, copy);
    return JAPIC_OK;
}
