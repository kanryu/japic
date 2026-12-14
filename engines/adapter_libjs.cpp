#include "japic_libjs.h"

#include <AK/ByteString.h>
#include <AK/Vector.h>
#include <LibJS/Bytecode/Interpreter.h>
#include <LibJS/Parser.h>
#include <LibJS/Runtime/Error.h>
#include <LibJS/Runtime/GlobalObject.h>
#include <LibJS/Runtime/NativeFunction.h>
#include <LibJS/Runtime/Object.h>
#include <LibJS/Runtime/PrimitiveString.h>
#include <LibJS/Runtime/PropertyKey.h>
#include <LibJS/Runtime/Realm.h>
#include <LibJS/Runtime/VM.h>

#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

struct japic_handle_scope_t {
    size_t size;
};

struct libjs_state_t {
    NonnullRefPtr<JS::VM> vm;
    NonnullOwnPtr<JS::ExecutionContext> context;
    std::vector<JS::Handle<JS::Value>> slots;
    std::string pending_error;
    japic_env_t *env { nullptr };

    libjs_state_t(NonnullRefPtr<JS::VM> vm_value,
                  NonnullOwnPtr<JS::ExecutionContext> context_value)
        : vm(std::move(vm_value))
        , context(std::move(context_value))
    {
    }
};

static libjs_state_t *state_from_env(japic_env_t *env)
{
    return env ? static_cast<libjs_state_t *>(env->backend_data) : nullptr;
}

static bool valid_handle(libjs_state_t *state, japic_handle_t handle)
{
    return state && handle != JAPIC_INVALID_HANDLE && handle < state->slots.size();
}

