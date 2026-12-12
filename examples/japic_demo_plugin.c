#include "japic.h"

#include <string.h>

#if defined(_WIN32)
#  include <windows.h>
#else
extern char **environ;
#endif

static japic_status_t demo_hello(japic_env_t *env, japic_handle_t this_value,
                                 const japic_handle_t *argv, size_t argc,
                                 japic_handle_t *result, void *user_data)
{
    static const uint8_t text[] = "ok";
    (void)this_value;
    (void)argv;
    (void)argc;
    (void)user_data;
    return japic_create_string(env, text, sizeof(text) - 1u, result);
}

static japic_status_t add_environment_entry(japic_env_t *env,
                                            japic_handle_t object,
                                            const char *entry)
{
    const char *separator;
    japic_handle_t value;
    if (entry == NULL || entry[0] == '\0' || entry[0] == '=') {
        return JAPIC_OK;
    }
    separator = strchr(entry, '=');
    if (separator == NULL || separator == entry) {
        return JAPIC_OK;
    }
    if (japic_create_string(env, (const uint8_t *)(separator + 1),
                            strlen(separator + 1), &value) != JAPIC_OK) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    return japic_set_property(env, object, entry,
                              (size_t)(separator - entry), value);
}

static japic_status_t demo_get_env(japic_env_t *env, japic_handle_t this_value,
                                   const japic_handle_t *argv, size_t argc,
                                   japic_handle_t *result, void *user_data)
{
    japic_handle_t object;
    japic_handle_scope_t *scope = NULL;
    japic_status_t status = JAPIC_OK;
    (void)this_value;
    (void)argv;
    (void)argc;
    (void)user_data;

    if (japic_create_object(env, &object) != JAPIC_OK) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    if (japic_begin_scope(env, &scope) != JAPIC_OK) {
        return JAPIC_ERR_ENGINE;
    }
#if defined(_WIN32)
    {
        LPCH block = GetEnvironmentStringsA();
        LPCH cursor;
        if (block == NULL) {
            japic_end_scope(env, scope);
            return JAPIC_ERR_ENGINE;
        }
        for (cursor = block; *cursor != '\0'; cursor += strlen(cursor) + 1) {
            status = add_environment_entry(env, object, cursor);
            if (status != JAPIC_OK) {
                break;
            }
        }
        FreeEnvironmentStringsA(block);
    }
#else
    {
        char **entry;
        for (entry = environ; entry != NULL && *entry != NULL; ++entry) {
            status = add_environment_entry(env, object, *entry);
            if (status != JAPIC_OK) {
                break;
            }
        }
    }
#endif
    japic_end_scope(env, scope);
    if (status == JAPIC_OK) {
        *result = object;
    }
    return status;
}

static japic_status_t demo_undefined(japic_env_t *env, japic_handle_t this_value,
                                     const japic_handle_t *argv, size_t argc,
                                     japic_handle_t *result, void *user_data)
{
    (void)env;
    (void)this_value;
    (void)argv;
    (void)argc;
    (void)user_data;
    *result = JAPIC_INVALID_HANDLE;
    return JAPIC_OK;
}

static japic_status_t demo_error(japic_env_t *env, japic_handle_t this_value,
                                 const japic_handle_t *argv, size_t argc,
                                 japic_handle_t *result, void *user_data)
{
    static const uint8_t message[] = "demo failure";
    (void)this_value;
    (void)argv;
    (void)argc;
    (void)result;
    (void)user_data;
    return japic_throw_error(env, message, sizeof(message) - 1u);
}

static int demo_external_finalized;

static void demo_external_finalizer(void *pointer)
{
    (void)pointer;
    ++demo_external_finalized;
}

int japic_demo_external_finalizer_count(void)
{
    return demo_external_finalized;
}

static japic_status_t demo_external_object(
    japic_env_t *env, japic_handle_t this_value, const japic_handle_t *argv,
    size_t argc, japic_handle_t *result, void *user_data)
{
    static int external_value;
    (void)this_value;
    (void)argv;
    (void)argc;
    (void)user_data;
    if (japic_create_object(env, result) != JAPIC_OK) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    if (japic_attach_external(env, *result, &external_value,
                              demo_external_finalizer) != JAPIC_OK) {
        return JAPIC_ERR_ENGINE;
    }
    {
        void *attached = NULL;
        if (japic_get_external(env, *result, &attached) != JAPIC_OK ||
            attached != &external_value) {
            return JAPIC_ERR_ENGINE;
        }
    }
    return JAPIC_OK;
}

static japic_status_t demo_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"hello", sizeof("hello") - 1u, demo_hello, NULL},
        {"getEnv", sizeof("getEnv") - 1u, demo_get_env, NULL},
        {"undefinedValue", sizeof("undefinedValue") - 1u, demo_undefined, NULL},
        {"throwError", sizeof("throwError") - 1u, demo_error, NULL},
        {"externalObject", sizeof("externalObject") - 1u,
         demo_external_object, NULL}
    };
    if (env == NULL || exports == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    if (japic_create_object(env, exports) != JAPIC_OK) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    return japic_define_properties(env, *exports, definitions,
                                   sizeof(definitions) / sizeof(definitions[0]));
}

static void demo_shutdown(japic_env_t *env)
{
    (void)env;
}

static const japic_plugin_t demo_plugin = {
    JAPIC_ABI_VERSION,
    (uint32_t)sizeof(japic_plugin_t),
    "japic-demo",
    sizeof("japic-demo") - 1u,
    demo_initialize,
    demo_shutdown
};

const japic_plugin_t *japic_demo_plugin(void)
{
    return &demo_plugin;
}

JAPIC_PLUGIN_EXPORT const japic_plugin_t *japic_plugin_entry(void)
{
    return japic_demo_plugin();
}
