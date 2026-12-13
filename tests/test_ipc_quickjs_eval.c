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

static japic_status_t callback_result(japic_env_t *env, japic_handle_t this_value,
                                      const japic_handle_t *argv, size_t argc,
                                      japic_handle_t *result, void *user_data)
{
    static const uint8_t text[] = "callback-result";
    (void)this_value; (void)argv; (void)argc; (void)user_data;
    return japic_create_string(env, text, sizeof(text) - 1u, result);
}

int main(int argc, char **argv)
{
    japic_ipc_listener_t listener; japic_ipc_transport_t transport; japic_ipc_process_t process;
    japic_ipc_hello_response_t hello; japic_ipc_control_message_t control; japic_env_t env;
    japic_handle_t object; uint8_t *result; size_t result_size; japic_status_t status; int exit_code;
    char endpoint[JAPIC_IPC_ENDPOINT_SIZE]; static const uint8_t script[] = "__japic_eval_target.callback()";
    if (argc != 2) return 1;
    memset(&listener,0,sizeof(listener)); memset(&transport,0,sizeof(transport)); memset(&process,0,sizeof(process)); memset(&env,0,sizeof(env));
#if defined(_WIN32)
    snprintf(endpoint,sizeof(endpoint),"pipe:\\\\.\\pipe\\japic-eval-%lu",(unsigned long)GetCurrentProcessId());
#else
    snprintf(endpoint,sizeof(endpoint),"unix:/tmp/japic-eval-%ld.sock",(long)getpid());
#endif
    status=japic_ipc_listen(endpoint,&listener); CHECK(status==JAPIC_OK);
    status=japic_ipc_process_start(argv[1],japic_ipc_listener_endpoint(&listener),&process); CHECK(status==JAPIC_OK);
    status=japic_ipc_accept(&listener,&transport); CHECK(status==JAPIC_OK);
    status=japic_ipc_rpc_send_hello_request(&transport.io,JAPIC_ABI_VERSION,(uint32_t)sizeof(japic_vtable_t),0,1); CHECK(status==JAPIC_OK);
    status=japic_ipc_rpc_read_hello_response(&transport.io,&hello); CHECK(status==JAPIC_OK&&hello.status==JAPIC_OK);
    status=japic_ipc_init(&env,&transport); CHECK(status==JAPIC_OK);
    status=japic_create_object(&env,&object); CHECK(status==JAPIC_OK);
    { japic_property_def_t def={"callback",sizeof("callback")-1u,callback_result,NULL}; status=japic_define_properties(&env,object,&def,1); CHECK(status==JAPIC_OK); }
    status=japic_ipc_eval(&env,object,script,sizeof(script)-1u,&result,&result_size); if(status!=JAPIC_OK) { fprintf(stderr, "eval status=%d\n", (int)status); return 1; }
    CHECK(result_size==strlen("callback-result")&&memcmp(result,"callback-result",result_size)==0); free(result);
    status=japic_ipc_rpc_send_shutdown(&transport.io,2); CHECK(status==JAPIC_OK);
    status=japic_ipc_rpc_read_shutdown_ack(&transport.io,&control); CHECK(status==JAPIC_OK&&control.request_id==2);
    japic_ipc_shutdown(&env); japic_ipc_transport_close(&transport); japic_ipc_listener_close(&listener);
    status=japic_ipc_process_wait(&process,UINT32_MAX,&exit_code); CHECK(status==JAPIC_OK&&exit_code==0); return 0;
}
