#include "japic_jerryscript.h"
#include "japic_loader.h"
#include "japic_permissions.h"
#include <stdio.h>
#include <string.h>

static void slash_path(char *path) { for (; *path; ++path) if (*path == '\\') *path = '/'; }

int main(int argc, char **argv)
{
    japic_jerryscript_t instance;
    japic_plugin_handle_t loaded = {0};
    japic_permissions_t permissions;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    const japic_plugin_t *plugin;
    char root[512], path[512], source[1400];
    char *separator;
    int result = 0;
    int success = 1;
    if (argc != 3) return 1;
    strncpy(path, argv[2], sizeof(path) - 1u); path[sizeof(path) - 1u] = '\0';
    strncpy(root, path, sizeof(root) - 1u); root[sizeof(root) - 1u] = '\0';
    separator = strrchr(root, '/');
    if (separator == NULL) separator = strrchr(root, '\\');
    if (separator != NULL) *separator = '\0';
    slash_path(root); slash_path(path);
    japic_permissions_init(&permissions);
    if (!japic_permissions_allow_fs(&permissions, root) ||
        japic_plugin_load(argv[1], &loaded) != JAPIC_OK ||
        japic_jerryscript_init_with_permissions(&instance, &permissions) != JAPIC_OK) return 2;
    plugin = japic_plugin_loaded(&loaded);
    if (plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_jerryscript_publish_global(&instance, "japicFs", exports) != JAPIC_OK) return 3;
    snprintf(source, sizeof(source), "japicFs.readFile(\"%s\") === \"japic filesystem fixture\\n\"", path);
    success &= japic_jerryscript_eval_bool(&instance, source, &result) == JAPIC_OK && result;
    success &= japic_jerryscript_eval_bool(&instance, "japicFs.readFile(\"/japic-denied.txt\")", &result) != JAPIC_OK;
    success &= japic_jerryscript_eval_bool(&instance, "japicFs.readFile(\"../japic-denied.txt\")", &result) != JAPIC_OK;
    success &= japic_jerryscript_eval_bool(&instance, "japicFs.readFile(\"japic\\u0000suffix\")", &result) != JAPIC_OK;
    (void)japic_plugin_shutdown(plugin, &instance.env);
    japic_jerryscript_shutdown(&instance);
    japic_plugin_unload(&loaded);
    puts(success ? "[PASS] JerryScript FS permission smoke" : "[FAIL] JerryScript FS permission smoke");
    return success ? 0 : 4;
}
