#ifndef JAPIC_IPC_TRANSPORT_H
#define JAPIC_IPC_TRANSPORT_H

#include "japic_ipc.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct japic_ipc_transport_t {
    japic_ipc_io_t io;
} japic_ipc_transport_t;

#define JAPIC_IPC_ENDPOINT_SIZE 256u

typedef struct japic_ipc_listener_t {
    void *userdata;
    char endpoint[JAPIC_IPC_ENDPOINT_SIZE];
} japic_ipc_listener_t;

/* Create two connected byte-stream endpoints for loopback and tests.
 * POSIX uses socketpair(AF_UNIX); Windows uses two anonymous pipes. */
japic_status_t japic_ipc_transport_pair(
    japic_ipc_transport_t *first,
    japic_ipc_transport_t *second);

void japic_ipc_transport_close(japic_ipc_transport_t *transport);

japic_status_t japic_ipc_listen(const char *endpoint,
                                japic_ipc_listener_t *listener);
japic_status_t japic_ipc_accept(japic_ipc_listener_t *listener,
                                japic_ipc_transport_t *transport);
japic_status_t japic_ipc_connect(const char *endpoint,
                                 japic_ipc_transport_t *transport);
const char *japic_ipc_listener_endpoint(const japic_ipc_listener_t *listener);
void japic_ipc_listener_close(japic_ipc_listener_t *listener);

#ifdef __cplusplus
}
#endif

#endif /* JAPIC_IPC_TRANSPORT_H */
