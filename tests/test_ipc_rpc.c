#include "japic_ipc_rpc.h"
#include "japic_ipc_transport.h"

#include <string.h>

#define CHECK(condition) do { if (!(condition)) return 1; } while (0)

int main(void)
{
    japic_ipc_transport_t host, worker;
    japic_ipc_hello_request_t request;
    japic_ipc_hello_response_t response;
    japic_ipc_control_message_t control;
    japic_status_t status;
    memset(&host, 0, sizeof(host)); memset(&worker, 0, sizeof(worker));
    memset(&request, 0, sizeof(request)); memset(&response, 0, sizeof(response));
    memset(&control, 0, sizeof(control));
    status = japic_ipc_transport_pair(&host, &worker);
    CHECK(status == JAPIC_OK);

    status = japic_ipc_rpc_send_hello_request(&host.io, JAPIC_ABI_VERSION,
                                              (uint32_t)sizeof(japic_vtable_t),
                                              0, 1);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_hello_request(&worker.io, &request);
    CHECK(status == JAPIC_OK && request.abi_version == JAPIC_ABI_VERSION);
    CHECK(request.vtable_size == sizeof(japic_vtable_t) && request.request_id == 1);

    response.status = JAPIC_OK; response.abi_version = request.abi_version;
    response.vtable_size = request.vtable_size; response.request_id = request.request_id;
    status = japic_ipc_rpc_send_hello_response(&worker.io, &response);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_hello_response(&host.io, &response);
    CHECK(status == JAPIC_OK && response.status == JAPIC_OK);

    status = japic_ipc_rpc_send_ping(&host.io, 2);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_ping(&worker.io, &control);
    CHECK(status == JAPIC_OK && control.request_id == 2);

    status = japic_ipc_rpc_send_hello_request(&host.io, JAPIC_ABI_VERSION + 1u,
                                              (uint32_t)sizeof(japic_vtable_t), 0, 3);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_hello_request(&worker.io, &request);
    CHECK(status == JAPIC_OK && request.abi_version != JAPIC_ABI_VERSION);
    response.status = JAPIC_ERR_UNSUPPORTED; response.request_id = request.request_id;
    status = japic_ipc_rpc_send_hello_response(&worker.io, &response);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_rpc_read_hello_response(&host.io, &response);
    CHECK(status == JAPIC_OK && response.status == JAPIC_ERR_UNSUPPORTED);

    japic_ipc_transport_close(&host); japic_ipc_transport_close(&worker);
    return 0;
}
