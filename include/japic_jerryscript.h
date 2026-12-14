#ifndef JAPIC_JERRYSCRIPT_H
#define JAPIC_JERRYSCRIPT_H
#include "japic.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct japic_jerryscript_t { void *adapter_data; japic_env_t env; } japic_jerryscript_t;
japic_status_t japic_jerryscript_init(japic_jerryscript_t *instance);
japic_status_t japic_jerryscript_init_with_permissions(japic_jerryscript_t *, const japic_permissions_t *);
japic_status_t japic_jerryscript_eval_bool(japic_jerryscript_t *, const char *, int *);
japic_status_t japic_jerryscript_run_pending_jobs(japic_jerryscript_t *);
japic_status_t japic_jerryscript_publish_global(japic_jerryscript_t *, const char *, japic_handle_t);
void japic_jerryscript_shutdown(japic_jerryscript_t *instance);
#ifdef __cplusplus
}
#endif
#endif
