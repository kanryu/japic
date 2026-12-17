#include "japic_cli_common.h"
#include "japic_libjs.h"
#include "japic_std_modules.h"

#include <cstdlib>
#include <cstring>

static japic_status_t bundle_engine(void *state, const char *name)
{
    japic_libjs_t *instance = static_cast<japic_libjs_t *>(state);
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

static japic_status_t eval_source(void *state, const char *source, size_t size)
{
    uint8_t *result = nullptr;
    size_t result_size = 0;
    japic_status_t status = japic_libjs_eval(
        static_cast<japic_libjs_t *>(state), JAPIC_INVALID_HANDLE,
        source, size, &result, &result_size);
    std::free(result);
    return status;
}

static void shutdown_engine(void *state)
{
    japic_libjs_shutdown(static_cast<japic_libjs_t *>(state));
}

static japic_status_t configure_engine(
    void *state, const japic_permissions_t *permissions)
{
    static_cast<japic_libjs_t *>(state)->env.permissions = permissions;
    return JAPIC_OK;
}

int main(int argc, char **argv)
{
    japic_libjs_t instance{};
    japic_cli_engine_t engine;
    if (japic_libjs_init(&instance) != JAPIC_OK) return 1;
    engine.state = &instance;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = bundle_engine;
    engine.plugin = nullptr;
    return japic_cli_main(argc, argv, &engine);
}
