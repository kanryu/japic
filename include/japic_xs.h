#ifndef JAPIC_XS_H
#define JAPIC_XS_H

#include "japic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct japic_xs_t {
    void *machine;
    void *adapter_data;
    japic_env_t env;
} japic_xs_t;

japic_status_t japic_xs_init(japic_xs_t *instance);
japic_status_t japic_xs_init_with_permissions(
    japic_xs_t *instance, const japic_permissions_t *permissions);
void japic_xs_shutdown(japic_xs_t *instance);
japic_status_t japic_xs_eval(japic_xs_t *instance, japic_handle_t target,
                             const char *script, size_t script_size,
                             uint8_t **result, size_t *result_size);
japic_status_t japic_xs_publish_global(japic_xs_t *instance,
                                       const char *name,
                                       japic_handle_t value);

#ifdef __cplusplus
}
#endif

#endif
