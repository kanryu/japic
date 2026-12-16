#include "japic_quickjs.h"
#include <stdio.h>

const japic_plugin_t *japic_std_time_plugin(void);

int main(void)
{
    japic_quickjs_t instance;
    const japic_plugin_t *plugin = japic_std_time_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    int result = 0;
    int success;
    if (plugin == NULL || japic_quickjs_init(&instance) != JAPIC_OK ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_quickjs_publish_global(&instance, "japicStdTime", exports) != JAPIC_OK)
        return 1;
    success = japic_quickjs_eval_bool(&instance,
        "typeof japicStdTime.now()==='number'&&japicStdTime.now()>0", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "typeof japicStdTime.monotonicNow()==='number'&&japicStdTime.monotonicNow()>=0", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "(function(){var a=japicStdTime.monotonicNow();var b=japicStdTime.monotonicNow();return b>=a;})()", &result) == JAPIC_OK && result;
    if (plugin->shutdown != NULL) (void)plugin->shutdown(&instance.env);
    japic_quickjs_shutdown(&instance);
    puts(success ? "[PASS] QuickJS standard time smoke" : "[FAIL] QuickJS standard time smoke");
    return success ? 0 : 2;
}
