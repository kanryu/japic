#include "japic_ipc_backend.h"
#include "japic_ipc_process.h"
#include "japic_ipc_rpc.h"

#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "check failed: %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static japic_status_t callback_create_string(japic_env_t *env, japic_handle_t this_value,
                                             const japic_handle_t *argv, size_t argc,
                                             japic_handle_t *result, void *user_data)
{
    static const uint8_t nested[] = {'n','e','s','t','e','d'};
    (void)this_value; (void)argv; (void)argc; (void)user_data;
    return japic_create_string(env, nested, sizeof(nested), result);
}

int main(int argc, char **argv)
{
    japic_ipc_listener_t listener; japic_ipc_transport_t transport;
    japic_ipc_process_t process; japic_env_t env;
    japic_ipc_hello_response_t response; japic_ipc_control_message_t control;
    japic_status_t status; japic_handle_t string_handle, result_handle, object_handle;
    japic_handle_scope_t *scope = NULL;
    char endpoint[JAPIC_IPC_ENDPOINT_SIZE]; int exit_code = -1;
    static const uint8_t text[] = {'r','p','c',0,'s','t','r'};
    if (argc != 2) return 1;
    memset(&listener,0,sizeof(listener)); memset(&transport,0,sizeof(transport));
    memset(&process,0,sizeof(process)); memset(&env,0,sizeof(env));
#if defined(_WIN32)
    snprintf(endpoint,sizeof(endpoint),"pipe:\\\\.\\pipe\\japic-backend-%lu",(unsigned long)GetCurrentProcessId());
#else
    snprintf(endpoint,sizeof(endpoint),"unix:/tmp/japic-backend-%ld.sock",(long)getpid());
#endif
    status=japic_ipc_listen(endpoint,&listener); CHECK(status==JAPIC_OK);
    status=japic_ipc_process_start(argv[1],japic_ipc_listener_endpoint(&listener),&process); CHECK(status==JAPIC_OK);
    status=japic_ipc_accept(&listener,&transport); CHECK(status==JAPIC_OK);
    status=japic_ipc_rpc_send_hello_request(&transport.io,JAPIC_ABI_VERSION,(uint32_t)sizeof(japic_vtable_t),0,1); CHECK(status==JAPIC_OK);
    status=japic_ipc_rpc_read_hello_response(&transport.io,&response); CHECK(status==JAPIC_OK&&response.status==JAPIC_OK);
    status=japic_ipc_init(&env,&transport); CHECK(status==JAPIC_OK);
    status=japic_begin_scope(&env,&scope); CHECK(status==JAPIC_OK&&scope!=NULL);
    status=japic_create_object(&env,&object_handle); CHECK(status==JAPIC_OK&&object_handle!=JAPIC_INVALID_HANDLE);
    {
        japic_property_def_t def = {"callback", sizeof("callback") - 1u,
                                    callback_create_string, NULL};
        status=japic_define_properties(&env,object_handle,&def,1); CHECK(status==JAPIC_OK);
    }
    status=japic_create_string(&env,text,sizeof(text),&string_handle); CHECK(status==JAPIC_OK&&string_handle!=JAPIC_INVALID_HANDLE);
    status=japic_call(&env,42,JAPIC_INVALID_HANDLE,NULL,0,&result_handle); CHECK(status==JAPIC_OK&&result_handle==0x5000u);
    status=japic_end_scope(&env,scope); CHECK(status==JAPIC_OK);
    status=japic_ipc_rpc_send_shutdown(&transport.io,2); CHECK(status==JAPIC_OK);
    status=japic_ipc_rpc_read_shutdown_ack(&transport.io,&control); CHECK(status==JAPIC_OK&&control.request_id==2);
    japic_ipc_shutdown(&env); japic_ipc_transport_close(&transport); japic_ipc_listener_close(&listener);
    status=japic_ipc_process_wait(&process,UINT32_MAX,&exit_code); CHECK(status==JAPIC_OK&&exit_code==0);
    return 0;
}
