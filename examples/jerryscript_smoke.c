#include "japic_jerryscript.h"
#include "japic_loader.h"
#include <stdio.h>

const japic_plugin_t *japic_demo_plugin(void);
int japic_demo_external_finalizer_count(void);

static int check(japic_jerryscript_t *instance, const char *name, const char *source)
{
    int result = 0;
    japic_status_t status = japic_jerryscript_eval_bool(instance, source, &result);
    printf("[%s] %s\n", status == JAPIC_OK && result ? "PASS" : "FAIL", name);
    return status == JAPIC_OK && result;
}

static int check_throws(japic_jerryscript_t *instance, const char *name,
                        const char *source)
{
    int result = 0;
    japic_status_t status = japic_jerryscript_eval_bool(instance, source, &result);
    printf("[%s] %s\n", status != JAPIC_OK ? "PASS" : "FAIL", name);
    return status != JAPIC_OK;
}

static void shutdown_plugin(const japic_plugin_t *plugin, japic_env_t *env)
{
    (void)japic_plugin_shutdown(plugin, env);
}

int main(int argc, char **argv)
{
    japic_jerryscript_t instance;
    japic_plugin_handle_t loaded = {0};
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    const japic_plugin_t *plugin = NULL;
    int success = 1;
    int dynamic = argc == 2;
    japic_status_t status;
    if (argc > 2) {
        puts("[FAIL] JerryScript expects zero or one plugin path");
        return 1;
    }
    if (dynamic) {
        status = japic_plugin_load(argv[1], &loaded);
        if (status != JAPIC_OK) {
            printf("[FAIL] Dynamic plugin load (status=%d)\n", (int)status);
            return 1;
        }
        plugin = japic_plugin_loaded(&loaded);
        puts("[PASS] Dynamic plugin load");
    } else {
        plugin = japic_demo_plugin();
    }
    if (japic_jerryscript_init(&instance) != JAPIC_OK) {
        if (dynamic) japic_plugin_unload(&loaded);
        return 1;
    }
    puts("[PASS] JerryScript runtime initialization");
    if (japic_plugin_validate(plugin) != JAPIC_OK ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_jerryscript_publish_global(&instance, "japicDemo", exports) != JAPIC_OK) {
        puts("[FAIL] Common C plugin registration");
        japic_jerryscript_shutdown(&instance);
        if (dynamic) japic_plugin_unload(&loaded);
        return 2;
    }
    puts("[PASS] Common C plugin registration");
    success &= check(&instance, "JerryScript native callback", "japicDemo.hello() === 'ok'");
    success &= check(&instance, "JerryScript environment object", "typeof japicDemo.getEnv() === 'object'");
    success &= check(&instance, "JerryScript undefined callback", "japicDemo.undefinedValue() === undefined");
    success &= check(&instance, "JerryScript external state", "typeof japicDemo.externalObject() === 'object'");
    success &= check_throws(&instance, "JerryScript error propagation", "japicDemo.throwError()");
    success &= check(&instance, "JerryScript repeated callback", "(() => { for (let i = 0; i < 300; ++i) japicDemo.hello(); return true; })()");
    shutdown_plugin(plugin, &instance.env);
    japic_jerryscript_shutdown(&instance);
    if (dynamic) {
        japic_plugin_unload(&loaded);
        puts("[PASS] Dynamic plugin unload after shutdown");
    } else if (japic_demo_external_finalizer_count() > 0) puts("[PASS] JerryScript external finalizer after shutdown");
    else { puts("[FAIL] JerryScript external finalizer after shutdown"); success = 0; }
    puts(success ? "[PASS] JerryScript smoke test completed" : "[FAIL] JerryScript smoke test failed");
    return success ? 0 : 3;
}
