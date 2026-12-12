#include "japic.h"

#include <string.h>
#include <stddef.h>

japic_status_t japic_direct_init_with_permissions(
    japic_env_t *env,
    const japic_vtable_t *api,
    const japic_permissions_t *permissions)
{
    if (env == NULL || api == NULL || api->abi_version != JAPIC_ABI_VERSION ||
        api->struct_size < sizeof(uint32_t) * 2) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }

    memset(env, 0, sizeof(*env));
    env->abi_version = JAPIC_ABI_VERSION;
    env->struct_size = (uint32_t)sizeof(*env);
    env->api = api;
    env->permissions = permissions;
    return JAPIC_OK;
}

japic_status_t japic_direct_init(japic_env_t *env, const japic_vtable_t *api)
{
    return japic_direct_init_with_permissions(env, api, NULL);
}

void japic_direct_shutdown(japic_env_t *env)
{
    if (env != NULL) {
        env->api = NULL;
        env->engine_data = NULL;
        env->backend_data = NULL;
        env->permissions = NULL;
    }
}

japic_status_t japic_plugin_validate(const japic_plugin_t *plugin)
{
    size_t required_size = offsetof(japic_plugin_t, initialize) +
                           sizeof(plugin->initialize);

    if (plugin == NULL || plugin->abi_version != JAPIC_ABI_VERSION ||
        plugin->struct_size < required_size || plugin->name == NULL ||
        plugin->name_size == 0 || plugin->initialize == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    return JAPIC_OK;
}

japic_status_t japic_plugin_shutdown(const japic_plugin_t *plugin,
                                     japic_env_t *env)
{
    size_t shutdown_end = offsetof(japic_plugin_t, shutdown) +
                          sizeof(plugin->shutdown);
    if (plugin == NULL || env == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (!japic_has_field(plugin->struct_size, shutdown_end) ||
        plugin->shutdown == NULL) {
        return JAPIC_OK;
    }
    plugin->shutdown(env);
    return JAPIC_OK;
}
