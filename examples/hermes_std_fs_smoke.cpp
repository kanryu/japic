#include "japic.h"
#include "japic_loader.h"
#include "japic_permissions.h"
#include "hermes_script_buffer.h"

#include <jsi/jsi.h>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#if defined(_WIN32)
#    include <direct.h>
#else
#    include <unistd.h>
#endif

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime_with_plugin(
    const char *, japic_plugin_handle_t *, const japic_permissions_t *);
japic_env_t *get_env(facebook::jsi::Runtime &);
japic_status_t publish_global(facebook::jsi::Runtime &, const char *, japic_handle_t);
}

extern "C" const japic_plugin_t *japic_std_fs_plugin(void);

static bool eval_true(facebook::jsi::Runtime &runtime, const std::string &source)
{
    try {
        auto value = runtime.evaluateJavaScript(
            std::make_shared<JapicHermesScriptBuffer>(source), "std-fs-smoke");
        return value.isBool() && value.getBool();
    } catch (...) {
        return false;
    }
}

static void remove_directory(const char *path)
{
#if defined(_WIN32)
    (void)_rmdir(path);
#else
    (void)rmdir(path);
#endif
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 1;
    try {
        std::string fixture(argv[1]);
        for (char &value : fixture)
            if (value == '\\') value = '/';
        const size_t separator = fixture.find_last_of('/');
        if (separator == std::string::npos)
            return 2;
        const std::string root = fixture.substr(0, separator);
        const std::string directory = root + "/japic_hermes_std_dir";
        const std::string sync_directory = root + "/japic_hermes_std_sync_dir";
        const std::string write_file = root + "/japic_hermes_std_write.txt";

        japic_permissions_t permissions;
        japic_permissions_init(&permissions);
        if (!japic_permissions_allow_fs(&permissions, root.c_str()))
            return 3;
        japic_plugin_handle_t loaded = {0};
        auto runtime = japic_hermes::create_runtime_with_plugin(
            nullptr, nullptr, &permissions);
        japic_env_t *env = japic_hermes::get_env(*runtime);
        const japic_plugin_t *plugin = japic_std_fs_plugin();
        japic_handle_t exports = JAPIC_INVALID_HANDLE;
        bool success = env != nullptr && plugin != nullptr &&
                       plugin->initialize(env, &exports) == JAPIC_OK &&
                       japic_hermes::publish_global(*runtime, "japicStdFs", exports) == JAPIC_OK;

        success = success && eval_true(*runtime,
            "japicStdFs.readTextFileSync('" + fixture + "') === 'japic filesystem fixture\\n'");
        success = success && eval_true(*runtime,
            "japicStdFs.readFile('" + fixture + "') === 'japic filesystem fixture\\n'");
        success = success && eval_true(*runtime,
            "japicStdFs.writeTextFileSync('" + write_file + "', 'japic filesystem fixture\\n') === undefined && "
            "japicStdFs.readTextFileSync('" + write_file + "') === 'japic filesystem fixture\\n'");
        success = success && eval_true(*runtime,
            "japicStdFs.mkdirSync('" + sync_directory + "') === undefined && "
            "japicStdFs.statSync('" + sync_directory + "').isDirectory === true");
        success = success && eval_true(*runtime,
            "japicStdFs.statSync('" + fixture + "').isFile === true && "
            "japicStdFs.statSync('" + fixture + "').size > 0");
        success = success && eval_true(*runtime,
            "japicStdFs.readTextFile('" + fixture + "') instanceof Promise");
        success = success && eval_true(*runtime,
            "japicStdFs.stat('" + fixture + "') instanceof Promise");
        success = success && eval_true(*runtime,
            "japicStdFs.writeTextFile('" + write_file + "', 'japic filesystem fixture\\n') instanceof Promise");
        success = success && eval_true(*runtime,
            "japicStdFs.mkdir('" + directory + "') instanceof Promise");
        success = success && !eval_true(*runtime,
            "japicStdFs.mkdir('../japic-denied-dir')");
        success = success && !eval_true(*runtime,
            "japicStdFs.readTextFile('../japic-denied.txt')");

        if (plugin->shutdown != nullptr)
            (void)plugin->shutdown(env);
        runtime.reset();
        japic_plugin_unload(&loaded);
        remove_directory(directory.c_str());
        remove_directory(sync_directory.c_str());
        (void)std::remove(write_file.c_str());
        std::puts(success ? "[PASS] Hermes standard FS smoke"
                          : "[FAIL] Hermes standard FS smoke");
        return success ? 0 : 4;
    } catch (...) {
        return 5;
    }
}
