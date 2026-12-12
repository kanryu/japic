#include "japic.h"

static japic_status_t minimal_initialize(japic_env_t *env,
                                         japic_handle_t *exports)
{
    if (env == NULL || exports == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    *exports = JAPIC_INVALID_HANDLE;
    return JAPIC_OK;
}

static void minimal_shutdown(japic_env_t *env)
{
    (void)env;
}

static const japic_plugin_t minimal_plugin = {
    JAPIC_ABI_VERSION,
    (uint32_t)sizeof(japic_plugin_t),
    "japic-minimal",
    sizeof("japic-minimal") - 1u,
    minimal_initialize,
    minimal_shutdown
};

JAPIC_PLUGIN_EXPORT const japic_plugin_t *japic_plugin_entry(void)
{
    return &minimal_plugin;
}
