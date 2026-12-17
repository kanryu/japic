#ifndef JAPIC_QUICKJS_H
#define JAPIC_QUICKJS_H

#include "japic.h"
#include "japic_std_modules.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct japic_quickjs_t {
    void *runtime;
    void *context;
    void *adapter_data;
    japic_env_t env;
} japic_quickjs_t;

japic_status_t japic_quickjs_init(japic_quickjs_t *instance);
japic_status_t japic_quickjs_init_with_permissions(
    japic_quickjs_t *instance,
    const japic_permissions_t *permissions);
void japic_quickjs_shutdown(japic_quickjs_t *instance);
japic_status_t japic_quickjs_eval_bool(japic_quickjs_t *instance,
                                       const char *source, int *result);
japic_status_t japic_quickjs_run_pending_jobs(japic_quickjs_t *instance);
japic_status_t japic_quickjs_eval_module(japic_quickjs_t *instance,
                                         const char *source);
japic_status_t japic_quickjs_eval_module_n(japic_quickjs_t *instance,
                                           const char *source,
                                           size_t source_size);
japic_status_t japic_quickjs_publish_global(japic_quickjs_t *instance,
                                            const char *name,
                                            japic_handle_t value);


#ifdef __cplusplus
}
#endif

#endif /* JAPIC_QUICKJS_H */
