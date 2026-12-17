#include "japic_cli_common.h"
#include "japic_quickjs_cli.h"
#include "japic_quickjs.h"
#include "japic_std_modules.h"

#include <string.h>

static japic_status_t eval_source(void *state, const char *source, size_t size)
{
    japic_quickjs_cli_state_t *cli = (japic_quickjs_cli_state_t *)state;
    return japic_quickjs_eval_module_n(&cli->engine, source, size);
}

static void shutdown_engine(void *state)
{
    japic_quickjs_cli_state_t *cli = (japic_quickjs_cli_state_t *)state;
    size_t i;
    for (i = cli->plugin_count; i > 0u; --i) {
        japic_plugin_handle_t *loaded = &cli->plugins[i - 1u];
        if (loaded->plugin != NULL && loaded->plugin->shutdown != NULL)
            (void)japic_plugin_shutdown(loaded->plugin, &cli->engine.env);
        japic_plugin_unload(loaded);
    }
    japic_quickjs_shutdown(&cli->engine);
}

static japic_status_t configure_engine(
    void *state, const japic_permissions_t *permissions)
{
    japic_quickjs_cli_state_t *cli = (japic_quickjs_cli_state_t *)state;
    cli->engine.env.permissions = permissions;
    return JAPIC_OK;
}

static japic_status_t bundle_engine(void *state, const char *name)
{
    japic_quickjs_cli_state_t *cli = (japic_quickjs_cli_state_t *)state;
    japic_quickjs_t *instance = &cli->engine;
    const japic_plugin_t *plugin = NULL;
    const char *global = NULL;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;

#if defined(JAPIC_CLI_HAS_STD_FS)
    if (strcmp(name, "std/fs") == 0) {
        plugin = japic_std_fs_plugin(); global = "japicStdFs";
    }
#endif
#if defined(JAPIC_CLI_HAS_STD_PATH)
    if (strcmp(name, "std/path") == 0) {
        plugin = japic_std_path_plugin(); global = "japicStdPath";
    }
#endif
#if defined(JAPIC_CLI_HAS_STD_NET)
    if (strcmp(name, "std/net") == 0) {
        plugin = japic_std_net_plugin(); global = "japicStdNet";
    }
#endif
#if defined(JAPIC_CLI_HAS_STD_ENV)
    if (strcmp(name, "std/env") == 0) {
        plugin = japic_std_env_plugin(); global = "japicStdEnv";
    }
#endif
#if defined(JAPIC_CLI_HAS_STD_BASE64)
    if (strcmp(name, "std/base64") == 0) {
        plugin = japic_std_base64_plugin(); global = "japicStdBase64";
    }
#endif
#if defined(JAPIC_CLI_HAS_STD_PROCESS)
    if (strcmp(name, "std/process") == 0) {
        plugin = japic_std_process_plugin(); global = "japicStdProcess";
    }
#endif
#if defined(JAPIC_CLI_HAS_STD_TIME)
    if (strcmp(name, "std/time") == 0) {
        plugin = japic_std_time_plugin(); global = "japicStdTime";
    }
#endif
#if defined(JAPIC_CLI_HAS_STD_ENCODING)
    if (strcmp(name, "std/encoding") == 0) {
        plugin = japic_std_encoding_plugin(); global = "japicStdEncoding";
    }
#endif
    if (plugin == NULL || plugin->initialize == NULL || global == NULL)
        return JAPIC_ERR_UNSUPPORTED;
    if (plugin->initialize(&instance->env, &exports) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    return japic_quickjs_publish_global(instance, global, exports);
}

static japic_status_t plugin_engine(void *state, const char *path)
{
    japic_quickjs_cli_state_t *cli = (japic_quickjs_cli_state_t *)state;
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
        japic_quickjs_publish_global(&cli->engine, "japicPlugins",
                                     cli->plugins_object) != JAPIC_OK) {
        if (plugin->shutdown != NULL)
            (void)japic_plugin_shutdown(plugin, &cli->engine.env);
        japic_plugin_unload(loaded);
        memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    if (japic_quickjs_publish_global(&cli->engine, "japicPlugin", exports) != JAPIC_OK) {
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
    japic_quickjs_cli_state_t cli = {0};
    japic_cli_engine_t engine;
    cli.plugins_object = JAPIC_INVALID_HANDLE;
    if (japic_quickjs_init(&cli.engine) != JAPIC_OK) return 1;
    engine.state = &cli;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = bundle_engine;
    engine.plugin = plugin_engine;
    return japic_cli_main(argc, argv, &engine);
}
