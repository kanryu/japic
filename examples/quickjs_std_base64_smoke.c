#include "japic_quickjs.h"
#include <stdio.h>

const japic_plugin_t *japic_std_base64_plugin(void);

int main(void)
{
    japic_quickjs_t instance;
    const japic_plugin_t *plugin = japic_std_base64_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    int result = 0;
    int success;
    if (plugin == NULL || japic_quickjs_init(&instance) != JAPIC_OK ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_quickjs_publish_global(&instance, "japicStdBase64", exports) != JAPIC_OK)
        return 1;
    success = japic_quickjs_eval_bool(&instance,
        "japicStdBase64.encode('hello') === 'aGVsbG8='", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdBase64.decode('aGVsbG8=')[0] === 104 && "
        "japicStdBase64.decode('aGVsbG8=').byteLength === 5",
        &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdBase64.decode('bad')", &result) != JAPIC_OK;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdBase64.encode('') === '' && "
        "japicStdBase64.decode('').byteLength === 0 && "
        "japicStdBase64.encode('f') === 'Zg==' && "
        "japicStdBase64.encode('fo') === 'Zm8=' && "
        "japicStdBase64.encode('foo') === 'Zm9v'", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdBase64.decode('A===')", &result) != JAPIC_OK;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdBase64.decode('AA=A')", &result) != JAPIC_OK;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdBase64.decode('AB==')", &result) != JAPIC_OK;
    if (plugin->shutdown != NULL) (void)plugin->shutdown(&instance.env);
    japic_quickjs_shutdown(&instance);
    puts(success ? "[PASS] QuickJS standard base64 smoke" : "[FAIL] QuickJS standard base64 smoke");
    return success ? 0 : 2;
}
