#include "japic_cli_common.h"
#include "japic_loader.h"
#include "japic_std_modules.h"
#include "japic_xs.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    japic_xs_t engine;
    japic_plugin_handle_t plugins[16];
    size_t plugin_count;
    japic_handle_t plugins_object;
} japic_xs_cli_state_t;

static japic_status_t eval_source(void *data, const char *source, size_t size)
{
    japic_xs_cli_state_t *state = (japic_xs_cli_state_t *)data;
    uint8_t *result = NULL;
    size_t result_size = 0;
    japic_status_t status = japic_xs_eval(&state->engine,
                                          JAPIC_INVALID_HANDLE, source, size,
                                          &result, &result_size);
    free(result);
    return status;
}

static japic_status_t configure_engine(
    void *data, const japic_permissions_t *permissions)
{
    japic_xs_cli_state_t *state = (japic_xs_cli_state_t *)data;
    state->engine.env.permissions = permissions;
    return JAPIC_OK;
}

static japic_status_t bundle_engine(void *data, const char *name)
{
    japic_xs_cli_state_t *state = (japic_xs_cli_state_t *)data;
    const japic_plugin_t *plugin = NULL;
    const char *global = NULL;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
#define JAPIC_XS_BUNDLE(path, symbol, export_name) \
    if (strcmp(name, path) == 0) { plugin = symbol(); global = export_name; }
#if defined(JAPIC_CLI_HAS_STD_FS)
    JAPIC_XS_BUNDLE("std/fs", japic_std_fs_plugin, "japicStdFs")
#endif
#if defined(JAPIC_CLI_HAS_STD_PATH)
    JAPIC_XS_BUNDLE("std/path", japic_std_path_plugin, "japicStdPath")
#endif
#if defined(JAPIC_CLI_HAS_STD_NET)
    JAPIC_XS_BUNDLE("std/net", japic_std_net_plugin, "japicStdNet")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENV)
    JAPIC_XS_BUNDLE("std/env", japic_std_env_plugin, "japicStdEnv")
#endif
#if defined(JAPIC_CLI_HAS_STD_BASE64)
    JAPIC_XS_BUNDLE("std/base64", japic_std_base64_plugin, "japicStdBase64")
#endif
#if defined(JAPIC_CLI_HAS_STD_PROCESS)
    JAPIC_XS_BUNDLE("std/process", japic_std_process_plugin, "japicStdProcess")
#endif
#if defined(JAPIC_CLI_HAS_STD_TIME)
    JAPIC_XS_BUNDLE("std/time", japic_std_time_plugin, "japicStdTime")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENCODING)
    JAPIC_XS_BUNDLE("std/encoding", japic_std_encoding_plugin, "japicStdEncoding")
#endif
#undef JAPIC_XS_BUNDLE
    if (!plugin || !plugin->initialize)
        return JAPIC_ERR_UNSUPPORTED;
    if (plugin->initialize(&state->engine.env, &exports) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    return japic_xs_publish_global(&state->engine, global, exports);
}

static japic_status_t plugin_engine(void *data, const char *path)
{
    japic_xs_cli_state_t *state = (japic_xs_cli_state_t *)data;
    japic_plugin_handle_t *loaded;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    if (state->plugin_count >= sizeof(state->plugins) / sizeof(state->plugins[0]))
        return JAPIC_ERR_OUT_OF_MEMORY;
    loaded = &state->plugins[state->plugin_count];
    memset(loaded, 0, sizeof(*loaded));
    if (japic_plugin_load(path, loaded) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    if (!loaded->plugin || !loaded->plugin->initialize ||
        loaded->plugin->initialize(&state->engine.env, &exports) != JAPIC_OK) {
        japic_plugin_unload(loaded);
        memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    if (state->plugins_object == JAPIC_INVALID_HANDLE &&
        japic_create_object(&state->engine.env, &state->plugins_object) != JAPIC_OK) {
        if (loaded->plugin->shutdown)
            (void)japic_plugin_shutdown(loaded->plugin, &state->engine.env);
        japic_plugin_unload(loaded);
        memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    if (japic_set_property(&state->engine.env, state->plugins_object,
                           loaded->plugin->name, loaded->plugin->name_size,
                           exports) != JAPIC_OK ||
        japic_xs_publish_global(&state->engine, "japicPlugins",
                                state->plugins_object) != JAPIC_OK ||
        japic_xs_publish_global(&state->engine, "japicPlugin", exports) != JAPIC_OK) {
        if (loaded->plugin->shutdown)
            (void)japic_plugin_shutdown(loaded->plugin, &state->engine.env);
        japic_plugin_unload(loaded);
        memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    ++state->plugin_count;
    return JAPIC_OK;
}

static void shutdown_engine(void *data)
{
    japic_xs_cli_state_t *state = (japic_xs_cli_state_t *)data;
    for (size_t i = state->plugin_count; i > 0u; --i) {
        japic_plugin_handle_t *loaded = &state->plugins[i - 1u];
        if (loaded->plugin && loaded->plugin->shutdown)
            (void)japic_plugin_shutdown(loaded->plugin, &state->engine.env);
        japic_plugin_unload(loaded);
    }
    japic_xs_shutdown(&state->engine);
}

int main(int argc, char **argv)
{
    japic_xs_cli_state_t state;
    japic_cli_engine_t engine;
    memset(&state, 0, sizeof(state));
    state.plugins_object = JAPIC_INVALID_HANDLE;
    if (japic_xs_init(&state.engine) != JAPIC_OK)
        return 1;
    engine.state = &state;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = bundle_engine;
    engine.plugin = plugin_engine;
    return japic_cli_main(argc, argv, &engine);
}
