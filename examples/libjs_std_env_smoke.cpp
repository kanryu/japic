#include "japic_libjs.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" const japic_plugin_t *japic_std_env_plugin(void);

static bool eval_true(japic_libjs_t *instance, const char *source)
{
    uint8_t *result = nullptr;
    size_t result_size = 0;
    const japic_status_t status = japic_libjs_eval(
        instance, JAPIC_INVALID_HANDLE, source, std::strlen(source),
        &result, &result_size);
    const bool success = status == JAPIC_OK && result_size == 4 &&
                         std::memcmp(result, "true", 4) == 0;
    std::free(result);
    return success;
}

int main()
{
    japic_libjs_t instance {};
    if (japic_libjs_init(&instance) != JAPIC_OK)
        return 1;
    const japic_plugin_t *plugin = japic_std_env_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    bool success = plugin != nullptr &&
                   plugin->initialize(&instance.env, &exports) == JAPIC_OK &&
                   japic_libjs_publish_global(&instance, "japicStdEnv", exports) == JAPIC_OK;
    success = success && eval_true(&instance,
        "japicStdEnv.has('PATH')===true&&typeof japicStdEnv.get('PATH')==='string'");
    success = success && eval_true(&instance,
        "japicStdEnv.has('__japic_missing_env__')===false&&japicStdEnv.get('__japic_missing_env__')===undefined");
    success = success && !eval_true(&instance, "japicStdEnv.get('BAD\\u0000KEY')");
    if (plugin != nullptr && plugin->shutdown != nullptr)
        (void)plugin->shutdown(&instance.env);
    japic_libjs_shutdown(&instance);
    std::puts(success ? "[PASS] LibJS standard env smoke" : "[FAIL] LibJS standard env smoke");
    return success ? 0 : 2;
}
