#include "japic_loader.h"
#include "japic_permissions.h"
#include <jsi/jsi.h>
#include <iostream>
#include <memory>
#include <string>

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime_with_plugin(
    const char *, japic_plugin_handle_t *, const japic_permissions_t *);
}

static std::string slash_path(std::string path)
{
    for (char &value : path) if (value == '\\') value = '/';
    return path;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 1;
    try {
        std::string path = slash_path(argv[2]);
        std::string root = path.substr(0, path.find_last_of('/'));
        japic_permissions_t permissions;
        japic_permissions_init(&permissions);
        if (!japic_permissions_allow_fs(&permissions, root.c_str())) return 2;
        japic_plugin_handle_t loaded = {0};
        auto runtime = japic_hermes::create_runtime_with_plugin(
            argv[1], &loaded, &permissions);
        auto eval = [&](const std::string &source) {
            return runtime->evaluateJavaScript(
                std::make_shared<facebook::jsi::StringBuffer>(source), "fs-smoke");
        };
        bool success = false;
        try {
            auto value = eval("japicDemo.readFile(\"" + path +
                              "\") === \"japic filesystem fixture\\n\"");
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
