#ifndef JAPIC_IPC_WORKER_H
#define JAPIC_IPC_WORKER_H

#include "japic_ipc.h"
#include "japic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef japic_status_t (*japic_ipc_worker_init_fn)(void *engine);
typedef void (*japic_ipc_worker_shutdown_fn)(void *engine);
typedef japic_env_t *(*japic_ipc_worker_get_env_fn)(void *engine);
typedef japic_status_t (*japic_ipc_worker_eval_fn)(
    void *engine, japic_handle_t target, const char *script, size_t script_size,
    uint8_t **result, size_t *result_size);

typedef struct japic_ipc_worker_hooks_t {
    void *engine;
    japic_ipc_worker_init_fn init;
    japic_ipc_worker_shutdown_fn shutdown;
    japic_ipc_worker_get_env_fn get_env;
    japic_ipc_worker_eval_fn eval;
} japic_ipc_worker_hooks_t;

japic_status_t japic_ipc_worker_run(const char *endpoint,
                                    const japic_ipc_worker_hooks_t *hooks);

#ifdef __cplusplus
}
#endif

#endif
