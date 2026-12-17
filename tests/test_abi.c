#include "japic.h"
#include "japic_permissions.h"

#include <assert.h>
#include <stddef.h>

static void test_direct_lifecycle(void)
{
    japic_env_t env;
    japic_vtable_t api = {0};

    api.abi_version = JAPIC_ABI_VERSION;
    api.struct_size = (uint32_t)sizeof(api);

    assert(japic_direct_init(&env, &api) == JAPIC_OK);
    assert(env.abi_version == JAPIC_ABI_VERSION);
    assert(env.api == &api);
    assert(JAPIC_INVALID_HANDLE == 0);

    japic_direct_shutdown(&env);
    assert(env.api == NULL);
}

static void test_invalid_version(void)
{
    japic_env_t env;
    japic_vtable_t api = {0};

    api.abi_version = JAPIC_ABI_VERSION + 1u;
    api.struct_size = (uint32_t)sizeof(api);
    assert(japic_direct_init(&env, &api) == JAPIC_ERR_INVALID_ARGUMENT);
}

static void test_permissions_are_bound_to_environment(void)
{
    japic_env_t env;
    japic_vtable_t api = {0};
    japic_permissions_t permissions;

    api.abi_version = JAPIC_ABI_VERSION;
    api.struct_size = (uint32_t)sizeof(api);
    japic_permissions_init(&permissions);

    assert(japic_direct_init_with_permissions(&env, &api, &permissions) == JAPIC_OK);
    assert(env.permissions == &permissions);
    japic_direct_shutdown(&env);
    assert(env.permissions == NULL);
}

static japic_status_t test_plugin_initialize(japic_env_t *env,
                                             japic_handle_t *exports)
{
    (void)env;
    (void)exports;
    return JAPIC_OK;
}

static void test_plugin_validation(void)
{
    japic_plugin_t plugin = {0};
    plugin.abi_version = JAPIC_ABI_VERSION;
    plugin.struct_size = (uint32_t)sizeof(plugin);
    plugin.name = "test";
    plugin.name_size = 4;
    plugin.initialize = test_plugin_initialize;
    assert(japic_plugin_validate(&plugin) == JAPIC_OK);

    plugin.struct_size = (uint32_t)offsetof(japic_plugin_t, initialize);
    assert(japic_plugin_validate(&plugin) == JAPIC_ERR_INVALID_ARGUMENT);
    plugin.struct_size = (uint32_t)sizeof(plugin);
    plugin.initialize = NULL;
    assert(japic_plugin_validate(&plugin) == JAPIC_ERR_INVALID_ARGUMENT);

    plugin.initialize = test_plugin_initialize;
    plugin.shutdown = NULL;
    {
        japic_env_t env = {0};
        assert(japic_plugin_shutdown(&plugin, &env) == JAPIC_OK);
    }
}

static japic_status_t mock_begin_scope(japic_env_t *env,
                                       japic_handle_scope_t **scope)
{
    (void)env;
    *scope = (japic_handle_scope_t *)(uintptr_t)1;
    return JAPIC_OK;
}

static void mock_end_scope(japic_env_t *env, japic_handle_scope_t *scope)
{
    (void)env;
    (void)scope;
}

static void test_scope_dispatch(void)
{
    japic_env_t env;
    japic_vtable_t api = {0};
    japic_handle_scope_t *scope = NULL;
    api.abi_version = JAPIC_ABI_VERSION;
    api.struct_size = (uint32_t)sizeof(api);
    api.begin_scope = mock_begin_scope;
    api.end_scope = mock_end_scope;

    assert(japic_direct_init(&env, &api) == JAPIC_OK);
    assert(japic_begin_scope(&env, &scope) == JAPIC_OK);
    assert(scope != NULL);
    assert(japic_end_scope(&env, scope) == JAPIC_OK);
    scope = NULL;
    assert(japic_end_scope(&env, scope) == JAPIC_ERR_INVALID_ARGUMENT);
}

