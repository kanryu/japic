#include "japic_libjs.h"
#include "japic_permissions.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" const japic_plugin_t *japic_std_net_plugin(void);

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
    japic_permissions_t permissions;
    japic_libjs_t instance {};
    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_net(&permissions, "example.com:443") ||
        japic_libjs_init(&instance) != JAPIC_OK)
        return 1;
    instance.env.permissions = &permissions;
    const japic_plugin_t *plugin = japic_std_net_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    bool success = plugin != nullptr &&
                   plugin->initialize(&instance.env, &exports) == JAPIC_OK &&
                   japic_libjs_publish_global(&instance, "japicStdNet", exports) == JAPIC_OK;
    success = success && eval_true(&instance,
        "japicStdNet.checkHost('example.com:443') === 'allowed'");
    success = success && !eval_true(&instance,
        "japicStdNet.checkHost('example.com:80')");
    success = success && !eval_true(&instance,
        "japicStdNet.checkHost('example.com\\u0000:443')");
    if (plugin != nullptr && plugin->shutdown != nullptr)
        (void)plugin->shutdown(&instance.env);
    japic_libjs_shutdown(&instance);
    std::puts(success ? "[PASS] LibJS standard net smoke"
                      : "[FAIL] LibJS standard net smoke");
    return success ? 0 : 2;
}
