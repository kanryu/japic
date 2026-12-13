#include <jsi/jsi.h>
#include "japic_loader.h"
#include "hermes_script_buffer.h"

#include <iostream>
#include <memory>

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime();
std::unique_ptr<facebook::jsi::Runtime> create_runtime_with_plugin(
    const char *path, japic_plugin_handle_t *plugin_handle,
    const japic_permissions_t *permissions);
}

extern "C" int japic_demo_external_finalizer_count(void);

static bool check(facebook::jsi::Runtime &runtime, const char *name,
                  const char *source)
{
    try {
        auto value = runtime.evaluateJavaScript(
            std::make_shared<JapicHermesScriptBuffer>(source), name);
        bool result = value.asBool();
        std::cout << (result ? "[PASS] " : "[FAIL] ") << name << '\n';
        return result;
    } catch (const facebook::jsi::JSError &error) {
        std::cout << "[FAIL] " << name << ": " << error.what() << '\n';
        return false;
    }
}

static bool check_throws(facebook::jsi::Runtime &runtime, const char *name,
                         const char *source)
{
    try {
        runtime.evaluateJavaScript(
            std::make_shared<JapicHermesScriptBuffer>(source), name);
        std::cout << "[FAIL] " << name << " (no exception)\n";
        return false;
    } catch (const facebook::jsi::JSError &) {
        std::cout << "[PASS] " << name << '\n';
        return true;
    }
}

int main(int argc, char **argv)
{
    try {
        if (argc > 2) {
            std::cout << "[FAIL] Hermes expects zero or one plugin path\n";
            return 1;
        }
        const bool dynamic = argc == 2;
        japic_plugin_handle_t loaded = {0};
        auto runtime = dynamic
            ? japic_hermes::create_runtime_with_plugin(argv[1], &loaded, nullptr)
            : japic_hermes::create_runtime();
        if (dynamic) std::cout << "[PASS] Dynamic plugin load\n";
        std::cout << "[PASS] Hermes runtime initialization\n";
        bool success = true;
        success &= check(*runtime, "Hermes native callback",
                         "japicDemo.hello() === 'ok'");
        success &= check(*runtime, "Hermes undefined callback",
                         "japicDemo.undefinedValue() === undefined");
        success &= check_throws(*runtime, "Hermes error propagation",
                                "japicDemo.throwError()");
        success &= check(*runtime, "Hermes external state",
                         "typeof japicDemo.externalObject() === 'object'");
        success &= check(*runtime, "Hermes environment object",
                         "typeof japicDemo.getEnv() === 'object' && "
                         "Object.keys(japicDemo.getEnv()).length > 0");
        success &= check(*runtime, "Hermes repeated native callback",
                         "(() => { for (let i = 0; i < 300; ++i) "
                         "japicDemo.hello(); return true; })()");
        runtime.reset();
        if (dynamic) {
            japic_plugin_unload(&loaded);
            std::cout << "[PASS] Dynamic plugin unload after shutdown\n";
        } else if (japic_demo_external_finalizer_count() > 0) {
            std::cout << "[PASS] Hermes external finalizer after shutdown\n";
        } else {
            std::cout << "[FAIL] Hermes external finalizer after shutdown\n";
            success = false;
        }
        std::cout << (success ? "[PASS] Hermes smoke test completed\n"
                              : "[FAIL] Hermes smoke test failed\n");
        return success ? 0 : 1;
    } catch (const std::exception &error) {
        std::cout << "[FAIL] Hermes runtime: " << error.what() << '\n';
        return 2;
    }
}
