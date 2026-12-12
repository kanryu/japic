#include "japic_quickjs.h"
#include "japic_loader.h"

#include <stdio.h>

const japic_plugin_t *japic_demo_plugin(void);
int japic_demo_external_finalizer_count(void);

static int report_bool(japic_quickjs_t *instance, const char *name,
                       const char *source)
{
    int result = 0;
    japic_status_t status = japic_quickjs_eval_bool(instance, source, &result);
    if (status == JAPIC_OK && result) {
        printf("[PASS] %s\n", name);
        return 1;
    }
    printf("[FAIL] %s (status=%d, result=%d)\n",
           name, (int)status, result);
    return 0;
}

static int report_throw(japic_quickjs_t *instance, const char *name,
                        const char *source)
{
    int result = 0;
    japic_status_t status = japic_quickjs_eval_bool(instance, source, &result);
    if (status != JAPIC_OK) {
        printf("[PASS] %s\n", name);
        return 1;
    }
    printf("[FAIL] %s (no exception, result=%d)\n", name, result);
    return 0;
}

static void unload_dynamic(japic_plugin_handle_t *handle, int dynamic)
{
    if (dynamic) japic_plugin_unload(handle);
}

static void shutdown_plugin(const japic_plugin_t *plugin, japic_env_t *env)
{
    (void)japic_plugin_shutdown(plugin, env);
}

int main(int argc, char **argv)
{
    japic_quickjs_t instance;
    japic_plugin_handle_t loaded = {0};
    const japic_plugin_t *plugin = NULL;
    japic_status_t status;
    int success = 1;
    int dynamic = argc == 2;

    if (argc > 2) {
        puts("[FAIL] QuickJS expects zero or one plugin path");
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

    status = japic_quickjs_init(&instance);
    if (status != JAPIC_OK) {
        printf("[FAIL] QuickJS runtime initialization (status=%d)\n", (int)status);
        unload_dynamic(&loaded, dynamic);
        return 1;
    }
    puts("[PASS] QuickJS runtime initialization");

    {
        japic_handle_t object;
        status = japic_plugin_validate(plugin);
        if (status == JAPIC_OK) {
            status = plugin->initialize(&instance.env, &object);
        }
        if (status != JAPIC_OK) {
            printf("[FAIL] Common C plugin initialization (status=%d)\n", (int)status);
            japic_quickjs_shutdown(&instance);
            unload_dynamic(&loaded, dynamic);
            return 2;
        }
        puts("[PASS] Native object creation");
        puts("[PASS] Common C plugin registration");
        status = japic_quickjs_publish_global(&instance, "japicDemo", object);
        if (status != JAPIC_OK) {
            printf("[FAIL] Global object publication (status=%d)\n", (int)status);
            shutdown_plugin(plugin, &instance.env);
            japic_quickjs_shutdown(&instance);
            unload_dynamic(&loaded, dynamic);
            return 2;
        }
        puts("[PASS] Global object publication");
    }

    status = japic_quickjs_eval_module(
            &instance,
            "import { getEnv } from 'japic:env';\n"
            "for (let i = 0; i < 300; ++i) getEnv();\n"
            "globalThis.__japicEnv = getEnv();");
    if (status != JAPIC_OK) {
        printf("[FAIL] Native environment module evaluation (status=%d)\n", (int)status);
        shutdown_plugin(plugin, &instance.env);
        japic_quickjs_shutdown(&instance);
        unload_dynamic(&loaded, dynamic);
        return 3;
    }
    puts("[PASS] Native environment module evaluation");

    if (japic_quickjs_eval_bool(&instance,
                                "(() => { for (let i = 0; i < 300; ++i) "
                                "japicDemo.hello(); return true; })()",
                                &success) != JAPIC_OK || !success) {
        puts("[FAIL] Repeated native callback invocation");
        shutdown_plugin(plugin, &instance.env);
        japic_quickjs_shutdown(&instance);
        unload_dynamic(&loaded, dynamic);
        return 4;
    }
    puts("[PASS] Repeated native callback invocation");

    success &= report_bool(&instance, "Japic ABI version exposed",
                            "japic.abiVersion === 1");
    success &= report_bool(&instance, "Native callback invocation",
                            "japicDemo.hello() === 'ok'");
    success &= report_bool(&instance, "Undefined callback result",
                            "japicDemo.undefinedValue() === undefined");
    success &= report_throw(&instance, "Error propagation",
                            "japicDemo.throwError()");
    success &= report_bool(&instance, "External state attachment",
                            "typeof japicDemo.externalObject() === 'object'");
    success &= report_bool(&instance, "Environment object populated",
                            "typeof __japicEnv === 'object' && "
                            "Object.keys(__japicEnv).length > 0");

    shutdown_plugin(plugin, &instance.env);
    japic_quickjs_shutdown(&instance);
    if (dynamic) {
        unload_dynamic(&loaded, dynamic);
        puts("[PASS] Dynamic plugin unload after shutdown");
    } else if (japic_demo_external_finalizer_count() > 0) {
        puts("[PASS] External finalizer after shutdown");
    } else {
        puts("[FAIL] External finalizer after shutdown");
        success = 0;
    }
    if (success) {
        puts("[PASS] QuickJS Japic smoke test completed");
        return 0;
    }
    puts("[FAIL] QuickJS Japic smoke test failed");
    return 4;
}
