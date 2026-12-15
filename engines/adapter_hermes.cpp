#include <hermes/hermes.h>
#include <jsi/jsi.h>

#include "japic.h"
#include "japic_loader.h"
#include "hermes_script_buffer.h"

#include <cstring>
#include <cstdlib>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace japic_hermes {

using namespace facebook::jsi;

extern "C" const japic_plugin_t *japic_demo_plugin(void);

struct Slot {
    std::unique_ptr<Value> value;
    uint64_t serial = 0;
};

struct HermesState {
    Runtime *runtime = nullptr;
    std::vector<Slot> slots;
    uint64_t serial = 0;
    std::string scratch;
    std::string pending_error;
    japic_env_t env{};
    const japic_plugin_t *plugin = nullptr;
};

struct HermesStateHolder : HostObject {
    explicit HermesStateHolder(std::unique_ptr<HermesState> value)
        : state(std::move(value)) {}
    ~HermesStateHolder() override {
        if (state != nullptr && state->plugin != nullptr) {
            (void)japic_plugin_shutdown(state->plugin, &state->env);
        }
    }
    std::unique_ptr<HermesState> state;
};

struct HermesExternalState : NativeState {
    HermesExternalState(void *value, void (*cleanup)(void *))
        : pointer(value), finalizer(cleanup) {}
    ~HermesExternalState() override {
        if (finalizer != nullptr) {
            finalizer(pointer);
        }
    }
    void *pointer;
    void (*finalizer)(void *);
};

struct Scope {
    uint64_t start_serial;
};

static HermesState *state_from(japic_env_t *env) {
    return env == nullptr ? nullptr : static_cast<HermesState *>(env->backend_data);
}

static Value *get_value(HermesState *state, japic_handle_t handle) {
    if (state == nullptr || handle == JAPIC_INVALID_HANDLE ||
        handle >= state->slots.size() || !state->slots[handle].value) {
        return nullptr;
    }
    return state->slots[handle].value.get();
}

static japic_status_t store_value(HermesState *state, Value value,
                                  japic_handle_t *result) {
    if (state == nullptr || result == nullptr) return JAPIC_ERR_INVALID_ARGUMENT;
    for (size_t i = 1; i < state->slots.size(); ++i) {
        if (!state->slots[i].value) {
            state->slots[i].value = std::make_unique<Value>(std::move(value));
            state->slots[i].serial = ++state->serial;
            *result = static_cast<japic_handle_t>(i);
            return JAPIC_OK;
        }
    }
    try {
        state->slots.emplace_back();
        state->slots.back().value = std::make_unique<Value>(std::move(value));
        state->slots.back().serial = ++state->serial;
        *result = static_cast<japic_handle_t>(state->slots.size() - 1);
        return JAPIC_OK;
    } catch (...) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
}

static void release_handle(HermesState *state, japic_handle_t handle) {
    if (get_value(state, handle) != nullptr) {
        state->slots[handle].value.reset();
        state->slots[handle].serial = 0;
    }
}

static void release_newer(HermesState *state, uint64_t serial) {
    if (state == nullptr) return;
    for (size_t i = 1; i < state->slots.size(); ++i) {
        if (state->slots[i].value && state->slots[i].serial > serial) {
            release_handle(state, static_cast<japic_handle_t>(i));
        }
    }
}

static japic_status_t hermes_begin_scope(japic_env_t *env,
                                         japic_handle_scope_t **scope) {
    HermesState *state = state_from(env);
    if (state == nullptr || scope == nullptr) return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        Scope *new_scope = new Scope();
        new_scope->start_serial = state->serial;
        *scope = reinterpret_cast<japic_handle_scope_t *>(new_scope);
        return JAPIC_OK;
    } catch (...) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
}

static void hermes_end_scope(japic_env_t *env, japic_handle_scope_t *scope) {
    HermesState *state = state_from(env);
    if (state != nullptr && scope != nullptr) {
        release_newer(state, reinterpret_cast<Scope *>(scope)->start_serial);
    }
    delete reinterpret_cast<Scope *>(scope);
}

