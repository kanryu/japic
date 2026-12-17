#include "japic_cli_common.h"
#include "japic_loader.h"
#include "japic_std_modules.h"

#include <cstdlib>
#include <cstring>
#include <memory>

#include <jsi/jsi.h>

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime();
japic_env_t *get_env(facebook::jsi::Runtime &runtime);
japic_status_t publish_global(facebook::jsi::Runtime &runtime,
                              const char *name, japic_handle_t value);
japic_status_t eval(facebook::jsi::Runtime &runtime, japic_handle_t target,
                    const char *script, size_t script_size, uint8_t **result,
                    size_t *result_size);
}

struct hermes_cli_state_t {
    std::unique_ptr<facebook::jsi::Runtime> runtime;
    japic_plugin_handle_t plugins[16]{};
    size_t plugin_count = 0;
    japic_handle_t plugins_object = JAPIC_INVALID_HANDLE;
};

static japic_env_t *environment(hermes_cli_state_t *state)
{
    return state == nullptr || state->runtime == nullptr
        ? nullptr : japic_hermes::get_env(*state->runtime);
}

static japic_status_t eval_source(void *data, const char *source, size_t size)
{
    hermes_cli_state_t *state = static_cast<hermes_cli_state_t *>(data);
    uint8_t *result = nullptr;
    size_t result_size = 0;
    japic_status_t status = japic_hermes::eval(
        *state->runtime, JAPIC_INVALID_HANDLE, source, size,
        &result, &result_size);
    std::free(result);
    return status;
}

static japic_status_t configure_engine(
    void *data, const japic_permissions_t *permissions)
{
    japic_env_t *env = environment(static_cast<hermes_cli_state_t *>(data));
    if (env == nullptr) return JAPIC_ERR_ENGINE;
    env->permissions = permissions;
    return JAPIC_OK;
}

static japic_status_t bundle_engine(void *data, const char *name)
{
    hermes_cli_state_t *state = static_cast<hermes_cli_state_t *>(data);
    japic_env_t *env = environment(state);
    const japic_plugin_t *plugin = nullptr;
    const char *global = nullptr;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    if (env == nullptr) return JAPIC_ERR_ENGINE;
#define JAPIC_HERMES_BUNDLE(path, symbol, export_name) \
    if (std::strcmp(name, path) == 0) { plugin = symbol(); global = export_name; }
#if defined(JAPIC_CLI_HAS_STD_FS)
    JAPIC_HERMES_BUNDLE("std/fs", japic_std_fs_plugin, "japicStdFs")
#endif
#if defined(JAPIC_CLI_HAS_STD_PATH)
    JAPIC_HERMES_BUNDLE("std/path", japic_std_path_plugin, "japicStdPath")
#endif
#if defined(JAPIC_CLI_HAS_STD_NET)
    JAPIC_HERMES_BUNDLE("std/net", japic_std_net_plugin, "japicStdNet")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENV)
    JAPIC_HERMES_BUNDLE("std/env", japic_std_env_plugin, "japicStdEnv")
#endif
#if defined(JAPIC_CLI_HAS_STD_BASE64)
    JAPIC_HERMES_BUNDLE("std/base64", japic_std_base64_plugin, "japicStdBase64")
#endif
#if defined(JAPIC_CLI_HAS_STD_PROCESS)
    JAPIC_HERMES_BUNDLE("std/process", japic_std_process_plugin, "japicStdProcess")
#endif
#if defined(JAPIC_CLI_HAS_STD_TIME)
    JAPIC_HERMES_BUNDLE("std/time", japic_std_time_plugin, "japicStdTime")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENCODING)
    JAPIC_HERMES_BUNDLE("std/encoding", japic_std_encoding_plugin, "japicStdEncoding")
#endif
#undef JAPIC_HERMES_BUNDLE
    if (plugin == nullptr || plugin->initialize == nullptr)
        return JAPIC_ERR_UNSUPPORTED;
    if (plugin->initialize(env, &exports) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    return japic_hermes::publish_global(*state->runtime, global, exports);
}

static japic_status_t plugin_engine(void *data, const char *path)
{
    hermes_cli_state_t *state = static_cast<hermes_cli_state_t *>(data);
    japic_env_t *env = environment(state);
    japic_plugin_handle_t *loaded;
    const japic_plugin_t *plugin;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    if (env == nullptr) return JAPIC_ERR_ENGINE;
    if (state->plugin_count >= sizeof(state->plugins) / sizeof(state->plugins[0]))
        return JAPIC_ERR_OUT_OF_MEMORY;
    loaded = &state->plugins[state->plugin_count];
    std::memset(loaded, 0, sizeof(*loaded));
    if (japic_plugin_load(path, loaded) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    plugin = japic_plugin_loaded(loaded);
    if (plugin == nullptr || plugin->initialize == nullptr ||
        plugin->initialize(env, &exports) != JAPIC_OK) {
        japic_plugin_unload(loaded);
        std::memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    if (state->plugins_object == JAPIC_INVALID_HANDLE &&
        japic_create_object(env, &state->plugins_object) != JAPIC_OK) {
        if (plugin->shutdown != nullptr) (void)japic_plugin_shutdown(plugin, env);
        japic_plugin_unload(loaded);
        std::memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    if (japic_set_property(env, state->plugins_object, plugin->name,
                           plugin->name_size, exports) != JAPIC_OK ||
        japic_hermes::publish_global(*state->runtime, "japicPlugins",
                                     state->plugins_object) != JAPIC_OK ||
        japic_hermes::publish_global(*state->runtime, "japicPlugin", exports) != JAPIC_OK) {
        if (plugin->shutdown != nullptr) (void)japic_plugin_shutdown(plugin, env);
        japic_plugin_unload(loaded);
        std::memset(loaded, 0, sizeof(*loaded));
        return JAPIC_ERR_ENGINE;
    }
    ++state->plugin_count;
    return JAPIC_OK;
}

static void shutdown_engine(void *data)
{
    hermes_cli_state_t *state = static_cast<hermes_cli_state_t *>(data);
    japic_env_t *env = environment(state);
    for (size_t i = state->plugin_count; i > 0u; --i) {
        japic_plugin_handle_t *loaded = &state->plugins[i - 1u];
        if (env != nullptr && loaded->plugin != nullptr &&
            loaded->plugin->shutdown != nullptr)
            (void)japic_plugin_shutdown(loaded->plugin, env);
        japic_plugin_unload(loaded);
    }
    state->runtime.reset();
}

int main(int argc, char **argv)
{
    hermes_cli_state_t state;
    japic_cli_engine_t engine;
    state.runtime = japic_hermes::create_runtime();
    if (state.runtime == nullptr) return 1;
    engine.state = &state;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = bundle_engine;
    engine.plugin = plugin_engine;
    return japic_cli_main(argc, argv, &engine);
}
