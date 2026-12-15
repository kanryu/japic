#include "japic_libjs.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
#    include <direct.h>
#else
#    include <unistd.h>
#endif

extern "C" const japic_plugin_t *japic_std_fs_plugin(void);

static bool eval_is_true(japic_libjs_t *instance, const char *source)
{
    uint8_t *result = nullptr;
    size_t result_size = 0;
    const auto status = japic_libjs_eval(instance, JAPIC_INVALID_HANDLE, source,
                                         std::strlen(source), &result, &result_size);
    const bool success = status == JAPIC_OK && result_size == 4 &&
                         std::memcmp(result, "true", 4) == 0;
    std::free(result);
    return success;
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

    char fixture[512];
    std::strncpy(fixture, argv[1], sizeof(fixture) - 1);
    fixture[sizeof(fixture) - 1] = '\0';
    for (char *cursor = fixture; *cursor; ++cursor) {
        if (*cursor == '\\')
            *cursor = '/';
    }

    char root[512];
    std::strncpy(root, fixture, sizeof(root) - 1);
    root[sizeof(root) - 1] = '\0';
    if (char *separator = std::strrchr(root, '/'))
        *separator = '\0';

    char directory[512];
    char sync_directory[512];
    char write_file[512];
    std::snprintf(directory, sizeof(directory), "%s/japic_libjs_std_dir", root);
    std::snprintf(sync_directory, sizeof(sync_directory), "%s/japic_libjs_std_sync_dir", root);
    std::snprintf(write_file, sizeof(write_file), "%s/japic_libjs_std_write.txt", root);

    japic_permissions_t permissions;
    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_fs(&permissions, root))
        return 2;

    japic_libjs_t instance {};
    if (japic_libjs_init_with_permissions(&instance, &permissions) != JAPIC_OK)
        return 3;

    const japic_plugin_t *plugin = japic_std_fs_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    bool success = plugin != nullptr && plugin->initialize != nullptr &&
                   plugin->initialize(&instance.env, &exports) == JAPIC_OK &&
                   japic_libjs_publish_global(&instance, "japicStdFs", exports) == JAPIC_OK;

    char source[1600];
    std::snprintf(source, sizeof(source),
                  "japicStdFs.readTextFileSync('%s') === 'japic filesystem fixture\\n'",
                  fixture);
    success = success && eval_is_true(&instance, source);
    std::snprintf(source, sizeof(source),
                  "japicStdFs.readFile('%s') === 'japic filesystem fixture\\n'",
                  fixture);
    success = success && eval_is_true(&instance, source);
    std::snprintf(source, sizeof(source),
                  "japicStdFs.writeTextFileSync('%s', 'japic filesystem fixture\\n') === undefined && "
                  "japicStdFs.readTextFileSync('%s') === 'japic filesystem fixture\\n'",
                  write_file, write_file);
    success = success && eval_is_true(&instance, source);
    std::snprintf(source, sizeof(source),
                  "japicStdFs.mkdirSync('%s') === undefined && "
                  "japicStdFs.statSync('%s').isDirectory === true",
                  sync_directory, sync_directory);
    success = success && eval_is_true(&instance, source);
    std::snprintf(source, sizeof(source),
                  "japicStdFs.statSync('%s').isFile === true && "
                  "japicStdFs.statSync('%s').size > 0",
                  fixture, fixture);
    success = success && eval_is_true(&instance, source);

    std::snprintf(source, sizeof(source), "japicStdFs.readTextFile('%s') instanceof Promise", fixture);
    success = success && eval_is_true(&instance, source);
    std::snprintf(source, sizeof(source), "japicStdFs.stat('%s') instanceof Promise", fixture);
    success = success && eval_is_true(&instance, source);
    std::snprintf(source, sizeof(source), "japicStdFs.writeTextFile('%s', 'japic filesystem fixture\\n') instanceof Promise", write_file);
    success = success && eval_is_true(&instance, source);
    std::snprintf(source, sizeof(source), "japicStdFs.mkdir('%s') instanceof Promise", directory);
    success = success && eval_is_true(&instance, source);

    success = success && !eval_is_true(&instance, "japicStdFs.mkdir('../japic-denied-dir')");
    success = success && !eval_is_true(&instance, "japicStdFs.readTextFile('../japic-denied.txt')");

    if (plugin != nullptr && plugin->shutdown != nullptr)
        (void)plugin->shutdown(&instance.env);
    japic_libjs_shutdown(&instance);
    remove_directory(directory);
    remove_directory(sync_directory);
    (void)std::remove(write_file);

    std::puts(success ? "[PASS] LibJS standard FS smoke" : "[FAIL] LibJS standard FS smoke");
    return success ? 0 : 4;
}
