#include "japic_ipc_process.h"
#include "japic_ipc_rpc.h"
#include "japic_ipc_transport.h"

#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

#define CHECK(condition) do { if (!(condition)) return 1; } while (0)

int main(int argc, char **argv)
{
    japic_ipc_listener_t listener;
    japic_ipc_transport_t transport;
    japic_ipc_process_t process;
    japic_ipc_hello_request_t hello;
    japic_ipc_hello_response_t response;
    japic_ipc_control_message_t control;
    japic_status_t status;
    int exit_code = -1;
    char endpoint[JAPIC_IPC_ENDPOINT_SIZE];
    if (argc != 2) return 1;
    memset(&listener, 0, sizeof(listener)); memset(&transport, 0, sizeof(transport));
    memset(&process, 0, sizeof(process));
#if defined(_WIN32)
    snprintf(endpoint, sizeof(endpoint), "pipe:\\\\.\\pipe\\japic-worker-%lu",
             (unsigned long)GetCurrentProcessId());
#else
    snprintf(endpoint, sizeof(endpoint), "unix:/tmp/japic-worker-%ld.sock", (long)getpid());
#endif
    status = japic_ipc_listen(endpoint, &listener); CHECK(status == JAPIC_OK);
    status = japic_ipc_process_start(argv[1], japic_ipc_listener_endpoint(&listener), &process);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_accept(&listener, &transport); CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_send_hello_request(&transport.io, JAPIC_ABI_VERSION,
                                              (uint32_t)sizeof(japic_vtable_t), 0, 1);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_hello_response(&transport.io, &response);
    CHECK(status == JAPIC_OK && response.status == JAPIC_OK && response.request_id == 1);
    status = japic_ipc_rpc_send_ping(&transport.io, 2); CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_pong(&transport.io, &control);
    CHECK(status == JAPIC_OK && control.request_id == 2);
    status = japic_ipc_rpc_send_shutdown(&transport.io, 3); CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_shutdown_ack(&transport.io, &control);
    CHECK(status == JAPIC_OK && control.request_id == 3);
    japic_ipc_transport_close(&transport); japic_ipc_listener_close(&listener);
    status = japic_ipc_process_wait(&process, UINT32_MAX, &exit_code);
    CHECK(status == JAPIC_OK && exit_code == 0);
    (void)hello;
    return 0;
}
