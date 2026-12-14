#include "japic.h"

#include <stddef.h>

static int has_begin_scope(const japic_env_t *env)
{
    size_t end = offsetof(japic_vtable_t, begin_scope) +
                 sizeof(env->api->begin_scope);
    return env != NULL && env->api != NULL &&
           env->api->struct_size >= end && env->api->begin_scope != NULL;
}

static int has_end_scope(const japic_env_t *env)
{
    size_t end = offsetof(japic_vtable_t, end_scope) +
                 sizeof(env->api->end_scope);
    return env != NULL && env->api != NULL &&
           env->api->struct_size >= end && env->api->end_scope != NULL;
}

static int has_api_field(const japic_env_t *env, size_t offset, size_t size)
{
    return env != NULL && env->api != NULL &&
           env->api->struct_size >= offset + size;
}

japic_status_t japic_begin_scope(japic_env_t *env,
                                 japic_handle_scope_t **scope)
{
    if (scope == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *scope = NULL;
    if (!has_begin_scope(env)) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->begin_scope(env, scope);
}

japic_status_t japic_end_scope(japic_env_t *env,
                               japic_handle_scope_t *scope)
{
    if (scope == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    if (!has_end_scope(env)) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    env->api->end_scope(env, scope);
    return JAPIC_OK;
}

japic_status_t japic_create_object(japic_env_t *env, japic_handle_t *result)
{
    size_t offset = offsetof(japic_vtable_t, create_object);
    if (result == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *result = JAPIC_INVALID_HANDLE;
    if (!has_api_field(env, offset, sizeof(env->api->create_object)) ||
        env->api->create_object == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->create_object(env, result);
}

japic_status_t japic_create_string(japic_env_t *env, const uint8_t *data,
                                   size_t size, japic_handle_t *result)
{
    size_t offset = offsetof(japic_vtable_t, create_string);
    if (result == NULL || (data == NULL && size != 0)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *result = JAPIC_INVALID_HANDLE;
    if (!has_api_field(env, offset, sizeof(env->api->create_string)) ||
        env->api->create_string == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->create_string(env, data, size, result);
}

#define JAPIC_DEFINE_CREATE_HELPER(name, field, type) \
japic_status_t name(japic_env_t *env, type value, japic_handle_t *result) \
{ \
    size_t offset = offsetof(japic_vtable_t, field); \
    if (result == NULL) return JAPIC_ERR_INVALID_ARGUMENT; \
    *result = JAPIC_INVALID_HANDLE; \
    if (!has_api_field(env, offset, sizeof(env->api->field)) || \
        env->api->field == NULL) return JAPIC_ERR_UNSUPPORTED; \
    return env->api->field(env, value, result); \
}

JAPIC_DEFINE_CREATE_HELPER(japic_create_boolean, create_boolean, int)
JAPIC_DEFINE_CREATE_HELPER(japic_create_number, create_number, double)
JAPIC_DEFINE_CREATE_HELPER(japic_create_integer, create_integer, int64_t)

#undef JAPIC_DEFINE_CREATE_HELPER

japic_status_t japic_create_bytes(japic_env_t *env, const uint8_t *data,
                                  size_t size, japic_handle_t *result)
{
    size_t offset = offsetof(japic_vtable_t, create_bytes);
    if (result == NULL || (data == NULL && size != 0))
        return JAPIC_ERR_INVALID_ARGUMENT;
    *result = JAPIC_INVALID_HANDLE;
    if (!has_api_field(env, offset, sizeof(env->api->create_bytes)) ||
        env->api->create_bytes == NULL) return JAPIC_ERR_UNSUPPORTED;
    return env->api->create_bytes(env, data, size, result);
}

japic_status_t japic_create_promise(japic_env_t *env, japic_handle_t *promise,
                                    japic_handle_t *resolve,
                                    japic_handle_t *reject)
{
    size_t offset = offsetof(japic_vtable_t, create_promise);
    if (!promise || !resolve || !reject) return JAPIC_ERR_INVALID_ARGUMENT;
    *promise = *resolve = *reject = JAPIC_INVALID_HANDLE;
    if (!has_api_field(env, offset, sizeof(env->api->create_promise)) ||
        !env->api->create_promise) return JAPIC_ERR_UNSUPPORTED;
    return env->api->create_promise(env, promise, resolve, reject);
}

#define JAPIC_DEFINE_PROMISE_HELPER(name, field) \
japic_status_t name(japic_env_t *env, japic_handle_t resolver, \
                    japic_handle_t value) \
{ \
    size_t offset = offsetof(japic_vtable_t, field); \
    if (!has_api_field(env, offset, sizeof(env->api->field)) || \
        !env->api->field) return JAPIC_ERR_UNSUPPORTED; \
    return env->api->field(env, resolver, value); \
}

JAPIC_DEFINE_PROMISE_HELPER(japic_promise_resolve, promise_resolve)
JAPIC_DEFINE_PROMISE_HELPER(japic_promise_reject, promise_reject)

#undef JAPIC_DEFINE_PROMISE_HELPER

japic_status_t japic_set_property(japic_env_t *env, japic_handle_t object,
                                  const char *name, size_t name_size,
                                  japic_handle_t value)
{
    size_t offset = offsetof(japic_vtable_t, set_property);
    if (name == NULL || name_size == 0) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    if (!has_api_field(env, offset, sizeof(env->api->set_property)) ||
        env->api->set_property == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->set_property(env, object, name, name_size, value);
}

japic_status_t japic_get_value(japic_env_t *env, japic_handle_t value,
                               japic_value_t *result)
{
    size_t offset = offsetof(japic_vtable_t, get_value);
    if (result == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *result = (japic_value_t){JAPIC_VALUE_UNDEFINED, {0}};
    if (!has_api_field(env, offset, sizeof(env->api->get_value)) ||
        env->api->get_value == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->get_value(env, value, result);
}

japic_status_t japic_define_properties(japic_env_t *env, japic_handle_t object,
                                       const japic_property_def_t *defs,
                                       size_t count)
{
    size_t offset = offsetof(japic_vtable_t, define_properties);
    if (defs == NULL && count != 0) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    if (!has_api_field(env, offset, sizeof(env->api->define_properties)) ||
        env->api->define_properties == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->define_properties(env, object, defs, count);
}

japic_status_t japic_call(japic_env_t *env, japic_handle_t function,
                          japic_handle_t this_value, const japic_handle_t *argv,
                          size_t argc, japic_handle_t *result)
{
    size_t offset = offsetof(japic_vtable_t, call);
    if (result == NULL || (argv == NULL && argc != 0)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *result = JAPIC_INVALID_HANDLE;
    if (!has_api_field(env, offset, sizeof(env->api->call)) ||
        env->api->call == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->call(env, function, this_value, argv, argc, result);
}

japic_status_t japic_attach_external(japic_env_t *env, japic_handle_t object,
                                     void *pointer, void (*finalizer)(void *))
{
    size_t offset = offsetof(japic_vtable_t, attach_external);
    if (pointer == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    if (!has_api_field(env, offset, sizeof(env->api->attach_external)) ||
        env->api->attach_external == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->attach_external(env, object, pointer, finalizer);
}

japic_status_t japic_get_external(japic_env_t *env, japic_handle_t object,
                                  void **pointer)
{
    size_t offset = offsetof(japic_vtable_t, get_external);
    if (pointer == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *pointer = NULL;
    if (!has_api_field(env, offset, sizeof(env->api->get_external)) ||
        env->api->get_external == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->get_external(env, object, pointer);
}

japic_status_t japic_throw_error(japic_env_t *env, const uint8_t *message,
                                 size_t message_size)
{
    size_t offset = offsetof(japic_vtable_t, throw_error);
    if (message == NULL && message_size != 0) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    if (!has_api_field(env, offset, sizeof(env->api->throw_error)) ||
        env->api->throw_error == NULL) {
        return JAPIC_ERR_UNSUPPORTED;
    }
    return env->api->throw_error(env, message, message_size);
}