static japic_status_t hermes_create_object(japic_env_t *env,
                                           japic_handle_t *result) {
    HermesState *state = state_from(env);
    if (state == nullptr || result == nullptr) return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        return store_value(state, Object(*state->runtime), result);
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

static japic_status_t hermes_create_string(japic_env_t *env, const uint8_t *data,
                                           size_t size, japic_handle_t *result) {
    HermesState *state = state_from(env);
    if (state == nullptr || result == nullptr || (data == nullptr && size != 0)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    try {
        return store_value(state, String::createFromUtf8(*state->runtime, data, size),
                           result);
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

static japic_status_t hermes_create_boolean(japic_env_t *env, int value,
                                             japic_handle_t *result) {
    HermesState *state = state_from(env);
    if (state == nullptr || result == nullptr) return JAPIC_ERR_INVALID_ARGUMENT;
    try { return store_value(state, Value(value != 0), result); }
    catch (...) { return JAPIC_ERR_ENGINE; }
}

static japic_status_t hermes_create_number(japic_env_t *env, double value,
                                            japic_handle_t *result) {
    HermesState *state = state_from(env);
    if (state == nullptr || result == nullptr) return JAPIC_ERR_INVALID_ARGUMENT;
    try { return store_value(state, Value(value), result); }
    catch (...) { return JAPIC_ERR_ENGINE; }
}

static japic_status_t hermes_create_integer(japic_env_t *env, int64_t value,
                                             japic_handle_t *result) {
    return hermes_create_number(env, static_cast<double>(value), result);
}

static japic_status_t hermes_create_bytes(japic_env_t *env, const uint8_t *data,
                                          size_t size, japic_handle_t *result) {
    HermesState *state = state_from(env);
    if (state == nullptr || result == nullptr || (data == nullptr && size != 0))
        return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        std::string source = "new Uint8Array([";
        for (size_t i = 0; i < size; ++i) {
            if (i != 0) source += ',';
            source += std::to_string(static_cast<unsigned int>(data[i]));
        }
        source += "])";
        std::shared_ptr<const Buffer> buffer =
            std::make_shared<JapicHermesScriptBuffer>(source);
        return store_value(state, state->runtime->evaluateJavaScript(buffer, "<japic-bytes>"), result);
    } catch (const std::bad_alloc &) { return JAPIC_ERR_OUT_OF_MEMORY; }
    catch (...) { return JAPIC_ERR_ENGINE; }
}

static japic_status_t hermes_create_promise(japic_env_t *env,
                                             japic_handle_t *promise,
                                             japic_handle_t *resolve,
                                             japic_handle_t *reject) {
    HermesState *state = state_from(env);
    if (state == nullptr || promise == nullptr || resolve == nullptr || reject == nullptr)
        return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        std::string source = "(()=>{let r,j;let p=new Promise((a,b)=>{r=a;j=b;});return {p,r,j};})()";
        std::shared_ptr<const Buffer> buffer =
            std::make_shared<JapicHermesScriptBuffer>(source);
        Value capability = state->runtime->evaluateJavaScript(buffer, "<japic-promise>");
        Object object = capability.asObject(*state->runtime);
        Value p = object.getProperty(*state->runtime, "p");
        Value r = object.getProperty(*state->runtime, "r");
        Value j = object.getProperty(*state->runtime, "j");
        if (!p.isObject() || !r.isObject() || !j.isObject()) return JAPIC_ERR_ENGINE;
        if (store_value(state, std::move(p), promise) != JAPIC_OK) return JAPIC_ERR_OUT_OF_MEMORY;
        if (store_value(state, std::move(r), resolve) != JAPIC_OK) return JAPIC_ERR_OUT_OF_MEMORY;
        if (store_value(state, std::move(j), reject) != JAPIC_OK) return JAPIC_ERR_OUT_OF_MEMORY;
        return JAPIC_OK;
    } catch (const std::bad_alloc &) { return JAPIC_ERR_OUT_OF_MEMORY; }
    catch (...) { return JAPIC_ERR_ENGINE; }
}

static japic_status_t hermes_promise_settle(japic_env_t *env,
                                             japic_handle_t resolver,
                                             japic_handle_t value) {
    HermesState *state = state_from(env);
    Value *resolver_value = get_value(state, resolver);
    Value *value_handle = value == JAPIC_INVALID_HANDLE ? nullptr : get_value(state, value);
    if (state == nullptr || resolver_value == nullptr || !resolver_value->isObject() ||
        (value != JAPIC_INVALID_HANDLE && value_handle == nullptr))
        return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        Function function = resolver_value->asObject(*state->runtime).asFunction(*state->runtime);
        Value argument = value == JAPIC_INVALID_HANDLE
            ? Value::undefined() : Value(*state->runtime, *value_handle);
        function.call(*state->runtime, argument);
        return JAPIC_OK;
    } catch (...) { return JAPIC_ERR_ENGINE; }
}

static japic_status_t hermes_promise_resolve(japic_env_t *env,
                                              japic_handle_t resolver,
                                              japic_handle_t value) {
    return hermes_promise_settle(env, resolver, value);
}

static japic_status_t hermes_promise_reject(japic_env_t *env,
                                             japic_handle_t resolver,
                                             japic_handle_t value) {
    return hermes_promise_settle(env, resolver, value);
}

static japic_status_t hermes_get_value(japic_env_t *env, japic_handle_t handle,
                                       japic_value_t *result) {
    HermesState *state = state_from(env);
    Value *value = get_value(state, handle);
    if (value == nullptr || result == nullptr) return JAPIC_ERR_INVALID_ARGUMENT;
    std::memset(result, 0, sizeof(*result));
    if (value->isUndefined()) result->type = JAPIC_VALUE_UNDEFINED;
    else if (value->isNull()) result->type = JAPIC_VALUE_NULL;
    else if (value->isBool()) {
        result->type = JAPIC_VALUE_BOOLEAN;
        result->as.boolean = value->asBool();
    } else if (value->isNumber()) {
        result->type = JAPIC_VALUE_NUMBER;
        result->as.number = value->asNumber();
    } else if (value->isString()) {
        state->scratch = value->asString(*state->runtime).utf8(*state->runtime);
        result->type = JAPIC_VALUE_STRING;
        result->as.string.data = reinterpret_cast<const uint8_t *>(state->scratch.data());
        result->as.string.size = state->scratch.size();
    } else if (value->isObject()) {
        auto object = value->asObject(*state->runtime);
        if (object.isUint8Array(*state->runtime)) {
            auto bytes = object.getUint8Array(*state->runtime);
            auto buffer = bytes.buffer(*state->runtime);
            const size_t offset = bytes.byteOffset(*state->runtime);
            const size_t length = bytes.byteLength(*state->runtime);
            state->scratch.assign(reinterpret_cast<const char *>(buffer.data(*state->runtime)) + offset, length);
            result->type = JAPIC_VALUE_BYTES;
            result->as.string.data = reinterpret_cast<const uint8_t *>(state->scratch.data());
            result->as.string.size = state->scratch.size();
        } else {
            result->type = object.isFunction(*state->runtime)
                ? JAPIC_VALUE_FUNCTION : JAPIC_VALUE_OBJECT;
            result->as.handle = handle;
        }
    } else {
        result->type = JAPIC_VALUE_EXTERNAL;
        result->as.handle = handle;
    }
    return JAPIC_OK;
}

static japic_status_t hermes_set_property(japic_env_t *env, japic_handle_t object,
                                           const char *name, size_t name_size,
                                           japic_handle_t value) {
    HermesState *state = state_from(env);
    Value *object_value = get_value(state, object);
    Value *property_value = get_value(state, value);
    if (state == nullptr || object_value == nullptr || property_value == nullptr ||
        name == nullptr || name_size == 0 || !object_value->isObject()) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    try {
        PropNameID property = PropNameID::forUtf8(
            *state->runtime, reinterpret_cast<const uint8_t *>(name), name_size);
        object_value->asObject(*state->runtime).setProperty(
            *state->runtime, property, Value(*state->runtime, *property_value));
        return JAPIC_OK;
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

static Value hermes_native_callback(HermesState *state,
                                    japic_native_callback_fn callback,
                                    void *user_data, Runtime &runtime,
                                    const Value &this_value,
                                    const Value *argv, size_t argc) {
    japic_handle_t this_handle = JAPIC_INVALID_HANDLE;
    std::vector<japic_handle_t> arguments;
    japic_handle_t result_handle = JAPIC_INVALID_HANDLE;
    uint64_t callback_serial = state->serial;
    if (store_value(state, Value(runtime, this_value), &this_handle) != JAPIC_OK) {
        throw JSError(runtime, "japic handle table allocation failed");
    }
    try {
        arguments.reserve(argc);
        for (size_t i = 0; i < argc; ++i) {
            japic_handle_t handle = JAPIC_INVALID_HANDLE;
            if (store_value(state, Value(runtime, argv[i]), &handle) != JAPIC_OK) {
                throw JSError(runtime, "japic handle table allocation failed");
            }
            arguments.push_back(handle);
        }
        state->pending_error.clear();
        japic_status_t status = callback(&state->env, this_handle, arguments.data(), argc,
                                         &result_handle, user_data);
        if (status != JAPIC_OK) {
            std::string message = state->pending_error.empty()
                ? "japic native callback failed" : state->pending_error;
            state->pending_error.clear();
            throw JSError(runtime, message);
        }
        Value *result = get_value(state, result_handle);
        if (result_handle != JAPIC_INVALID_HANDLE && result == nullptr) {
            throw JSError(runtime, "japic native callback returned an invalid handle");
        }
        Value output = result_handle == JAPIC_INVALID_HANDLE
            ? Value::undefined() : Value(runtime, *result);
        release_newer(state, callback_serial);
        return output;
    } catch (...) {
        release_newer(state, callback_serial);
        throw;
    }
}

static japic_status_t hermes_define_properties(japic_env_t *env,
                                                japic_handle_t object,
                                                const japic_property_def_t *defs,
                                                size_t count) {
    HermesState *state = state_from(env);
    Value *object_value = get_value(state, object);
    if (state == nullptr || object_value == nullptr || !object_value->isObject() ||
        (defs == nullptr && count != 0)) return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        Object target = object_value->asObject(*state->runtime);
        for (size_t i = 0; i < count; ++i) {
            const japic_property_def_t &definition = defs[i];
            std::string name(definition.name, definition.name_size);
            Function function = Function::createFromHostFunction(
                *state->runtime, PropNameID::forUtf8(*state->runtime, name), 0,
                [state, callback = definition.callback,
                 user_data = definition.user_data](Runtime &runtime,
                                                    const Value &this_value,
                                                    const Value *argv, size_t argc) {
                    return hermes_native_callback(state, callback, user_data,
                                                  runtime, this_value, argv, argc);
                });
            target.setProperty(*state->runtime, name.c_str(), std::move(function));
        }
        return JAPIC_OK;
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

static japic_status_t hermes_call(japic_env_t *env, japic_handle_t function,
                                  japic_handle_t this_value,
                                  const japic_handle_t *argv, size_t argc,
                                  japic_handle_t *result) {
    HermesState *state = state_from(env);
    Value *function_value = get_value(state, function);
    Value *this_value_ptr = get_value(state, this_value);
    if (state == nullptr || function_value == nullptr || result == nullptr ||
        (argv == nullptr && argc != 0) || !function_value->isObject()) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    try {
        std::vector<Value> arguments;
        arguments.reserve(argc);
        for (size_t i = 0; i < argc; ++i) {
            Value *argument = get_value(state, argv[i]);
            if (argument == nullptr) return JAPIC_ERR_INVALID_ARGUMENT;
            arguments.emplace_back(*state->runtime, *argument);
        }
        Function callable = function_value->asObject(*state->runtime)
            .asFunction(*state->runtime);
        const Value *argument_data = static_cast<const Value *>(arguments.data());
        const size_t argument_count = arguments.size();
        Value returned;
        if (this_value_ptr != nullptr && this_value_ptr->isObject()) {
            using CallWithThis = Value (Function::*)(
                IRuntime &, const Object &, const Value *, size_t) const;
            const CallWithThis call_with_this = &Function::callWithThis;
            returned = (callable.*call_with_this)(
                *state->runtime, this_value_ptr->asObject(*state->runtime),
                argument_data, argument_count);
        } else {
            returned = callable.call(*state->runtime, argument_data, argument_count);
        }
        return store_value(state, std::move(returned), result);
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

static japic_status_t hermes_throw_error(japic_env_t *env, const uint8_t *message,
                                         size_t message_size) {
    HermesState *state = state_from(env);
    if (state == nullptr || (message == nullptr && message_size != 0)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    try {
        state->pending_error.assign(reinterpret_cast<const char *>(message), message_size);
        return JAPIC_ERR_ENGINE;
    } catch (const std::bad_alloc &) {
        state->pending_error.clear();
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
}

static japic_status_t hermes_attach_external(japic_env_t *env,
                                              japic_handle_t object,
                                              void *pointer,
                                              void (*finalizer)(void *)) {
    HermesState *state = state_from(env);
    Value *value = get_value(state, object);
    if (state == nullptr || value == nullptr || pointer == nullptr ||
        !value->isObject()) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    try {
        value->asObject(*state->runtime).setNativeState(
            *state->runtime,
            std::make_shared<HermesExternalState>(pointer, finalizer));
        return JAPIC_OK;
    } catch (const std::bad_alloc &) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

static japic_status_t hermes_get_external(japic_env_t *env,
                                           japic_handle_t object,
                                           void **pointer) {
    HermesState *state = state_from(env);
    Value *value = get_value(state, object);
    if (state == nullptr || value == nullptr || pointer == nullptr ||
        !value->isObject()) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *pointer = nullptr;
    try {
        if (!value->asObject(*state->runtime)
                 .hasNativeState<HermesExternalState>(*state->runtime)) {
            return JAPIC_ERR_INVALID_ARGUMENT;
        }
        std::shared_ptr<HermesExternalState> external =
            value->asObject(*state->runtime)
                .getNativeState<HermesExternalState>(*state->runtime);
        *pointer = external->pointer;
        return JAPIC_OK;
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

static const japic_vtable_t hermes_vtable = {
    JAPIC_ABI_VERSION, static_cast<uint32_t>(sizeof(japic_vtable_t)),
    hermes_begin_scope, hermes_end_scope, hermes_create_object, hermes_create_string,
    hermes_get_value, hermes_set_property, hermes_define_properties, hermes_call,
    hermes_throw_error, hermes_attach_external, hermes_get_external,
    hermes_create_boolean, hermes_create_number, hermes_create_integer,
    hermes_create_bytes, hermes_create_promise, hermes_promise_resolve,
    hermes_promise_reject
};

std::unique_ptr<Runtime> create_runtime_with_plugin(
    const char *plugin_path, japic_plugin_handle_t *plugin_handle,
    const japic_permissions_t *permissions) {
    if (plugin_path != nullptr && plugin_handle == nullptr) {
        throw std::invalid_argument(
            "plugin_handle is required for a dynamically loaded Hermes plugin");
    }
    std::unique_ptr<Runtime> runtime = facebook::hermes::makeHermesRuntime();
    std::unique_ptr<HermesState> state = std::make_unique<HermesState>();
    state->runtime = runtime.get();
    state->slots.resize(1);
    state->env.engine_data = runtime.get();
    state->env.backend_data = state.get();
    if (japic_direct_init_with_permissions(&state->env, &hermes_vtable,
                                            permissions) != JAPIC_OK) {
        throw std::runtime_error("unable to initialize japic Hermes environment");
    }
    state->env.engine_data = runtime.get();
    state->env.backend_data = state.get();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    japic_plugin_handle_t loader{};
    bool loaded = false;
    const japic_plugin_t *plugin = nullptr;
    if (plugin_path != nullptr) {
        if (japic_plugin_load(plugin_path, &loader) != JAPIC_OK) {
            throw std::runtime_error("unable to load japic Hermes plugin");
        }
        loaded = true;
        plugin = japic_plugin_loaded(&loader);
    } else {
        plugin = japic_demo_plugin();
    }
    state->plugin = plugin;
    if (japic_plugin_validate(plugin) != JAPIC_OK ||
        plugin->initialize(&state->env, &exports) != JAPIC_OK) {
        if (loaded) japic_plugin_unload(&loader);
        throw std::runtime_error("unable to initialize japic demo plugin");
    }
    Value *exports_value = get_value(state.get(), exports);
    if (exports_value == nullptr || !exports_value->isObject()) {
        if (loaded) japic_plugin_unload(&loader);
        throw std::runtime_error("japic demo plugin returned invalid exports");
    }
    runtime->global().setProperty(*runtime, "japicDemo",
                                  Value(*runtime, *exports_value));
    auto holder = std::make_shared<HermesStateHolder>(std::move(state));
    runtime->global().setProperty(
        *runtime, "__japicHermesState",
        Object::createFromHostObject(*runtime, holder));
    if (plugin_handle != nullptr && loaded) {
        *plugin_handle = loader;
        loaded = false;
    }
    return runtime;
}

std::unique_ptr<Runtime> create_runtime() {
    return create_runtime_with_plugin(nullptr, nullptr, nullptr);
}

static HermesStateHolder *holder_from_runtime(Runtime &runtime) {
    try {
        Value holder_value = runtime.global().getProperty(runtime,
                                                          "__japicHermesState");
        if (!holder_value.isObject()) return nullptr;
        std::shared_ptr<HermesStateHolder> holder =
            holder_value.asObject(runtime).getHostObject<HermesStateHolder>(runtime);
        return holder == nullptr ? nullptr : holder.get();
    } catch (...) {
        return nullptr;
    }
}

japic_env_t *get_env(Runtime &runtime) {
    HermesStateHolder *holder = holder_from_runtime(runtime);
    return holder == nullptr || holder->state == nullptr
        ? nullptr : &holder->state->env;
}

japic_status_t publish_global(Runtime &runtime, const char *name,
                              japic_handle_t value) {
    HermesStateHolder *holder = holder_from_runtime(runtime);
    if (holder == nullptr || holder->state == nullptr || name == nullptr)
        return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        Value *value_ptr = get_value(holder->state.get(), value);
        if (value_ptr == nullptr)
            return JAPIC_ERR_INVALID_ARGUMENT;
        runtime.global().setProperty(runtime, name, Value(runtime, *value_ptr));
        return JAPIC_OK;
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

japic_status_t eval(Runtime &runtime, japic_handle_t target, const char *script,
                    size_t script_size, uint8_t **result, size_t *result_size) {
    HermesStateHolder *holder;
    Value *target_value;
    std::string text;
    uint8_t *copy;
    if (script == nullptr || result == nullptr || result_size == nullptr)
        return JAPIC_ERR_INVALID_ARGUMENT;
    *result = nullptr;
    *result_size = 0;
    holder = holder_from_runtime(runtime);
    if (holder == nullptr || holder->state == nullptr) return JAPIC_ERR_ENGINE;
    try {
        if (target != JAPIC_INVALID_HANDLE) {
            target_value = get_value(holder->state.get(), target);
            if (target_value == nullptr) return JAPIC_ERR_INVALID_ARGUMENT;
            runtime.global().setProperty(runtime, "__japic_eval_target",
                                          Value(runtime, *target_value));
        }
        std::shared_ptr<const Buffer> source =
            std::make_shared<JapicHermesScriptBuffer>(script, script_size);
        Value value = runtime.evaluateJavaScript(
            source,
            "<japic-ipc>");
        text = value.toString(runtime).utf8(runtime);
        copy = static_cast<uint8_t *>(std::malloc(text.size() + 1u));
        if (copy == nullptr) return JAPIC_ERR_OUT_OF_MEMORY;
        std::memcpy(copy, text.data(), text.size());
        copy[text.size()] = 0;
        *result = copy;
        *result_size = text.size();
        return JAPIC_OK;
    } catch (const std::bad_alloc &) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

} // namespace japic_hermes
