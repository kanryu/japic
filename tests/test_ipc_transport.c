#include "japic_ipc_transport.h"

#include <string.h>
#include <stdio.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

#define CHECK(condition) do { if (!(condition)) return 1; } while (0)

int main(void)
{
    static const uint8_t payload[] = {'i', 'p', 'c', 0, 'o', 'k'};
    japic_ipc_transport_t first;
    japic_ipc_transport_t second;
    japic_ipc_transport_t client;
    japic_ipc_transport_t accepted;
    japic_ipc_listener_t listener;
    japic_ipc_frame_t frame;
    japic_status_t status;
    char endpoint[JAPIC_IPC_ENDPOINT_SIZE];

    memset(&first, 0, sizeof(first));
    memset(&second, 0, sizeof(second));
    memset(&frame, 0, sizeof(frame));
    status = japic_ipc_transport_pair(&first, &second);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_write_frame(&first.io, 11, 0, 1234,
                                   payload, sizeof(payload));
    CHECK(status == JAPIC_OK);
    status = japic_ipc_read_frame(&second.io, &frame);
    CHECK(status == JAPIC_OK);
    CHECK(frame.opcode == 11 && frame.request_id == 1234);
    CHECK(frame.payload_size == sizeof(payload));
    CHECK(memcmp(frame.payload, payload, sizeof(payload)) == 0);
    japic_ipc_frame_dispose(&frame);
    japic_ipc_transport_close(&first);
    japic_ipc_transport_close(&second);

    memset(&client, 0, sizeof(client));
    memset(&accepted, 0, sizeof(accepted));
    memset(&listener, 0, sizeof(listener));
#if defined(_WIN32)
    snprintf(endpoint, sizeof(endpoint), "pipe:\\\\.\\pipe\\japic-test-%lu",
             (unsigned long)GetCurrentProcessId());
#else
    snprintf(endpoint, sizeof(endpoint), "unix:/tmp/japic-test-%ld.sock",
             (long)getpid());
#endif
    status = japic_ipc_listen(endpoint, &listener);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_connect(japic_ipc_listener_endpoint(&listener), &client);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_accept(&listener, &accepted);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_write_frame(&client.io, 12, 0, 5678,
                                   payload, sizeof(payload));
    CHECK(status == JAPIC_OK);
    status = japic_ipc_read_frame(&accepted.io, &frame);
    CHECK(status == JAPIC_OK);
    CHECK(frame.opcode == 12 && frame.request_id == 5678);
    japic_ipc_frame_dispose(&frame);
    japic_ipc_transport_close(&client);
    japic_ipc_transport_close(&accepted);
    japic_ipc_listener_close(&listener);

#if defined(JAPIC_IPC_HAS_TCP)
    status = japic_ipc_listen("tcp:127.0.0.1:abc", &listener);
    CHECK(status == JAPIC_ERR_INVALID_ARGUMENT);
    memset(&client, 0, sizeof(client));
    memset(&accepted, 0, sizeof(accepted));
    memset(&listener, 0, sizeof(listener));
    status = japic_ipc_listen("tcp:127.0.0.1:0", &listener);
    CHECK(status == JAPIC_OK);
    CHECK(strncmp(japic_ipc_listener_endpoint(&listener), "tcp:127.0.0.1:", 14) == 0);
    status = japic_ipc_connect(japic_ipc_listener_endpoint(&listener), &client);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_accept(&listener, &accepted);
    CHECK(status == JAPIC_OK);
    status = japic_ipc_write_frame(&client.io, 13, 0, 9012,
                                   payload, sizeof(payload));
    CHECK(status == JAPIC_OK);
    status = japic_ipc_read_frame(&accepted.io, &frame);
    CHECK(status == JAPIC_OK);
    CHECK(frame.opcode == 13 && frame.request_id == 9012);
    japic_ipc_frame_dispose(&frame);
    japic_ipc_transport_close(&client);
    japic_ipc_transport_close(&accepted);
    japic_ipc_listener_close(&listener);
#endif
    return 0;
}
