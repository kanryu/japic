#include "japic_loader.h"
#include "japic_permissions.h"
#include <jsi/jsi.h>
#include "hermes_script_buffer.h"
#include <cstring>
#include <iostream>
#include <memory>

namespace japic_hermes { std::unique_ptr<facebook::jsi::Runtime> create_runtime_with_plugin(const char *, japic_plugin_handle_t *, const japic_permissions_t *); }

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    japic_permissions_t permissions; japic_permissions_init(&permissions);
    if (!japic_permissions_allow_net(&permissions, "example.com:443")) return 2;
    japic_plugin_handle_t loaded = {0};
    try {
        auto runtime = japic_hermes::create_runtime_with_plugin(argv[1], &loaded, &permissions);
        auto eval = [&](const char *source) { return runtime->evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>(source, std::strlen(source)), "net-smoke"); };
        bool success = eval("japicDemo.checkHost('example.com:443') === 'allowed'").asBool();
        try { (void)eval("japicDemo.checkHost('example.com:80')"); success = false; } catch (...) {}
        try { (void)eval("japicDemo.checkHost('example.com\\u0000:443')"); success = false; } catch (...) {}
        runtime.reset(); japic_plugin_unload(&loaded);
        std::cout << (success ? "[PASS] Hermes network permission smoke\n" : "[FAIL] Hermes network permission smoke\n"); return success ? 0 : 3;
    } catch (const std::exception &error) { std::cout << "[FAIL] Hermes network smoke: " << error.what() << '\n'; return 4; }
}
