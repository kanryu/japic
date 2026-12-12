#ifndef JAPIC_LOADER_H
#define JAPIC_LOADER_H

#include "japic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct japic_plugin_handle_t {
    void *native_handle;
    const japic_plugin_t *plugin;
} japic_plugin_handle_t;

japic_status_t japic_plugin_load(const char *path, japic_plugin_handle_t *handle);
void japic_plugin_unload(japic_plugin_handle_t *handle);
const japic_plugin_t *japic_plugin_loaded(const japic_plugin_handle_t *handle);

#ifdef __cplusplus
}
#endif

#endif
