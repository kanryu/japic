#include "japic_quickjs.h"
#include <stdio.h>

const japic_plugin_t *japic_std_env_plugin(void);

int main(void)
{
    japic_quickjs_t instance;
    const japic_plugin_t *plugin = japic_std_env_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    int result = 0;
    int success;
    if (plugin == NULL || japic_quickjs_init(&instance) != JAPIC_OK ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_quickjs_publish_global(&instance, "japicStdEnv", exports) != JAPIC_OK)
        return 1;
    success = japic_quickjs_eval_bool(&instance,
        "japicStdEnv.has('PATH') === true && typeof japicStdEnv.get('PATH') === 'string'",
        &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdEnv.has('__japic_missing_env__') === false && "
        "japicStdEnv.get('__japic_missing_env__') === undefined", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdEnv.get('BAD\\u0000KEY')", &result) != JAPIC_OK;
    if (plugin->shutdown != NULL) (void)plugin->shutdown(&instance.env);
    japic_quickjs_shutdown(&instance);
    puts(success ? "[PASS] QuickJS standard env smoke" : "[FAIL] QuickJS standard env smoke");
    return success ? 0 : 2;
}
