#include "japic_duktape.h"
#include "japic_loader.h"

#include <stdio.h>

const japic_plugin_t *japic_demo_plugin(void);
int japic_demo_external_finalizer_count(void);

static int check(japic_duktape_t *instance, const char *name, const char *source)
{
    int result = 0;
    japic_status_t status = japic_duktape_eval_bool(instance, source, &result);
    printf("[%s] %s (status=%d,result=%d)\n", status == JAPIC_OK && result ? "PASS" : "FAIL", name, (int)status, result);
    return status == JAPIC_OK && result;
}

static int check_throws(japic_duktape_t *instance, const char *name,
                        const char *source)
{
    int result = 0;
    japic_status_t status = japic_duktape_eval_bool(instance, source, &result);
    printf("[%s] %s\n", status != JAPIC_OK ? "PASS" : "FAIL", name);
    return status != JAPIC_OK;
}

int main(int argc, char **argv)
{
    japic_duktape_t instance;
    japic_plugin_handle_t loaded = {0};
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    const japic_plugin_t *plugin;
    int success = 1;
    if (argc > 2) return 1;
    if (argc == 2) {
        if (japic_plugin_load(argv[1], &loaded) != JAPIC_OK) return 1;
        plugin = japic_plugin_loaded(&loaded);
        puts("[PASS] Dynamic plugin load");
    } else {
        plugin = japic_demo_plugin();
    }
    if (japic_duktape_init(&instance) != JAPIC_OK ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_duktape_publish_global(&instance, "japicDemo", exports) != JAPIC_OK) {
        if (argc == 2) japic_plugin_unload(&loaded);
        return 2;
    }
    puts("[PASS] Duktape runtime initialization");
    success &= check(&instance, "Duktape native callback", "japicDemo.hello() === 'ok'");
    success &= check(&instance, "Duktape undefined callback", "japicDemo.undefinedValue() === undefined");
    success &= check_throws(&instance, "Duktape error propagation", "japicDemo.throwError()");
    success &= check(&instance, "Duktape external state", "typeof japicDemo.externalObject() === 'object'");
    success &= check(&instance, "Duktape environment object", "typeof japicDemo.getEnv() === 'object'");
    success &= check(&instance, "Duktape repeated callback", "(function(){ for (var i=0; i<300; ++i) japicDemo.hello(); return true; })()");
    (void)japic_plugin_shutdown(plugin, &instance.env);
    japic_duktape_shutdown(&instance);
    if (argc == 2) {
        japic_plugin_unload(&loaded);
        puts("[PASS] Dynamic plugin unload after shutdown");
    } else if (japic_demo_external_finalizer_count() > 0) {
        puts("[PASS] Duktape external finalizer after shutdown");
    } else {
        puts("[FAIL] Duktape external finalizer after shutdown");
        success = 0;
    }
    puts(success ? "[PASS] Duktape smoke test completed" : "[FAIL] Duktape smoke test failed");
    return success ? 0 : 3;
}
