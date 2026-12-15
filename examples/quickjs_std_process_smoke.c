#include "japic_quickjs.h"

#include <stdio.h>

const japic_plugin_t *japic_std_process_plugin(void);

int main(void)
{
    japic_quickjs_t instance;
    const japic_plugin_t *plugin = japic_std_process_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    int result = 0;
    int success;

    if (plugin == NULL || japic_quickjs_init(&instance) != JAPIC_OK ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_quickjs_publish_global(&instance, "japicStdProcess", exports) != JAPIC_OK)
        return 1;
    success = japic_quickjs_eval_bool(&instance,
        "typeof japicStdProcess.cwd() === 'string' && japicStdProcess.cwd().length > 0",
        &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "typeof japicStdProcess.pid() === 'number' && japicStdProcess.pid() > 0",
        &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "typeof japicStdProcess.platform() === 'string'",
        &result) == JAPIC_OK && result;
    if (plugin->shutdown != NULL) (void)plugin->shutdown(&instance.env);
    japic_quickjs_shutdown(&instance);
    puts(success ? "[PASS] QuickJS standard process smoke" :
         "[FAIL] QuickJS standard process smoke");
    return success ? 0 : 2;
}
