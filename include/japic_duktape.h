#ifndef JAPIC_DUKTAPE_H
#define JAPIC_DUKTAPE_H

#include "japic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct japic_duktape_t {
    void *context;
    void *adapter_data;
    japic_env_t env;
} japic_duktape_t;

japic_status_t japic_duktape_init(japic_duktape_t *instance);
japic_status_t japic_duktape_init_with_permissions(
    japic_duktape_t *instance, const japic_permissions_t *permissions);
void japic_duktape_shutdown(japic_duktape_t *instance);
japic_status_t japic_duktape_eval_bool(japic_duktape_t *instance,
                                       const char *source, int *result);
japic_status_t japic_duktape_publish_global(japic_duktape_t *instance,
                                            const char *name,
                                            japic_handle_t value);

#ifdef __cplusplus
}
#endif

#endif
