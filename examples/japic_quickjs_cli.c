#include "japic_cli_common.h"
#include "japic_quickjs.h"
#include "japic_std_modules.h"

#include <string.h>

static japic_status_t eval_source(void *state, const char *source, size_t size)
{
    japic_quickjs_t *instance = (japic_quickjs_t *)state;
    return japic_quickjs_eval_module_n(instance, source, size);
}

static void shutdown_engine(void *state)
{
    japic_quickjs_shutdown((japic_quickjs_t *)state);
}

static japic_status_t configure_engine(
    void *state, const japic_permissions_t *permissions)
{
    japic_quickjs_t *instance = (japic_quickjs_t *)state;
    instance->env.permissions = permissions;
    return JAPIC_OK;
}

static japic_status_t bundle_engine(void *state, const char *name)
{
    japic_quickjs_t *instance = (japic_quickjs_t *)state;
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

int main(int argc, char **argv)
{
    japic_quickjs_t instance;
    japic_cli_engine_t engine;
    if (japic_quickjs_init(&instance) != JAPIC_OK) return 1;
    engine.state = &instance;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = bundle_engine;
    return japic_cli_main(argc, argv, &engine);
}
