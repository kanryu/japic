#ifndef JAPIC_CLI_COMMON_H
#define JAPIC_CLI_COMMON_H

#include "japic.h"
#include "japic_permissions.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef japic_status_t (*japic_cli_eval_fn)(void *state,
                                            const char *source,
                                            size_t source_size);
typedef void (*japic_cli_shutdown_fn)(void *state);
typedef japic_status_t (*japic_cli_configure_fn)(
    void *state, const japic_permissions_t *permissions);
typedef japic_status_t (*japic_cli_bundle_fn)(void *state, const char *name);
typedef japic_status_t (*japic_cli_plugin_fn)(void *state, const char *path);

typedef struct japic_cli_engine_t {
    void *state;
    japic_cli_eval_fn eval;
    japic_cli_shutdown_fn shutdown;
    japic_cli_configure_fn configure;
    japic_cli_bundle_fn bundle;
    japic_cli_plugin_fn plugin;
} japic_cli_engine_t;

/* Returns 0 on success, 2 for command-line errors, and 1 for I/O/engine errors. */
int japic_cli_main(int argc, char **argv, japic_cli_engine_t *engine);

#ifdef __cplusplus
}
#endif

#endif /* JAPIC_CLI_COMMON_H */
