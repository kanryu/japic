#include "japic_quickjs.h"
#include "japic_permissions.h"

#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
#  include <direct.h>
#else
#  include <unistd.h>
#endif

const japic_plugin_t *japic_std_fs_plugin(void);

static void remove_test_directory(const char *path)
{
#if defined(_WIN32)
    (void)_rmdir(path);
#else
    (void)rmdir(path);
#endif
}

int main(int argc, char **argv)
{
    japic_quickjs_t instance;
    japic_permissions_t permissions;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    const japic_plugin_t *plugin;
    char root[512];
    char directory[512];
    char sync_directory[512];
    char write_file[512];
    char source[1200];
    char *separator;
    int result = 0;
    int success;

    if (argc != 2) return 1;
    strncpy(root, argv[1], sizeof(root) - 1u);
    root[sizeof(root) - 1u] = '\0';
    separator = strrchr(root, '/');
    if (separator == NULL) separator = strrchr(root, '\\');
    if (separator != NULL) *separator = '\0';
    snprintf(directory, sizeof(directory), "%s/japic_std_test_dir", root);
    snprintf(sync_directory, sizeof(sync_directory), "%s/japic_std_sync_dir", root);
    snprintf(write_file, sizeof(write_file), "%s/japic_std_write.txt", root);

    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_fs(&permissions, root) ||
        japic_quickjs_init_with_permissions(&instance, &permissions) != JAPIC_OK)
        return 2;
    plugin = japic_std_fs_plugin();
    if (plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_quickjs_publish_global(&instance, "japicStdFs", exports) != JAPIC_OK)
        return 3;

    snprintf(source, sizeof(source),
             "japicStdFs.readTextFileSync(\"%s\") === "
             "\"japic filesystem fixture\\n\"",
             argv[1]);
    success = japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.readFile(\"%s\") === "
             "\"japic filesystem fixture\\n\"",
             argv[1]);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.writeTextFileSync(\"%s\", "
             "\"japic filesystem fixture\\n\") === undefined && "
             "japicStdFs.readTextFileSync(\"%s\") === "
             "\"japic filesystem fixture\\n\"",
             write_file, write_file);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.mkdirSync(\"%s\") === undefined && "
             "japicStdFs.statSync(\"%s\").isDirectory === true",
             sync_directory, sync_directory);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.readTextFile(\"%s\") instanceof Promise", argv[1]);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "globalThis.__stdText = undefined; "
             "japicStdFs.readTextFile(\"%s\").then(v => { __stdText = v; }); true",
             argv[1]);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success = success && japic_quickjs_run_pending_jobs(&instance) == JAPIC_OK;
    success = success && japic_quickjs_eval_bool(
        &instance, "__stdText === 'japic filesystem fixture\\n'", &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.statSync(\"%s\").isFile === true && "
             "japicStdFs.statSync(\"%s\").size > 0",
             argv[1], argv[1]);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "globalThis.__stdStat = undefined; "
             "japicStdFs.stat(\"%s\").then(v => { __stdStat = v; }); true",
             argv[1]);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success = success && japic_quickjs_run_pending_jobs(&instance) == JAPIC_OK;
    success = success && japic_quickjs_eval_bool(
        &instance, "__stdStat.isFile === true && __stdStat.size > 0", &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "globalThis.__writeDone = false; "
             "japicStdFs.writeTextFile(\"%s\", "
             "\"japic filesystem fixture\\n\").then(() => { __writeDone = true; }); true",
             write_file);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success = success && japic_quickjs_run_pending_jobs(&instance) == JAPIC_OK;
    success = success && japic_quickjs_eval_bool(
        &instance, "__writeDone === true", &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "globalThis.__mkdirDone = false; "
             "japicStdFs.mkdir(\"%s\").then(() => { __mkdirDone = true; }); true",
             directory);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success = success && japic_quickjs_run_pending_jobs(&instance) == JAPIC_OK;
    snprintf(source, sizeof(source),
             "__mkdirDone === true && japicStdFs.statSync(\"%s\").isDirectory === true",
             directory);
    success = success && japic_quickjs_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success = success && japic_quickjs_eval_bool(
        &instance, "japicStdFs.mkdir('../japic-denied-dir')", &result) != JAPIC_OK;
    success = success && japic_quickjs_eval_bool(
        &instance, "japicStdFs.readTextFile(\"../japic-denied.txt\") instanceof Promise",
        &result) != JAPIC_OK;

    (void)japic_plugin_shutdown(plugin, &instance.env);
    japic_quickjs_shutdown(&instance);
    remove_test_directory(directory);
    remove_test_directory(sync_directory);
    (void)remove(write_file);
    puts(success ? "[PASS] QuickJS standard FS smoke"
                 : "[FAIL] QuickJS standard FS smoke");
    return success ? 0 : 4;
}
