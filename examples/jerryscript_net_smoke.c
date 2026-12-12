#include "japic_jerryscript.h"
#include "japic_loader.h"
#include "japic_permissions.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    japic_jerryscript_t instance; japic_plugin_handle_t loaded = {0};
    japic_permissions_t permissions; japic_handle_t exports = JAPIC_INVALID_HANDLE;
    const japic_plugin_t *plugin; int result = 0, success;
    if (argc != 2) return 1;
    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_net(&permissions, "example.com:443") || japic_plugin_load(argv[1], &loaded) != JAPIC_OK || japic_jerryscript_init_with_permissions(&instance, &permissions) != JAPIC_OK) return 2;
    plugin = japic_plugin_loaded(&loaded);
    if (plugin->initialize(&instance.env, &exports) != JAPIC_OK || japic_jerryscript_publish_global(&instance, "japicNet", exports) != JAPIC_OK) return 3;
    success = japic_jerryscript_eval_bool(&instance, "japicNet.checkHost('example.com:443') === 'allowed'", &result) == JAPIC_OK && result;
    success &= japic_jerryscript_eval_bool(&instance, "japicNet.checkHost('example.com:80')", &result) != JAPIC_OK;
    success &= japic_jerryscript_eval_bool(&instance, "japicNet.checkHost('example.com\\u0000:443')", &result) != JAPIC_OK;
    (void)japic_plugin_shutdown(plugin, &instance.env); japic_jerryscript_shutdown(&instance); japic_plugin_unload(&loaded);
    puts(success ? "[PASS] JerryScript network permission smoke" : "[FAIL] JerryScript network permission smoke"); return success ? 0 : 4;
}
