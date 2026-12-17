#ifndef JAPIC_QUICKJS_CLI_H
#define JAPIC_QUICKJS_CLI_H

#include "japic_loader.h"
#include "japic_quickjs.h"

typedef struct japic_quickjs_cli_state_t {
    japic_quickjs_t engine;
    japic_plugin_handle_t plugins[16];
    size_t plugin_count;
    japic_handle_t plugins_object;
} japic_quickjs_cli_state_t;

#endif