static japic_status_t store_value(libjs_state_t *state, JS::Value value,
                                  japic_handle_t *result)
{
    if (!state || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    state->slots.push_back(JS::make_handle(value));
    *result = static_cast<japic_handle_t>(state->slots.size() - 1);
    return JAPIC_OK;
}

static japic_status_t libjs_begin(japic_env_t *env, japic_handle_scope_t **scope)
{
    auto *state = state_from_env(env);
    if (!state || !scope)
        return JAPIC_ERR_INVALID_ARGUMENT;
    auto *created = new (std::nothrow) japic_handle_scope_t { state->slots.size() };
    if (!created)
        return JAPIC_ERR_OUT_OF_MEMORY;
    *scope = created;
    return JAPIC_OK;
}

static void libjs_end(japic_env_t *, japic_handle_scope_t *scope)
{
    delete scope;
}

static japic_status_t libjs_object(japic_env_t *env, japic_handle_t *result)
{
    auto *state = state_from_env(env);
    if (!state || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    auto object = JS::Object::create(*state->context->realm,
                                     state->context->realm->intrinsics().object_prototype());
    return store_value(state, JS::Value(object.ptr()), result);
}

static japic_status_t libjs_string(japic_env_t *env, const uint8_t *data,
                                   size_t size, japic_handle_t *result)
{
    auto *state = state_from_env(env);
    if (!state || (!data && size) || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    auto string = JS::PrimitiveString::create(
        *state->vm, StringView(reinterpret_cast<char const *>(data), size));
    return store_value(state, JS::Value(string.ptr()), result);
}

static japic_status_t libjs_boolean(japic_env_t *env, int value, japic_handle_t *result)
{
    auto *state = state_from_env(env);
    if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    return store_value(state, JS::Value(value != 0), result);
}

static japic_status_t libjs_number(japic_env_t *env, double value, japic_handle_t *result)
{
    auto *state = state_from_env(env);
    if (!state || !result) return JAPIC_ERR_INVALID_ARGUMENT;
    return store_value(state, JS::Value(value), result);
}

static japic_status_t libjs_integer(japic_env_t *env, int64_t value,
                                    japic_handle_t *result)
{
    return libjs_number(env, static_cast<double>(value), result);
}

static japic_status_t libjs_eval_expression(libjs_state_t *state,
                                            std::string const& source,
                                            japic_handle_t *result)
{
    auto parsed = JS::Script::parse(
        StringView(source.data(), source.size()), *state->context->realm,
                                    StringView("japic", 5));
    if (parsed.is_error()) return JAPIC_ERR_ENGINE;
    auto value = state->vm->bytecode_interpreter().run(*parsed.value());
    if (value.is_error()) return JAPIC_ERR_ENGINE;
    return store_value(state, value.value(), result);
}

static japic_status_t libjs_bytes(japic_env_t *env, const uint8_t *data,
                                  size_t size, japic_handle_t *result)
{
    auto *state = state_from_env(env);
    if (!state || !result || (!data && size)) return JAPIC_ERR_INVALID_ARGUMENT;
    try {
        std::string source = "new Uint8Array([";
        for (size_t i = 0; i < size; ++i) {
            if (i) source += ',';
            source += std::to_string(static_cast<unsigned int>(data[i]));
        }
        source += "])";
        return libjs_eval_expression(state, source, result);
    } catch (std::bad_alloc const&) { return JAPIC_ERR_OUT_OF_MEMORY; }
}

static japic_status_t libjs_promise(japic_env_t *env, japic_handle_t *promise,
                                    japic_handle_t *resolve, japic_handle_t *reject)
{
    auto *state = state_from_env(env);
    if (!state || !promise || !resolve || !reject) return JAPIC_ERR_INVALID_ARGUMENT;
    japic_handle_t capability = JAPIC_INVALID_HANDLE;
    auto status = libjs_eval_expression(
        state, "(()=>{let r,j;let p=new Promise((a,b)=>{r=a;j=b;});return {p,r,j};})()",
        &capability);
    if (status != JAPIC_OK) return status;
    auto &object = state->slots[capability].value().as_object();
    auto p_completion = object.get("p");
    auto r_completion = object.get("r");
    auto j_completion = object.get("j");
    if (p_completion.is_error() || r_completion.is_error() || j_completion.is_error())
        return JAPIC_ERR_ENGINE;
    auto p = p_completion.value();
    auto r = r_completion.value();
    auto j = j_completion.value();
    status = store_value(state, p, promise);
    if (status == JAPIC_OK) status = store_value(state, r, resolve);
    if (status == JAPIC_OK) status = store_value(state, j, reject);
    return status;
}

static japic_status_t libjs_settle(japic_env_t *env, japic_handle_t resolver,
                                   japic_handle_t value)
{
    auto *state = state_from_env(env);
    if (!valid_handle(state, resolver) || !state->slots[resolver].value().is_function())
        return JAPIC_ERR_INVALID_ARGUMENT;
    if (value != JAPIC_INVALID_HANDLE && !valid_handle(state, value))
        return JAPIC_ERR_INVALID_ARGUMENT;
    AK::Vector<JS::Value> args;
    args.append(value == JAPIC_INVALID_HANDLE ? JS::js_undefined()
                                              : state->slots[value].value());
    auto called = state->slots[resolver].value().as_function().internal_call(
        JS::js_undefined(), args.span());
    return called.is_error() ? JAPIC_ERR_ENGINE : JAPIC_OK;
}

static japic_status_t libjs_resolve(japic_env_t *env, japic_handle_t resolver,
                                    japic_handle_t value) { return libjs_settle(env, resolver, value); }
static japic_status_t libjs_reject(japic_env_t *env, japic_handle_t resolver,
                                   japic_handle_t value) { return libjs_settle(env, resolver, value); }

static japic_status_t libjs_get(japic_env_t *env, japic_handle_t handle,
                                japic_value_t *result)
{
    auto *state = state_from_env(env);
    if (!valid_handle(state, handle) || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    auto value = state->slots[handle].value();
    std::memset(result, 0, sizeof(*result));
    if (value.is_undefined()) {
        result->type = JAPIC_VALUE_UNDEFINED;
    } else if (value.is_null()) {
        result->type = JAPIC_VALUE_NULL;
    } else if (value.is_boolean()) {
        result->type = JAPIC_VALUE_BOOLEAN;
        result->as.boolean = value.as_bool();
    } else if (value.is_number()) {
        result->type = JAPIC_VALUE_NUMBER;
        result->as.number = value.as_double();
    } else if (value.is_string()) {
        auto text = value.to_byte_string(*state->vm);
        if (text.is_error())
            return JAPIC_ERR_ENGINE;
        auto bytes = text.value();
        auto *copy = static_cast<uint8_t *>(std::malloc(bytes.length() + 1));
        if (!copy)
            return JAPIC_ERR_OUT_OF_MEMORY;
        std::memcpy(copy, bytes.characters(), bytes.length());
        copy[bytes.length()] = 0;
        result->type = JAPIC_VALUE_STRING;
        result->as.string.data = copy;
        result->as.string.size = bytes.length();
    } else {
        result->type = value.is_function() ? JAPIC_VALUE_FUNCTION : JAPIC_VALUE_OBJECT;
        result->as.handle = handle;
    }
    return JAPIC_OK;
}

static japic_status_t libjs_set(japic_env_t *env, japic_handle_t object,
                                const char *name, size_t name_size,
                                japic_handle_t value)
{
    auto *state = state_from_env(env);
    if (!valid_handle(state, object) || !valid_handle(state, value) ||
        (!name && name_size))
        return JAPIC_ERR_INVALID_ARGUMENT;
    auto key = JS::PropertyKey(ByteString(name, name_size));
    auto result = state->slots[object].value().as_object().set(
        key, state->slots[value].value(), JS::Object::ShouldThrowExceptions::No);
    return result.is_error() ? JAPIC_ERR_ENGINE : JAPIC_OK;
}

static japic_status_t libjs_define(japic_env_t *env, japic_handle_t object,
                                   const japic_property_def_t *defs, size_t count)
{
    auto *state = state_from_env(env);
    if (!valid_handle(state, object) || (!defs && count))
        return JAPIC_ERR_INVALID_ARGUMENT;
    auto &realm = *state->context->realm;
    for (size_t i = 0; i < count; ++i) {
        auto callback = defs[i].callback;
        auto user_data = defs[i].user_data;
        auto function = JS::NativeFunction::create(
            realm,
            [state, callback, user_data](JS::VM &vm) -> JS::ThrowCompletionOr<JS::Value> {
                japic_handle_t self = JAPIC_INVALID_HANDLE;
                japic_handle_t result = JAPIC_INVALID_HANDLE;
                if (store_value(state, vm.this_value(), &self) != JAPIC_OK)
                    return vm.throw_completion<JS::InternalError>();
                AK::Vector<japic_handle_t> args;
                for (size_t i = 0; i < vm.argument_count(); ++i) {
                    japic_handle_t handle = JAPIC_INVALID_HANDLE;
                    if (store_value(state, vm.argument(i), &handle) != JAPIC_OK)
                        return vm.throw_completion<JS::InternalError>();
                    args.append(handle);
                }
                state->pending_error.clear();
                auto status = callback(state->env, self, args.data(), args.size(),
                                      &result, user_data);
                if (status != JAPIC_OK) {
                    auto message = String::from_utf8(StringView(
                        state->pending_error.data(), state->pending_error.size()));
                    state->pending_error.clear();
                    if (message.is_error())
                        return vm.throw_completion<JS::InternalError>();
                    return vm.throw_completion<JS::InternalError>(message.release_value());
                }
                return valid_handle(state, result) ? state->slots[result].value()
                                                   : JS::js_undefined();
            }, 0, ByteString(defs[i].name, defs[i].name_size));
        auto property = JS::PropertyKey(ByteString(defs[i].name, defs[i].name_size));
        state->slots[object].value().as_object().define_direct_property(
            property, JS::Value(function.ptr()), JS::default_attributes);
    }
    return JAPIC_OK;
}

static japic_status_t libjs_call(japic_env_t *env, japic_handle_t function,
                                 japic_handle_t self, const japic_handle_t *argv,
                                 size_t argc, japic_handle_t *result)
{
    auto *state = state_from_env(env);
    if (!valid_handle(state, function) || !valid_handle(state, self) ||
        (!argv && argc) || !result)
        return JAPIC_ERR_INVALID_ARGUMENT;
    AK::Vector<JS::Value> args;
    for (size_t i = 0; i < argc; ++i) {
        if (!valid_handle(state, argv[i]))
            return JAPIC_ERR_INVALID_ARGUMENT;
        args.append(state->slots[argv[i]].value());
    }
    auto called = state->slots[function].value().as_function().internal_call(
        state->slots[self].value(), args.span());
    if (called.is_error())
        return JAPIC_ERR_ENGINE;
    return store_value(state, called.value(), result);
}

static japic_status_t libjs_throw(japic_env_t *env, const uint8_t *message,
                                  size_t size)
{
    auto *state = state_from_env(env);
    if (!state || (!message && size))
        return JAPIC_ERR_INVALID_ARGUMENT;
    state->pending_error.assign(reinterpret_cast<char const *>(message), size);
    return JAPIC_ERR_ENGINE;
}

static const japic_vtable_t libjs_vtable = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_vtable_t), libjs_begin, libjs_end,
    libjs_object, libjs_string, libjs_get, libjs_set, libjs_define, libjs_call,
    libjs_throw, nullptr, nullptr, libjs_boolean, libjs_number, libjs_integer,
    libjs_bytes, libjs_promise, libjs_resolve, libjs_reject
};

japic_status_t japic_libjs_init_with_permissions(
    japic_libjs_t *instance, const japic_permissions_t *permissions)
{
    if (!instance)
        return JAPIC_ERR_INVALID_ARGUMENT;
    std::memset(instance, 0, sizeof(*instance));
    auto vm = JS::VM::create();
    if (vm.is_error()) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    auto vm_value = vm.release_value();
    auto context = JS::create_simple_execution_context<JS::GlobalObject>(*vm_value);
    auto *state = new (std::nothrow) libjs_state_t(std::move(vm_value),
                                                   std::move(context));
    if (!state)
        return JAPIC_ERR_OUT_OF_MEMORY;
    state->slots.emplace_back(JS::make_handle(JS::js_undefined()));
    state->env = &instance->env;
    instance->vm = state->vm.ptr();
    instance->execution_context = state->context.ptr();
    instance->adapter_data = state;
    if (japic_direct_init_with_permissions(&instance->env, &libjs_vtable,
                                           permissions) != JAPIC_OK) {
        japic_libjs_shutdown(instance);
        return JAPIC_ERR_ENGINE;
    }
    instance->env.backend_data = state;
    instance->env.permissions = permissions;
    return JAPIC_OK;
}

japic_status_t japic_libjs_init(japic_libjs_t *instance)
{
    return japic_libjs_init_with_permissions(instance, nullptr);
}

void japic_libjs_shutdown(japic_libjs_t *instance)
{
    if (!instance)
        return;
    delete static_cast<libjs_state_t *>(instance->adapter_data);
    std::memset(instance, 0, sizeof(*instance));
}

japic_status_t japic_libjs_eval(japic_libjs_t *instance, japic_handle_t target,
                                const char *script, size_t script_size,
                                uint8_t **result, size_t *result_size)
{
    auto *state = instance ? static_cast<libjs_state_t *>(instance->adapter_data) : nullptr;
    if (!state || (!script && script_size) || !result || !result_size)
        return JAPIC_ERR_INVALID_ARGUMENT;
    *result = nullptr;
    *result_size = 0;
    if (target != JAPIC_INVALID_HANDLE && valid_handle(state, target))
        state->context->realm->global_object().define_direct_property(
            "__japic_eval_target", state->slots[target].value(), JS::default_attributes);
    auto parsed = JS::Script::parse(StringView(script, script_size), *state->context->realm,
                                    StringView("japic", 5));
    if (parsed.is_error())
        return JAPIC_ERR_ENGINE;
    auto value = state->vm->bytecode_interpreter().run(*parsed.value());
    if (value.is_error())
        return JAPIC_ERR_ENGINE;
    auto text = value.value().to_byte_string(*state->vm);
    if (text.is_error())
        return JAPIC_ERR_ENGINE;
    auto bytes = text.value();
    *result = static_cast<uint8_t *>(std::malloc(bytes.length() + 1));
    if (!*result)
        return JAPIC_ERR_OUT_OF_MEMORY;
    std::memcpy(*result, bytes.characters(), bytes.length());
    (*result)[bytes.length()] = 0;
    *result_size = bytes.length();
    return JAPIC_OK;
}

japic_status_t japic_libjs_publish_global(japic_libjs_t *instance,
                                          const char *name, japic_handle_t value)
{
    auto *state = instance ? static_cast<libjs_state_t *>(instance->adapter_data) : nullptr;
    if (!state || !name || !valid_handle(state, value))
        return JAPIC_ERR_INVALID_ARGUMENT;
    state->context->realm->global_object().define_direct_property(
        name, state->slots[value].value(), JS::default_attributes);
    return JAPIC_OK;
}
