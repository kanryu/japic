#ifndef JAPIC_IPC_BACKEND_H
#define JAPIC_IPC_BACKEND_H

#include "japic.h"
#include "japic_ipc_transport.h"
#include "japic_permissions.h"

#ifdef __cplusplus
extern "C" {
#endif

japic_status_t japic_ipc_init(japic_env_t *env,
                               japic_ipc_transport_t *transport);
japic_status_t japic_ipc_init_with_permissions(
    japic_env_t *env, japic_ipc_transport_t *transport,
    const japic_permissions_t *permissions);
void japic_ipc_shutdown(japic_env_t *env);
japic_status_t japic_ipc_eval(japic_env_t *env, japic_handle_t target_object,
                              const uint8_t *script, size_t script_size,
                              uint8_t **result, size_t *result_size);
japic_status_t japic_ipc_load_plugin(japic_env_t *env, const char *path,
                                     japic_handle_t *exports);

#ifdef __cplusplus
}
#endif

#endif /* JAPIC_IPC_BACKEND_H */
