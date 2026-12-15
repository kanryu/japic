#include "japic_jerryscript.h"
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
    japic_jerryscript_t instance;
    japic_permissions_t permissions;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    const japic_plugin_t *plugin;
    char root[512], directory[512], sync_directory[512], write_file[512], source[1500];
    char *separator;
    int result = 0, success = 1;
    if (argc != 2) return 1;
    strncpy(root, argv[1], sizeof(root) - 1u); root[sizeof(root) - 1u] = '\0';
    separator = strrchr(root, '/'); if (!separator) separator = strrchr(root, '\\');
    if (separator) *separator = '\0';
    snprintf(directory, sizeof(directory), "%s/japic_jerry_std_dir", root);
    snprintf(sync_directory, sizeof(sync_directory), "%s/japic_jerry_sync_dir", root);
    snprintf(write_file, sizeof(write_file), "%s/japic_jerry_write.txt", root);
    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_fs(&permissions, root) ||
        japic_jerryscript_init_with_permissions(&instance, &permissions) != JAPIC_OK) return 2;
    plugin = japic_std_fs_plugin();
    if (plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_jerryscript_publish_global(&instance, "japicStdFs", exports) != JAPIC_OK) return 3;
    snprintf(source, sizeof(source), "japicStdFs.readFile('%s') === 'japic filesystem fixture\\n' && japicStdFs.readTextFileSync('%s') === 'japic filesystem fixture\\n'", argv[1], argv[1]);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source), "globalThis.__stdText=undefined;japicStdFs.readTextFile('%s').then(function(v){__stdText=v;});true", argv[1]);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success &= japic_jerryscript_run_pending_jobs(&instance) == JAPIC_OK;
    success &= japic_jerryscript_eval_bool(&instance, "__stdText==='japic filesystem fixture\\n'", &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source), "japicStdFs.writeTextFileSync('%s','japic filesystem fixture\\n')===undefined && japicStdFs.statSync('%s').isFile===true && japicStdFs.statSync('%s').size>0", write_file, write_file, write_file);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source), "globalThis.__stdStat=undefined;japicStdFs.stat('%s').then(function(v){__stdStat=v;});true", argv[1]);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success &= japic_jerryscript_run_pending_jobs(&instance) == JAPIC_OK;
    success &= japic_jerryscript_eval_bool(&instance, "__stdStat.isFile===true&&__stdStat.size>0", &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source), "japicStdFs.mkdirSync('%s')===undefined&&japicStdFs.statSync('%s').isDirectory===true", sync_directory, sync_directory);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source), "globalThis.__writeDone=false;japicStdFs.writeTextFile('%s','japic filesystem fixture\\n').then(function(){__writeDone=true;});true", write_file);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success &= japic_jerryscript_run_pending_jobs(&instance) == JAPIC_OK;
    success &= japic_jerryscript_eval_bool(&instance, "__writeDone===true", &result) == JAPIC_OK && result;
    snprintf(source, sizeof(source), "globalThis.__mkdirDone=false;japicStdFs.mkdir('%s').then(function(){__mkdirDone=true;});true", directory);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success &= japic_jerryscript_run_pending_jobs(&instance) == JAPIC_OK;
    snprintf(source, sizeof(source), "__mkdirDone===true&&japicStdFs.statSync('%s').isDirectory===true", directory);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success &= japic_jerryscript_eval_bool(&instance, "japicStdFs.mkdir('../japic-denied-dir')", &result) != JAPIC_OK;
    success &= japic_jerryscript_eval_bool(&instance, "japicStdFs.readTextFile('../japic-denied.txt')", &result) != JAPIC_OK;
    (void)japic_plugin_shutdown(plugin, &instance.env); japic_jerryscript_shutdown(&instance);
    remove_directory(directory); remove_directory(sync_directory); (void)remove(write_file);
    puts(success ? "[PASS] JerryScript standard FS smoke" : "[FAIL] JerryScript standard FS smoke");
    return success ? 0 : 4;
}
