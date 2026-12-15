#include "japic_espruino.h"
#include "japic_permissions.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" const japic_plugin_t *japic_std_net_plugin(void);

static bool eval_equals(japic_espruino_t *instance, japic_handle_t target,
                        const char *script, const char *expected)
{
    uint8_t *result = nullptr;
    size_t result_size = 0;
    const japic_status_t status = japic_espruino_eval(
        instance, target, script, std::strlen(script), &result, &result_size);
    const bool success = status == JAPIC_OK && result != nullptr &&
                         result_size == std::strlen(expected) &&
                         std::memcmp(result, expected, result_size) == 0;
    std::free(result);
    return success;
}

int main()
{
    japic_permissions_t permissions;
    japic_espruino_t instance;
    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_net(&permissions, "example.com:443") ||
        japic_espruino_init_with_permissions(&instance, &permissions) != JAPIC_OK)
        return 1;
    const japic_plugin_t *plugin = japic_std_net_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    bool success = plugin != nullptr &&
                   plugin->initialize(&instance.env, &exports) == JAPIC_OK;
    success = success && eval_equals(&instance, exports,
        "__japic_eval_target.checkHost('example.com:443')", "allowed");
    uint8_t *result = nullptr;
    size_t result_size = 0;
    success = success && japic_espruino_eval(
        &instance, exports, "__japic_eval_target.checkHost('example.com:80')",
        sizeof("__japic_eval_target.checkHost('example.com:80')") - 1u,
        &result, &result_size) != JAPIC_OK;
    std::free(result);
    result = nullptr;
    success = success && japic_espruino_eval(
        &instance, exports, "__japic_eval_target.checkHost('example.com\\u0000:443')",
        sizeof("__japic_eval_target.checkHost('example.com\\u0000:443')") - 1u,
        &result, &result_size) != JAPIC_OK;
    std::free(result);
    if (plugin != nullptr && plugin->shutdown != nullptr)
        (void)plugin->shutdown(&instance.env);
    japic_espruino_shutdown(&instance);
    std::puts(success ? "[PASS] Espruino standard net smoke"
                      : "[FAIL] Espruino standard net smoke");
    return success ? 0 : 2;
}
