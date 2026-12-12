#include "japic.h"

#include <stdlib.h>
#include <string.h>

static japic_status_t net_check_host(japic_env_t *env, japic_handle_t this_value,
                                      const japic_handle_t *argv, size_t argc,
                                      japic_handle_t *result, void *user_data)
{
    japic_value_t host_value;
    char *host;
    japic_status_t status;
    static const uint8_t allowed[] = "allowed";
    (void)this_value;
    (void)user_data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL) {
        return japic_throw_error(env, (const uint8_t *)"checkHost expects one host argument", sizeof("checkHost expects one host argument") - 1u);
    }
    status = japic_get_value(env, argv[0], &host_value);
    if (status != JAPIC_OK || host_value.type != JAPIC_VALUE_STRING ||
        host_value.as.string.data == NULL ||
        memchr(host_value.as.string.data, '\0', host_value.as.string.size) != NULL) {
        return japic_throw_error(env, (const uint8_t *)"host must be a NUL-free string", sizeof("host must be a NUL-free string") - 1u);
    }
    host = (char *)malloc(host_value.as.string.size + 1u);
    if (host == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(host, host_value.as.string.data, host_value.as.string.size);
    host[host_value.as.string.size] = '\0';
    status = japic_env_check_net(env, host);
    free(host);
    if (status != JAPIC_OK) {
        return japic_throw_error(env, (const uint8_t *)"network permission denied", sizeof("network permission denied") - 1u);
    }
    return japic_create_string(env, allowed, sizeof(allowed) - 1u, result);
}

static japic_status_t net_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"checkHost", sizeof("checkHost") - 1u, net_check_host, NULL}
    };
    if (env == NULL || exports == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (japic_create_object(env, exports) != JAPIC_OK) return JAPIC_ERR_OUT_OF_MEMORY;
    return japic_define_properties(env, *exports, definitions, 1u);
}

static const japic_plugin_t net_plugin = {
    JAPIC_ABI_VERSION,
    (uint32_t)sizeof(japic_plugin_t),
    "japic-net",
    sizeof("japic-net") - 1u,
    net_initialize,
    NULL
};

JAPIC_PLUGIN_EXPORT const japic_plugin_t *japic_plugin_entry(void)
{
    return &net_plugin;
}
