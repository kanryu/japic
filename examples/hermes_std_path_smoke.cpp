#include "japic.h"
#include "japic_loader.h"
#include "hermes_script_buffer.h"

#include <jsi/jsi.h>
#include <cstdio>
#include <memory>
#include <string>

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime();
japic_env_t *get_env(facebook::jsi::Runtime &);
japic_status_t publish_global(facebook::jsi::Runtime &, const char *, japic_handle_t);
}

extern "C" const japic_plugin_t *japic_std_path_plugin(void);

static bool eval_true(facebook::jsi::Runtime &runtime, const char *source)
{
    try {
        auto value = runtime.evaluateJavaScript(
            std::make_shared<JapicHermesScriptBuffer>(source), "std-path-smoke");
        return value.isBool() && value.getBool();
    } catch (...) {
        return false;
    }
}

int main()
{
    try {
        auto runtime = japic_hermes::create_runtime();
        japic_env_t *env = japic_hermes::get_env(*runtime);
        const japic_plugin_t *plugin = japic_std_path_plugin();
        japic_handle_t exports = JAPIC_INVALID_HANDLE;
        bool success = env != nullptr && plugin != nullptr &&
                       plugin->initialize(env, &exports) == JAPIC_OK &&
                       japic_hermes::publish_global(*runtime, "japicStdPath", exports) == JAPIC_OK;
        success = success && eval_true(*runtime,
            "japicStdPath.join('a', '.', 'b', '..', 'c') === 'a/c'");
        success = success && eval_true(*runtime,
            "japicStdPath.join('', 'a', '', 'b') === 'a/b'");
        success = success && eval_true(*runtime,
            "japicStdPath.normalize('/a//b/../c') === '/a/c'");
        success = success && eval_true(*runtime,
            "japicStdPath.normalize('') === '.' && "
            "japicStdPath.normalize('a/../../b') === '../b'");
        success = success && eval_true(*runtime,
            "japicStdPath.basename('/tmp/example.txt') === 'example.txt' && "
            "japicStdPath.dirname('/tmp/example.txt') === '/tmp' && "
            "japicStdPath.basename('/tmp/example.txt/') === 'example.txt' && "
            "japicStdPath.dirname('/tmp/example.txt/') === '/tmp'");
        success = success && eval_true(*runtime,
            "japicStdPath.extname('/tmp/example.txt') === '.txt' && "
            "japicStdPath.extname('/tmp/.gitignore') === '' && "
            "japicStdPath.extname('/tmp/README') === '' && "
            "japicStdPath.isAbsolute('/tmp/example.txt') === true");
        success = success && eval_true(*runtime,
            "japicStdPath.resolve('japic-path-test').endsWith('/japic-path-test')");
        if (plugin->shutdown != nullptr)
            (void)plugin->shutdown(env);
        runtime.reset();
        std::puts(success ? "[PASS] Hermes standard path smoke"
                          : "[FAIL] Hermes standard path smoke");
        return success ? 0 : 1;
    } catch (...) {
        return 2;
    }
}