static japic_status_t mock_create_object(japic_env_t *env, japic_handle_t *result)
{
    (void)env;
    *result = 42;
    return JAPIC_OK;
}

static japic_status_t mock_create_string(japic_env_t *env, const uint8_t *data,
                                         size_t size, japic_handle_t *result)
{
    (void)env;
    (void)data;
    *result = (japic_handle_t)size;
    return JAPIC_OK;
}

static japic_status_t mock_create_boolean(japic_env_t *env, int value,
                                          japic_handle_t *result)
{
    (void)env;
    *result = value ? 1 : 0;
    return JAPIC_OK;
}

static japic_status_t mock_create_number(japic_env_t *env, double value,
                                         japic_handle_t *result)
{
    (void)env;
    *result = (japic_handle_t)value;
    return JAPIC_OK;
}

static japic_status_t mock_create_integer(japic_env_t *env, int64_t value,
                                          japic_handle_t *result)
{
    (void)env;
    *result = (japic_handle_t)value;
    return JAPIC_OK;
}

static japic_status_t mock_create_bytes(japic_env_t *env, const uint8_t *data,
                                        size_t size, japic_handle_t *result)
{
    (void)env;
    (void)data;
    *result = (japic_handle_t)size;
    return JAPIC_OK;
}

static japic_status_t mock_create_promise(japic_env_t *env,
                                          japic_handle_t *promise,
                                          japic_handle_t *resolve,
                                          japic_handle_t *reject)
{
    (void)env;
    *promise = 10;
    *resolve = 11;
    *reject = 12;
    return JAPIC_OK;
}

static japic_status_t mock_promise_settle(japic_env_t *env,
                                          japic_handle_t resolver,
                                          japic_handle_t value)
{
    (void)env;
    return resolver != JAPIC_INVALID_HANDLE && value != JAPIC_INVALID_HANDLE
               ? JAPIC_OK
               : JAPIC_ERR_INVALID_ARGUMENT;
}

static japic_status_t mock_set_property(japic_env_t *env, japic_handle_t object,
                                        const char *name, size_t name_size,
                                        japic_handle_t value)
{
    (void)env;
    (void)object;
    (void)name;
    (void)name_size;
    (void)value;
    return JAPIC_OK;
}

static japic_status_t mock_throw_error(japic_env_t *env, const uint8_t *message,
                                       size_t message_size)
{
    (void)env;
    (void)message;
    (void)message_size;
    return JAPIC_OK;
}

static void test_old_vtable_is_forward_compatible(void)
{
    japic_env_t env;
    japic_vtable_t api = {0};
    japic_handle_t result = 99;

    api.abi_version = JAPIC_ABI_VERSION;
    api.struct_size = (uint32_t)offsetof(japic_vtable_t, create_boolean);
    api.create_boolean = mock_create_boolean;

    assert(japic_direct_init(&env, &api) == JAPIC_OK);
    assert(japic_create_boolean(&env, 1, &result) == JAPIC_ERR_UNSUPPORTED);
    assert(result == JAPIC_INVALID_HANDLE);
    japic_direct_shutdown(&env);
}

