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

static int eval_equals(japic_env_t *env, japic_handle_t exports,
                       const char *script, const char *expected)
{
    uint8_t *result = NULL;
    size_t result_size = 0;
    japic_status_t status = japic_ipc_eval(env, exports,
        (const uint8_t *)script, strlen(script), &result, &result_size);
    int ok = status == JAPIC_OK && result_size == strlen(expected) &&
             memcmp(result, expected, result_size) == 0;
    free(result);
    return ok;
}

static int eval_fails(japic_env_t *env, japic_handle_t exports,
                      const char *script)
{
    uint8_t *result = NULL;
    size_t result_size = 0;
    japic_status_t status = japic_ipc_eval(env, exports,
        (const uint8_t *)script, strlen(script), &result, &result_size);
    free(result);
    return status != JAPIC_OK;
}

static void quote_path(char *out, size_t capacity, const char *path)
{
    size_t i, used = 0;
    for (i = 0; path[i] != '\0' && used + 2 < capacity; ++i) {
        char c = path[i] == '\\' ? '/' : path[i];
        if (c == '"' || c == '\\') out[used++] = '\\';
        out[used++] = c;
    }
    out[used] = '\0';
}

int main(int argc, char **argv)
{
    japic_ipc_listener_t listener; japic_ipc_transport_t transport;
    japic_ipc_process_t process; japic_ipc_hello_response_t hello;
    japic_ipc_control_message_t control; japic_permissions_t permissions;
    japic_env_t env; japic_handle_t exports; japic_status_t status; int exit_code;
    char endpoint[JAPIC_IPC_ENDPOINT_SIZE]; char fixture[1024]; char script[1400];
    if (argc != 7) return 1;
    memset(&listener, 0, sizeof(listener)); memset(&transport, 0, sizeof(transport));
    memset(&process, 0, sizeof(process)); memset(&env, 0, sizeof(env));
#if defined(_WIN32)
    snprintf(endpoint, sizeof(endpoint), "pipe:\\\\.\\pipe\\japic-perm-%lu", (unsigned long)GetCurrentProcessId());
#else
    snprintf(endpoint, sizeof(endpoint), "unix:/tmp/japic-perm-%ld.sock", (long)getpid());
#endif
    status = japic_ipc_listen(endpoint, &listener); CHECK(status == JAPIC_OK);
    status = japic_ipc_process_start(argv[1], japic_ipc_listener_endpoint(&listener), &process); CHECK(status == JAPIC_OK);
    status = japic_ipc_accept(&listener, &transport); CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_send_hello_request(&transport.io, JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_vtable_t), 0, 1); CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_hello_response(&transport.io, &hello); CHECK(status == JAPIC_OK && hello.status == JAPIC_OK);
    japic_permissions_init(&permissions);
    CHECK(japic_permissions_allow_fs(&permissions, argv[3]));
    CHECK(japic_permissions_allow_net(&permissions, "example.com:443"));
    status = japic_ipc_init_with_permissions(&env, &transport, &permissions); CHECK(status == JAPIC_OK);
    status = japic_ipc_load_plugin(&env, argv[2], &exports); CHECK(status == JAPIC_OK);
    quote_path(fixture, sizeof(fixture), argv[4]);
    snprintf(script, sizeof(script), "__japic_eval_target.readFile(\"%s\").startsWith(\"japic filesystem fixture\")", fixture);
    CHECK(eval_equals(&env, exports, script, "true"));
    {
        char denied[1024];
        quote_path(denied, sizeof(denied), argv[5]);
        snprintf(script, sizeof(script), "__japic_eval_target.readFile(\"%s\")", denied);
        CHECK(eval_fails(&env, exports, script));
    }
    status = japic_ipc_load_plugin(&env, argv[6], &exports); CHECK(status == JAPIC_OK);
    CHECK(eval_equals(&env, exports,
        "__japic_eval_target.checkHost('example.com:443')", "allowed"));
    CHECK(eval_fails(&env, exports,
        "__japic_eval_target.checkHost('example.com:80')"));
    status = japic_ipc_rpc_send_shutdown(&transport.io, 2); CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_shutdown_ack(&transport.io, &control); CHECK(status == JAPIC_OK && control.request_id == 2);
    japic_ipc_shutdown(&env); japic_ipc_transport_close(&transport); japic_ipc_listener_close(&listener);
    status = japic_ipc_process_wait(&process, UINT32_MAX, &exit_code); CHECK(status == JAPIC_OK && exit_code == 0);
    return 0;
}
