#include "japic_loader.h"

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <dlfcn.h>
#endif

#include <string.h>

typedef const japic_plugin_t *(*japic_loader_entry_fn)(void);

japic_status_t japic_plugin_load(const char *path, japic_plugin_handle_t *handle)
{
    japic_loader_entry_fn entry;
    const japic_plugin_t *plugin;
    if (path == NULL || handle == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    memset(handle, 0, sizeof(*handle));
#if defined(_WIN32)
    handle->native_handle = (void *)LoadLibraryA(path);
    if (handle->native_handle == NULL) return JAPIC_ERR_ENGINE;
    entry = (japic_loader_entry_fn)(void *)GetProcAddress(
        (HMODULE)handle->native_handle, "japic_plugin_entry");
#else
    handle->native_handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (handle->native_handle == NULL) return JAPIC_ERR_ENGINE;
    entry = (japic_loader_entry_fn)dlsym(handle->native_handle,
                                         "japic_plugin_entry");
#endif
    plugin = entry == NULL ? NULL : entry();
    if (plugin == NULL || japic_plugin_validate(plugin) != JAPIC_OK) {
        japic_plugin_unload(handle);
        return JAPIC_ERR_PROTOCOL;
    }
    handle->plugin = plugin;
    return JAPIC_OK;
}

void japic_plugin_unload(japic_plugin_handle_t *handle)
{
    if (handle == NULL) return;
#if defined(_WIN32)
    if (handle->native_handle != NULL) FreeLibrary((HMODULE)handle->native_handle);
#else
    if (handle->native_handle != NULL) dlclose(handle->native_handle);
#endif
    memset(handle, 0, sizeof(*handle));
}

const japic_plugin_t *japic_plugin_loaded(const japic_plugin_handle_t *handle)
{
    return handle == NULL ? NULL : handle->plugin;
}