static void test_value_dispatch(void)
{
    japic_env_t env;
    japic_vtable_t api = {0};
    japic_handle_t object = JAPIC_INVALID_HANDLE;
    japic_handle_t string = JAPIC_INVALID_HANDLE;
    const uint8_t text[] = {'o', 'k'};

    api.abi_version = JAPIC_ABI_VERSION;
    api.struct_size = (uint32_t)sizeof(api);
    api.create_object = mock_create_object;
    api.create_string = mock_create_string;
    api.create_boolean = mock_create_boolean;
    api.create_number = mock_create_number;
    api.create_integer = mock_create_integer;
    api.create_bytes = mock_create_bytes;
    api.create_promise = mock_create_promise;
    api.promise_resolve = mock_promise_settle;
    api.promise_reject = mock_promise_settle;
    api.set_property = mock_set_property;
    api.throw_error = mock_throw_error;
    assert(japic_direct_init(&env, &api) == JAPIC_OK);
    assert(japic_create_object(&env, &object) == JAPIC_OK && object == 42);
    assert(japic_create_string(&env, text, sizeof(text), &string) == JAPIC_OK && string == 2);
    assert(japic_create_boolean(&env, 1, &string) == JAPIC_OK && string == 1);
    assert(japic_create_number(&env, 42.0, &string) == JAPIC_OK && string == 42);
    assert(japic_create_integer(&env, 43, &string) == JAPIC_OK && string == 43);
    assert(japic_create_bytes(&env, text, sizeof(text), &string) == JAPIC_OK && string == 2);
    {
        japic_handle_t promise, resolve, reject;
        assert(japic_create_promise(&env, &promise, &resolve, &reject) == JAPIC_OK);
        assert(japic_promise_resolve(&env, resolve, string) == JAPIC_OK);
        assert(japic_promise_reject(&env, reject, string) == JAPIC_OK);
    }
    assert(japic_set_property(&env, object, "x", 1, string) == JAPIC_OK);
    assert(japic_throw_error(&env, text, sizeof(text)) == JAPIC_OK);
    assert(japic_create_string(&env, NULL, 1, &string) == JAPIC_ERR_INVALID_ARGUMENT);
}

static japic_status_t mock_get_value(japic_env_t *env, japic_handle_t value,
                                     japic_value_t *result)
{
    (void)env;
    result->type = JAPIC_VALUE_NUMBER;
    result->as.number = (double)value;
    return JAPIC_OK;
}

static japic_status_t mock_define_properties(japic_env_t *env,
                                             japic_handle_t object,
                                             const japic_property_def_t *defs,
                                             size_t count)
{
    (void)env;
    (void)object;
    (void)defs;
    (void)count;
    return JAPIC_OK;
}

static japic_status_t mock_call(japic_env_t *env, japic_handle_t function,
                                japic_handle_t this_value,
                                const japic_handle_t *argv, size_t argc,
                                japic_handle_t *result)
{
    (void)env;
    (void)function;
    (void)this_value;
    (void)argv;
    *result = (japic_handle_t)argc;
    return JAPIC_OK;
}

static japic_status_t mock_attach_external(japic_env_t *env,
                                           japic_handle_t object, void *pointer,
                                           void (*finalizer)(void *))
{
    (void)env;
    (void)object;
    (void)pointer;
    (void)finalizer;
    return JAPIC_OK;
}

static void test_advanced_dispatch(void)
{
    japic_env_t env;
    japic_vtable_t api = {0};
    japic_value_t value;
    japic_handle_t result = JAPIC_INVALID_HANDLE;
    japic_handle_t argv[2] = {1, 2};
    int external = 7;

    api.abi_version = JAPIC_ABI_VERSION;
    api.struct_size = (uint32_t)sizeof(api);
    api.get_value = mock_get_value;
    api.define_properties = mock_define_properties;
    api.call = mock_call;
    api.attach_external = mock_attach_external;
    assert(japic_direct_init(&env, &api) == JAPIC_OK);
    assert(japic_get_value(&env, 9, &value) == JAPIC_OK);
    assert(value.type == JAPIC_VALUE_NUMBER && value.as.number == 9.0);
    assert(japic_define_properties(&env, 1, NULL, 0) == JAPIC_OK);
    assert(japic_call(&env, 1, 0, argv, 2, &result) == JAPIC_OK && result == 2);
    assert(japic_attach_external(&env, 1, &external, NULL) == JAPIC_OK);
    assert(japic_call(&env, 1, 0, NULL, 1, &result) == JAPIC_ERR_INVALID_ARGUMENT);
}

int main(void)
{
    test_direct_lifecycle();
    test_invalid_version();
    test_permissions_are_bound_to_environment();
    test_plugin_validation();
    test_scope_dispatch();
    test_old_vtable_is_forward_compatible();
    test_value_dispatch();
    test_advanced_dispatch();
    return 0;
}
