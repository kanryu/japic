#include "japic_cli_common.h"
#include "japic_libjs.h"
#include "japic_loader.h"
#include "japic_std_modules.h"

#include <cstdlib>
#include <cstring>

struct libjs_cli_state_t {
    japic_libjs_t engine{};
    japic_plugin_handle_t plugins[16]{};
    size_t plugin_count = 0;
    japic_handle_t plugins_object = JAPIC_INVALID_HANDLE;
};

static japic_status_t bundle_engine(void *state, const char *name)
{
    libjs_cli_state_t *cli = static_cast<libjs_cli_state_t *>(state);
    japic_libjs_t *instance = &cli->engine;
    const japic_plugin_t *plugin = nullptr;
    const char *global = nullptr;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
#define JAPIC_LIBJS_BUNDLE(path, symbol, export_name) \
    if (std::strcmp(name, path) == 0) { plugin = symbol(); global = export_name; }
#if defined(JAPIC_CLI_HAS_STD_FS)
    JAPIC_LIBJS_BUNDLE("std/fs", japic_std_fs_plugin, "japicStdFs")
#endif
#if defined(JAPIC_CLI_HAS_STD_PATH)
    JAPIC_LIBJS_BUNDLE("std/path", japic_std_path_plugin, "japicStdPath")
#endif
#if defined(JAPIC_CLI_HAS_STD_NET)
    JAPIC_LIBJS_BUNDLE("std/net", japic_std_net_plugin, "japicStdNet")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENV)
    JAPIC_LIBJS_BUNDLE("std/env", japic_std_env_plugin, "japicStdEnv")
#endif
#if defined(JAPIC_CLI_HAS_STD_BASE64)
    JAPIC_LIBJS_BUNDLE("std/base64", japic_std_base64_plugin, "japicStdBase64")
#endif
#if defined(JAPIC_CLI_HAS_STD_PROCESS)
    JAPIC_LIBJS_BUNDLE("std/process", japic_std_process_plugin, "japicStdProcess")
#endif
#if defined(JAPIC_CLI_HAS_STD_TIME)
    JAPIC_LIBJS_BUNDLE("std/time", japic_std_time_plugin, "japicStdTime")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENCODING)
    JAPIC_LIBJS_BUNDLE("std/encoding", japic_std_encoding_plugin, "japicStdEncoding")
#endif
#undef JAPIC_LIBJS_BUNDLE
    if (plugin == nullptr || plugin->initialize == nullptr)
        return JAPIC_ERR_UNSUPPORTED;
    if (plugin->initialize(&instance->env, &exports) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    return japic_libjs_publish_global(instance, global, exports);
}

static japic_status_t plugin_engine(void *state, const char *path)
{
    libjs_cli_state_t *cli = static_cast<libjs_cli_state_t *>(state);
    japic_plugin_handle_t *loaded;
    const japic_plugin_t *plugin;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    if (cli->plugin_count >= sizeof(cli->plugins) / sizeof(cli->plugins[0]))
        return JAPIC_ERR_OUT_OF_MEMORY;
    loaded = &cli->plugins[cli->plugin_count];
    std::memset(loaded, 0, sizeof(*loaded));
    if (japic_plugin_load(path, loaded) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    plugin = japic_plugin_loaded(loaded);
    if (plugin == nullptr || plugin->initialize == nullptr ||
        plugin->initialize(&cli->engine.env, &exports) != JAPIC_OK) {
        japic_plugin_unload(loaded);
        std::memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    if (cli->plugins_object == JAPIC_INVALID_HANDLE &&
        japic_create_object(&cli->engine.env, &cli->plugins_object) != JAPIC_OK) {
        if (plugin->shutdown != nullptr)
            (void)japic_plugin_shutdown(plugin, &cli->engine.env);
        japic_plugin_unload(loaded);
        std::memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    if (japic_set_property(&cli->engine.env, cli->plugins_object,
                           plugin->name, plugin->name_size, exports) != JAPIC_OK ||
        japic_libjs_publish_global(&cli->engine, "japicPlugins",
                                   cli->plugins_object) != JAPIC_OK ||
        japic_libjs_publish_global(&cli->engine, "japicPlugin", exports) != JAPIC_OK) {
        if (plugin->shutdown != nullptr)
            (void)japic_plugin_shutdown(plugin, &cli->engine.env);
        japic_plugin_unload(loaded);
        std::memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    ++cli->plugin_count;
    return JAPIC_OK;
}

static japic_status_t eval_source(void *state, const char *source, size_t size)
{
    libjs_cli_state_t *cli = static_cast<libjs_cli_state_t *>(state);
    uint8_t *result = nullptr;
    size_t result_size = 0;
    japic_status_t status = japic_libjs_eval(
        &cli->engine, JAPIC_INVALID_HANDLE, source, size,
        &result, &result_size);
    std::free(result);
    return status;
}

static void shutdown_engine(void *state)
{
    libjs_cli_state_t *cli = static_cast<libjs_cli_state_t *>(state);
    for (size_t i = cli->plugin_count; i > 0u; --i) {
        japic_plugin_handle_t *loaded = &cli->plugins[i - 1u];
        if (loaded->plugin != nullptr && loaded->plugin->shutdown != nullptr)
            (void)japic_plugin_shutdown(loaded->plugin, &cli->engine.env);
        japic_plugin_unload(loaded);
    }
    japic_libjs_shutdown(&cli->engine);
}

static japic_status_t configure_engine(
    void *state, const japic_permissions_t *permissions)
{
    static_cast<libjs_cli_state_t *>(state)->engine.env.permissions = permissions;
    return JAPIC_OK;
}

int main(int argc, char **argv)
{
    libjs_cli_state_t cli;
    japic_cli_engine_t engine;
    if (japic_libjs_init(&cli.engine) != JAPIC_OK) return 1;
    engine.state = &cli;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = bundle_engine;
    engine.plugin = plugin_engine;
    return japic_cli_main(argc, argv, &engine);
}
