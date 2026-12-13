#include "japic_ipc_backend.h"
#include "japic_ipc_process.h"
#include "japic_ipc_rpc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "check failed: %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

int main(int argc, char **argv)
{
    japic_ipc_listener_t listener;
    japic_ipc_transport_t transport;
    japic_ipc_process_t process;
    japic_ipc_hello_response_t hello;
    japic_ipc_control_message_t control;
    japic_env_t env;
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    uint8_t *result = NULL;
    size_t result_size = 0;
    japic_status_t status;
    int exit_code;
    char endpoint[JAPIC_IPC_ENDPOINT_SIZE];
    static const uint8_t script[] = "__japic_eval_target.hello()";

    if (argc != 3) return 1;
    memset(&listener, 0, sizeof(listener));
    memset(&transport, 0, sizeof(transport));
    memset(&process, 0, sizeof(process));
    memset(&env, 0, sizeof(env));
#if defined(_WIN32)
    snprintf(endpoint, sizeof(endpoint), "pipe:\\\\.\\pipe\\japic-plugin-%lu",
             (unsigned long)GetCurrentProcessId());
#else
    snprintf(endpoint, sizeof(endpoint), "unix:/tmp/japic-plugin-%ld.sock",
             (long)getpid());
#endif
    status = japic_ipc_listen(endpoint, &listener);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_process_start(argv[1], japic_ipc_listener_endpoint(&listener),
                                     &process);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_accept(&listener, &transport);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_send_hello_request(&transport.io, JAPIC_ABI_VERSION,
                                              (uint32_t)sizeof(japic_vtable_t), 0, 1);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_hello_response(&transport.io, &hello);
    CHECK(status == JAPIC_OK && hello.status == JAPIC_OK);
    status = japic_ipc_init(&env, &transport);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_load_plugin(&env, argv[2], &exports);
    CHECK(status == JAPIC_OK && exports != JAPIC_INVALID_HANDLE);
    status = japic_ipc_eval(&env, exports, script, sizeof(script) - 1u,
                            &result, &result_size);
    CHECK(status == JAPIC_OK);
    CHECK(result_size == 2u && memcmp(result, "ok", 2u) == 0);
    free(result);
    status = japic_ipc_rpc_send_shutdown(&transport.io, 2);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_shutdown_ack(&transport.io, &control);
    CHECK(status == JAPIC_OK && control.request_id == 2);
    japic_ipc_shutdown(&env);
    japic_ipc_transport_close(&transport);
    japic_ipc_listener_close(&listener);
    status = japic_ipc_process_wait(&process, UINT32_MAX, &exit_code);
    CHECK(status == JAPIC_OK && exit_code == 0);
    return 0;
}
