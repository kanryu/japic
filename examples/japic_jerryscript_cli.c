#include "japic_cli_common.h"
#include "japic_jerryscript.h"
#include "japic_std_modules.h"

#include <string.h>

static japic_status_t eval_source(void *state, const char *source, size_t size)
{
    int result = 0;
    (void)size;
    return japic_jerryscript_eval_bool((japic_jerryscript_t *)state,
                                       source, &result);
}

static void shutdown_engine(void *state)
{
    japic_jerryscript_shutdown((japic_jerryscript_t *)state);
}

static japic_status_t configure_engine(
    void *state, const japic_permissions_t *permissions)
{
    ((japic_jerryscript_t *)state)->env.permissions = permissions;
    return JAPIC_OK;
}

static japic_status_t bundle_engine(void *state, const char *name)
{
    japic_jerryscript_t *instance = (japic_jerryscript_t *)state;
    const japic_plugin_t *plugin = NULL;
    const char *global = NULL;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
#define JAPIC_JERRY_BUNDLE(path, symbol, export_name) \
    if (strcmp(name, path) == 0) { plugin = symbol(); global = export_name; }
#if defined(JAPIC_CLI_HAS_STD_FS)
    JAPIC_JERRY_BUNDLE("std/fs", japic_std_fs_plugin, "japicStdFs")
#endif
#if defined(JAPIC_CLI_HAS_STD_PATH)
    JAPIC_JERRY_BUNDLE("std/path", japic_std_path_plugin, "japicStdPath")
#endif
#if defined(JAPIC_CLI_HAS_STD_NET)
    JAPIC_JERRY_BUNDLE("std/net", japic_std_net_plugin, "japicStdNet")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENV)
    JAPIC_JERRY_BUNDLE("std/env", japic_std_env_plugin, "japicStdEnv")
#endif
#if defined(JAPIC_CLI_HAS_STD_BASE64)
    JAPIC_JERRY_BUNDLE("std/base64", japic_std_base64_plugin, "japicStdBase64")
#endif
#if defined(JAPIC_CLI_HAS_STD_PROCESS)
    JAPIC_JERRY_BUNDLE("std/process", japic_std_process_plugin, "japicStdProcess")
#endif
#if defined(JAPIC_CLI_HAS_STD_TIME)
    JAPIC_JERRY_BUNDLE("std/time", japic_std_time_plugin, "japicStdTime")
#endif
#if defined(JAPIC_CLI_HAS_STD_ENCODING)
    JAPIC_JERRY_BUNDLE("std/encoding", japic_std_encoding_plugin, "japicStdEncoding")
#endif
#undef JAPIC_JERRY_BUNDLE
    if (plugin == NULL || plugin->initialize == NULL)
        return JAPIC_ERR_UNSUPPORTED;
    if (plugin->initialize(&instance->env, &exports) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    return japic_jerryscript_publish_global(instance, global, exports);
}

int main(int argc, char **argv)
{
    japic_jerryscript_t instance;
    japic_cli_engine_t engine;
    if (japic_jerryscript_init(&instance) != JAPIC_OK) return 1;
    engine.state = &instance;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = bundle_engine;
    engine.plugin = NULL;
    return japic_cli_main(argc, argv, &engine);
}
