#include "japic_loader.h"

#include <stdio.h>

int main(int argc, char **argv)
{
    japic_plugin_handle_t handle;
    const japic_plugin_t *plugin;
    if (argc != 2 || japic_plugin_load(argv[1], &handle) != JAPIC_OK) return 1;
    plugin = japic_plugin_loaded(&handle);
    if (plugin == NULL || plugin->name_size != sizeof("japic-demo") - 1u) {
        japic_plugin_unload(&handle);
        return 2;
    }
    printf("[PASS] loaded plugin: %.*s\n", (int)plugin->name_size, plugin->name);
    japic_plugin_unload(&handle);
    puts("[PASS] plugin unloaded");
    return 0;
}
