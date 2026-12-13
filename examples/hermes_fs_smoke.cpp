#include "japic_loader.h"
#include "japic_permissions.h"
#include <jsi/jsi.h>
#include "hermes_script_buffer.h"
#include <iostream>
#include <memory>
#include <string>

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime_with_plugin(
    const char *, japic_plugin_handle_t *, const japic_permissions_t *);
}

int main(int argc, char **argv)
{
    if (argc != 3) return 1;
    try {
        std::string path(argv[2]);
        for (char &value : path) if (value == '\\') value = '/';
        const size_t separator = path.find_last_of('/');
        std::string root(path.data(), separator);
        japic_permissions_t permissions;
        japic_permissions_init(&permissions);
        if (!japic_permissions_allow_fs(&permissions, root.c_str())) return 2;
        japic_plugin_handle_t loaded = {0};
        auto runtime = japic_hermes::create_runtime_with_plugin(
            argv[1], &loaded, &permissions);
        auto eval = [&](const std::string &source) {
            return runtime->evaluateJavaScript(
                std::make_shared<JapicHermesScriptBuffer>(source), "fs-smoke");
        };
        bool success = false;
        try {
            std::string script("japicDemo.readFile(\"");
            script.append(path);
            script.append("\") === \"japic filesystem fixture\\n\"");
            auto value = eval(script);
            success = value.asBool();
        } catch (...) { success = false; }
        try {
            (void)eval("japicDemo.readFile(\"/japic-denied.txt\")");
            success = false;
        } catch (...) {}
        try {
            (void)eval("japicDemo.readFile(\"../japic-denied.txt\")");
            success = false;
        } catch (...) {}
        try {
            (void)eval("japicDemo.readFile(\"japic\\u0000suffix\")");
            success = false;
        } catch (...) {}
        runtime.reset();
        japic_plugin_unload(&loaded);
        std::cout << (success ? "[PASS] Hermes FS permission smoke\n"
                              : "[FAIL] Hermes FS permission smoke\n");
        return success ? 0 : 3;
    } catch (const std::exception &error) {
        std::cout << "[FAIL] Hermes FS smoke: " << error.what() << '\n';
        return 4;
    }
}
