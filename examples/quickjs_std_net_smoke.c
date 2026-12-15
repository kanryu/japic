#include "japic_permissions.h"
#include "japic_quickjs.h"

#include <stdio.h>

const japic_plugin_t *japic_std_net_plugin(void);

int main(void)
{
    japic_permissions_t permissions;
    japic_quickjs_t instance;
    const japic_plugin_t *plugin = japic_std_net_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    int result = 0;
    int success;
    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_net(&permissions, "example.com:443") ||
        plugin == NULL ||
        japic_quickjs_init_with_permissions(&instance, &permissions) != JAPIC_OK ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_quickjs_publish_global(&instance, "japicStdNet", exports) != JAPIC_OK)
        return 1;
    success = japic_quickjs_eval_bool(&instance,
        "japicStdNet.checkHost('example.com:443') === 'allowed'", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdNet.checkHost('example.com:80')", &result) != JAPIC_OK;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdNet.checkHost('example.com\\u0000:443')", &result) != JAPIC_OK;
    if (plugin->shutdown != NULL) (void)plugin->shutdown(&instance.env);
    japic_quickjs_shutdown(&instance);
    puts(success ? "[PASS] QuickJS standard net smoke" : "[FAIL] QuickJS standard net smoke");
    return success ? 0 : 2;
}
