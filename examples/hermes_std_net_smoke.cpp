#include "japic.h"
#include "japic_loader.h"
#include "japic_permissions.h"
#include "hermes_script_buffer.h"
#include <jsi/jsi.h>
#include <cstdio>
#include <memory>

extern "C" const japic_plugin_t *japic_std_net_plugin(void);

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime();
std::unique_ptr<facebook::jsi::Runtime> create_runtime_with_plugin(
    const char *, japic_plugin_handle_t *, const japic_permissions_t *);
japic_env_t *get_env(facebook::jsi::Runtime &);
japic_status_t publish_global(facebook::jsi::Runtime &, const char *, japic_handle_t);
}

static bool eval_true(facebook::jsi::Runtime &runtime, const char *source)
{
    try {
        auto value = runtime.evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>(source), "std-net-smoke");
        return value.isBool() && value.getBool();
    } catch (...) { return false; }
}

int main()
{
    try {
        japic_permissions_t permissions;
        japic_permissions_init(&permissions);
        if (!japic_permissions_allow_net(&permissions, "example.com:443")) return 1;
        auto runtime = japic_hermes::create_runtime_with_plugin(
            nullptr, nullptr, &permissions);
        japic_env_t *env = japic_hermes::get_env(*runtime);
        const japic_plugin_t *plugin = japic_std_net_plugin();
        japic_handle_t exports = JAPIC_INVALID_HANDLE;
        bool success = env != nullptr && plugin != nullptr &&
            plugin->initialize(env, &exports) == JAPIC_OK &&
            japic_hermes::publish_global(*runtime, "japicStdNet", exports) == JAPIC_OK;
        success = success && eval_true(*runtime, "japicStdNet.checkHost('example.com:443') === 'allowed'");
        try { (void)runtime->evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>("japicStdNet.checkHost('example.com:80')"), "std-net-smoke"); success = false; } catch (...) {}
        try { (void)runtime->evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>("japicStdNet.checkHost('example.com\\u0000:443')"), "std-net-smoke"); success = false; } catch (...) {}
        if (plugin != nullptr && plugin->shutdown != nullptr) (void)plugin->shutdown(env);
        runtime.reset();
        std::puts(success ? "[PASS] Hermes standard net smoke" : "[FAIL] Hermes standard net smoke");
        return success ? 0 : 2;
    } catch (...) { return 3; }
}
