#include "japic_duktape.h"
#include "japic_permissions.h"

#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
#  include <direct.h>
#else
#  include <unistd.h>
#endif

const japic_plugin_t *japic_std_fs_plugin(void);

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
    japic_duktape_t instance;
    japic_permissions_t permissions;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    const japic_plugin_t *plugin;
    char root[512], directory[512], sync_directory[512], write_file[512], source[1400];
    char *separator;
    int result = 0;
    int success = 1;

    if (argc != 2) return 1;
    strncpy(root, argv[1], sizeof(root) - 1u);
    root[sizeof(root) - 1u] = '\0';
    separator = strrchr(root, '/');
    if (separator == NULL) separator = strrchr(root, '\\');
    if (separator != NULL) *separator = '\0';
    snprintf(directory, sizeof(directory), "%s/japic_duktape_std_dir", root);
    snprintf(sync_directory, sizeof(sync_directory), "%s/japic_duktape_sync_dir", root);
    snprintf(write_file, sizeof(write_file), "%s/japic_duktape_write.txt", root);

    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_fs(&permissions, root) ||
        japic_duktape_init_with_permissions(&instance, &permissions) != JAPIC_OK)
        return 2;
    plugin = japic_std_fs_plugin();
    if (plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_duktape_publish_global(&instance, "japicStdFs", exports) != JAPIC_OK)
        return 3;

    snprintf(source, sizeof(source),
             "japicStdFs.readFile('%s') === 'japic filesystem fixture\\n' && "
             "japicStdFs.readTextFileSync('%s') === 'japic filesystem fixture\\n'",
             argv[1], argv[1]);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "(function(){var ok=false;japicStdFs.readTextFile('%s').then(function(v){ok=v==='japic filesystem fixture\\n';});return ok;})()",
             argv[1]);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.writeTextFileSync('%s','japic filesystem fixture\\n') === undefined && "
             "japicStdFs.readTextFileSync('%s') === 'japic filesystem fixture\\n'",
             write_file, write_file);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.statSync('%s').isFile === true && japicStdFs.statSync('%s').size > 0",
             argv[1], argv[1]);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "(function(){var ok=false;japicStdFs.stat('%s').then(function(v){ok=v.isFile===true&&v.size>0;});return ok;})()",
             argv[1]);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.mkdirSync('%s') === undefined && japicStdFs.statSync('%s').isDirectory === true",
             sync_directory, sync_directory);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "(function(){var ok=false;japicStdFs.writeTextFile('%s','japic filesystem fixture\\n').then(function(){ok=true;});return ok;})()",
             write_file);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "(function(){var ok=false;japicStdFs.mkdir('%s').then(function(){ok=true;});return ok;})()",
             directory);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source),
             "japicStdFs.statSync('%s').isDirectory === true",
             directory);
    success &= japic_duktape_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success &= japic_duktape_eval_bool(&instance,
        "japicStdFs.mkdir('../japic-denied-dir')", &result) != JAPIC_OK;
    success &= japic_duktape_eval_bool(&instance,
        "japicStdFs.readTextFile('../japic-denied.txt')", &result) != JAPIC_OK;

    (void)japic_plugin_shutdown(plugin, &instance.env);
    japic_duktape_shutdown(&instance);
    remove_directory(directory);
    remove_directory(sync_directory);
    (void)remove(write_file);
    puts(success ? "[PASS] Duktape standard FS smoke"
                 : "[FAIL] Duktape standard FS smoke");
    return success ? 0 : 4;
}
