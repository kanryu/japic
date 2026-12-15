#include "japic.h"

#include <stdlib.h>
#include <string.h>

static japic_status_t env_error(japic_env_t *env, const char *message)
{
    (void)japic_throw_error(env, (const uint8_t *)message, strlen(message));
    return JAPIC_ERR_ENGINE;
}

static japic_status_t env_key(japic_env_t *env, const japic_handle_t *argv,
                              size_t argc, char **key)
{
    japic_value_t value;
    if (env == NULL || argv == NULL || argc != 1 || key == NULL)
        return env_error(env, "environment method expects one key argument");
    if (japic_get_value(env, argv[0], &value) != JAPIC_OK ||
        value.type != JAPIC_VALUE_STRING || value.as.string.data == NULL ||
        memchr(value.as.string.data, '\0', value.as.string.size) != NULL)
        return env_error(env, "environment key must be a NUL-free string");
    *key = (char *)malloc(value.as.string.size + 1u);
    if (*key == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(*key, value.as.string.data, value.as.string.size);
    (*key)[value.as.string.size] = '\0';
    return JAPIC_OK;
}

static japic_status_t env_get(japic_env_t *env, japic_handle_t this_value,
                              const japic_handle_t *argv, size_t argc,
                              japic_handle_t *result, void *user_data)
{
    char *key = NULL;
    const char *value;
    japic_status_t status;
    (void)this_value;
    (void)user_data;
    if (result == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    status = env_key(env, argv, argc, &key);
    if (status != JAPIC_OK) return status;
    value = getenv(key);
    free(key);
    if (value == NULL) {
        *result = JAPIC_INVALID_HANDLE;
        return JAPIC_OK;
    }
    return japic_create_string(env, (const uint8_t *)value, strlen(value), result);
}

static japic_status_t env_has(japic_env_t *env, japic_handle_t this_value,
                              const japic_handle_t *argv, size_t argc,
                              japic_handle_t *result, void *user_data)
{
    char *key = NULL;
    japic_status_t status;
    (void)this_value;
    (void)user_data;
    status = env_key(env, argv, argc, &key);
    if (status != JAPIC_OK) return status;
    status = japic_create_boolean(env, getenv(key) != NULL, result);
    free(key);
    return status;
}

static japic_status_t env_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"get", sizeof("get") - 1u, env_get, NULL},
        {"has", sizeof("has") - 1u, env_has, NULL}
    };
    if (env == NULL || exports == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (japic_create_object(env, exports) != JAPIC_OK)
        return JAPIC_ERR_OUT_OF_MEMORY;
    return japic_define_properties(env, *exports, definitions, 2u);
}

static const japic_plugin_t env_plugin = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_plugin_t),
    "japic-std-env", sizeof("japic-std-env") - 1u,
    env_initialize, NULL
};

const japic_plugin_t *japic_std_env_plugin(void)
{
    return &env_plugin;
}
