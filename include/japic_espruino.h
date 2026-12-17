#ifndef JAPIC_ESPRUINO_H
#define JAPIC_ESPRUINO_H

#include "japic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct japic_espruino_t {
    void *instance;
    void *adapter_data;
    japic_env_t env;
} japic_espruino_t;

japic_status_t japic_espruino_init(japic_espruino_t *instance);
japic_status_t japic_espruino_init_with_permissions(
    japic_espruino_t *instance, const japic_permissions_t *permissions);
void japic_espruino_shutdown(japic_espruino_t *instance);
japic_status_t japic_espruino_get_property(japic_espruino_t *instance,
                                           japic_handle_t object,
                                           const char *name,
                                           size_t name_size,
                                           japic_handle_t *result);
japic_status_t japic_espruino_publish_global(japic_espruino_t *instance,
                                             const char *name,
                                             japic_handle_t value);
japic_status_t japic_espruino_eval(japic_espruino_t *instance,
                                   japic_handle_t target,
                                   const char *script, size_t script_size,
                                   uint8_t **result, size_t *result_size);

#ifdef __cplusplus
}
#endif

#endif
