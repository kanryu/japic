#include "japic_cli_common.h"
#include "japic_duktape.h"
#include "japic_loader.h"
#include "japic_std_modules.h"

#include <string.h>

typedef struct {
    japic_duktape_t engine;
    japic_plugin_handle_t plugins[16];
    size_t plugin_count;
    japic_handle_t plugins_object;
} duktape_cli_state_t;

static japic_status_t eval_source(void *state, const char *source, size_t size)
{
    int result = 0;
    (void)size;
    duktape_cli_state_t *cli = (duktape_cli_state_t *)state;
    return japic_duktape_eval_bool(&cli->engine, source, &result);
}

static void shutdown_engine(void *state)
{
    duktape_cli_state_t *cli = (duktape_cli_state_t *)state;
    size_t i;
    for (i = cli->plugin_count; i > 0u; --i) {
        japic_plugin_handle_t *loaded = &cli->plugins[i - 1u];
        if (loaded->plugin != NULL && loaded->plugin->shutdown != NULL)
            (void)japic_plugin_shutdown(loaded->plugin, &cli->engine.env);
        japic_plugin_unload(loaded);
    }
    japic_duktape_shutdown(&cli->engine);
}

static japic_status_t configure_engine(
    void *state, const japic_permissions_t *permissions)
{
    ((duktape_cli_state_t *)state)->engine.env.permissions = permissions;
    return JAPIC_OK;
}

static japic_status_t bundle_engine(void *state, const char *name)
{
    duktape_cli_state_t *cli = (duktape_cli_state_t *)state;
    japic_duktape_t *instance = &cli->engine;
    const japic_plugin_t *plugin = NULL;
    const char *global = NULL;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
#define JAPIC_DUKTAPE_BUNDLE(path, symbol, export_name) \
    if (strcmp(name, path) == 0) { plugin = symbol(); global = export_name; }
#if defined(JAPIC_CLI_HAS_STD_FS)
    JAPIC_DUKTAPE_BUNDLE("std/fs", japic_std_fs_plugin, "japicStdFs")
#endif
#if defined(JAPIC_CLI_HAS_STD_PATH)
    JAPIC_DUKTAPE_BUNDLE("std/path", japic_std_path_plugin, "japicStdPath")
#endif
#if defined(JAPIC_CLI_HAS_STD_NET)
    JAPIC_DUKTAPE_BUNDLE("std/net", japic_std_net_plugin, "japicStdNet")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENV)
    JAPIC_DUKTAPE_BUNDLE("std/env", japic_std_env_plugin, "japicStdEnv")
#endif
#if defined(JAPIC_CLI_HAS_STD_BASE64)
    JAPIC_DUKTAPE_BUNDLE("std/base64", japic_std_base64_plugin, "japicStdBase64")
#endif
#if defined(JAPIC_CLI_HAS_STD_PROCESS)
    JAPIC_DUKTAPE_BUNDLE("std/process", japic_std_process_plugin, "japicStdProcess")
#endif
#if defined(JAPIC_CLI_HAS_STD_TIME)
    JAPIC_DUKTAPE_BUNDLE("std/time", japic_std_time_plugin, "japicStdTime")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENCODING)
    JAPIC_DUKTAPE_BUNDLE("std/encoding", japic_std_encoding_plugin, "japicStdEncoding")
#endif
#undef JAPIC_DUKTAPE_BUNDLE
    if (plugin == NULL || plugin->initialize == NULL)
        return JAPIC_ERR_UNSUPPORTED;
    if (plugin->initialize(&instance->env, &exports) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    return japic_duktape_publish_global(instance, global, exports);
}

static japic_status_t plugin_engine(void *state, const char *path)
{
    duktape_cli_state_t *cli = (duktape_cli_state_t *)state;
    japic_plugin_handle_t *loaded;
    const japic_plugin_t *plugin;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    if (cli->plugin_count >= sizeof(cli->plugins) / sizeof(cli->plugins[0]))
        return JAPIC_ERR_OUT_OF_MEMORY;
    loaded = &cli->plugins[cli->plugin_count];
    memset(loaded, 0, sizeof(*loaded));
    if (japic_plugin_load(path, loaded) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    plugin = japic_plugin_loaded(loaded);
    if (plugin == NULL || plugin->initialize == NULL ||
        plugin->initialize(&cli->engine.env, &exports) != JAPIC_OK) {
        japic_plugin_unload(loaded);
        memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    if (cli->plugins_object == JAPIC_INVALID_HANDLE &&
        japic_create_object(&cli->engine.env, &cli->plugins_object) != JAPIC_OK) {
        if (plugin->shutdown != NULL)
            (void)japic_plugin_shutdown(plugin, &cli->engine.env);
        japic_plugin_unload(loaded);
        memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    if (japic_set_property(&cli->engine.env, cli->plugins_object,
                           plugin->name, plugin->name_size, exports) != JAPIC_OK ||
        japic_duktape_publish_global(&cli->engine, "japicPlugins",
                                     cli->plugins_object) != JAPIC_OK ||
        japic_duktape_publish_global(&cli->engine, "japicPlugin", exports) != JAPIC_OK) {
        if (plugin->shutdown != NULL)
            (void)japic_plugin_shutdown(plugin, &cli->engine.env);
        japic_plugin_unload(loaded);
        memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    ++cli->plugin_count;
    return JAPIC_OK;
}

int main(int argc, char **argv)
{
    duktape_cli_state_t cli = {0};
    japic_cli_engine_t engine;
    cli.plugins_object = JAPIC_INVALID_HANDLE;
    if (japic_duktape_init(&cli.engine) != JAPIC_OK) return 1;
    engine.state = &cli;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = bundle_engine;
    engine.plugin = plugin_engine;
    return japic_cli_main(argc, argv, &engine);
}
