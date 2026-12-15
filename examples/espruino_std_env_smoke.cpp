#include "japic_espruino.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" const japic_plugin_t *japic_std_env_plugin(void);

static bool eval_true(japic_espruino_t *instance, japic_handle_t target,
                      const char *source)
{
    uint8_t *result = nullptr;
    size_t result_size = 0;
    const japic_status_t status = japic_espruino_eval(
        instance, target, source, std::strlen(source), &result, &result_size);
    const bool success = status == JAPIC_OK && result_size == 4 &&
                         std::memcmp(result, "true", 4) == 0;
    std::free(result);
    return success;
}

int main()
{
    japic_espruino_t instance;
    if (japic_espruino_init(&instance) != JAPIC_OK)
        return 1;
    const japic_plugin_t *plugin = japic_std_env_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    bool success = plugin != nullptr &&
                   plugin->initialize(&instance.env, &exports) == JAPIC_OK;
    success = success && eval_true(&instance, exports,
        "__japic_eval_target.has('PATH')===true&&typeof __japic_eval_target.get('PATH')==='string'");
    success = success && eval_true(&instance, exports,
        "__japic_eval_target.has('__japic_missing_env__')===false&&__japic_eval_target.get('__japic_missing_env__')===undefined");
    uint8_t *result = nullptr;
    size_t result_size = 0;
    success = success && japic_espruino_eval(
        &instance, exports, "__japic_eval_target.get('BAD\\u0000KEY')",
        sizeof("__japic_eval_target.get('BAD\\u0000KEY')") - 1u,
        &result, &result_size) != JAPIC_OK;
    std::free(result);
    if (plugin != nullptr && plugin->shutdown != nullptr)
        (void)plugin->shutdown(&instance.env);
    japic_espruino_shutdown(&instance);
    std::puts(success ? "[PASS] Espruino standard env smoke" : "[FAIL] Espruino standard env smoke");
    return success ? 0 : 2;
}
