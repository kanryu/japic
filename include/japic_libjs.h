#ifndef JAPIC_LIBJS_H
#define JAPIC_LIBJS_H

#include "japic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct japic_libjs_t {
    void *vm;
    void *execution_context;
    void *adapter_data;
    japic_env_t env;
} japic_libjs_t;

japic_status_t japic_libjs_init(japic_libjs_t *instance);
japic_status_t japic_libjs_init_with_permissions(
    japic_libjs_t *instance, const japic_permissions_t *permissions);
void japic_libjs_shutdown(japic_libjs_t *instance);
japic_status_t japic_libjs_eval(japic_libjs_t *instance, japic_handle_t target,
                                const char *script, size_t script_size,
                                uint8_t **result, size_t *result_size);
japic_status_t japic_libjs_publish_global(japic_libjs_t *instance,
                                          const char *name,
                                          japic_handle_t value);

#ifdef __cplusplus
}
#endif

#endif
