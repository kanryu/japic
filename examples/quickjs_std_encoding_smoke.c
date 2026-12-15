#include "japic_quickjs.h"
#include <stdio.h>

const japic_plugin_t *japic_std_encoding_plugin(void);

int main(void)
{
    japic_quickjs_t instance;
    const japic_plugin_t *plugin = japic_std_encoding_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    int result = 0;
    int success;
    if (plugin == NULL || japic_quickjs_init(&instance) != JAPIC_OK ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_quickjs_publish_global(&instance, "japicStdEncoding", exports) != JAPIC_OK)
        return 1;
    success = japic_quickjs_eval_bool(&instance,
        "japicStdEncoding.decode(japicStdEncoding.encode('hello'))==='hello'", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdEncoding.encode('hello').byteLength===5", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdEncoding.decode(new Uint8Array([0xc3,0xa9]))==='é'", &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(&instance,
        "japicStdEncoding.decode(new Uint8Array([0xff]))", &result) != JAPIC_OK;
    if (plugin->shutdown != NULL) (void)plugin->shutdown(&instance.env);
    japic_quickjs_shutdown(&instance);
    puts(success ? "[PASS] QuickJS standard encoding smoke" : "[FAIL] QuickJS standard encoding smoke");
    return success ? 0 : 2;
}
