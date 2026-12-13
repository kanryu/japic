#ifndef JAPIC_IPC_PROCESS_H
#define JAPIC_IPC_PROCESS_H

#include "japic.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct japic_ipc_process_t {
    void *userdata;
} japic_ipc_process_t;

japic_status_t japic_ipc_process_start(const char *executable,
                                       const char *endpoint,
                                       japic_ipc_process_t *process);
japic_status_t japic_ipc_process_wait(japic_ipc_process_t *process,
                                      uint32_t timeout_ms,
                                      int *exit_code);
void japic_ipc_process_close(japic_ipc_process_t *process);

#ifdef __cplusplus
}
#endif

#endif /* JAPIC_IPC_PROCESS_H */
