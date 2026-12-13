#include "japic_ipc_transport.h"

#if !defined(_WIN32)
#error "ipc_transport_win32.c must only be compiled on Windows"
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdio.h>
#include <errno.h>

typedef struct win32_transport_state_t {
    HANDLE read_handle;
    HANDLE write_handle;
    SOCKET socket;
    int is_socket;
} win32_transport_state_t;

typedef struct win32_listener_state_t {
    HANDLE server;
    SOCKET socket;
    int is_socket;
} win32_listener_state_t;

static int parse_port(const char *text)
{
    char *end = NULL;
    long value;
    if (text == NULL || *text == '\0') return -1;
    errno = 0;
    value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value < 0 || value > 65535)
        return -1;
    return (int)value;
}

static japic_status_t win32_read(void *userdata, uint8_t *buffer,
                                 size_t size, size_t *read_size)
{
    win32_transport_state_t *state = (win32_transport_state_t *)userdata;
    if (state->is_socket) {
        int requested = size > INT_MAX ? INT_MAX : (int)size;
        int result = recv(state->socket, (char *)buffer, requested, 0);
        if (result <= 0) return JAPIC_ERR_PROTOCOL;
        *read_size = (size_t)result;
        return JAPIC_OK;
    }
    DWORD count = 0;
    DWORD requested = size > UINT32_MAX ? UINT32_MAX : (DWORD)size;
    if (!ReadFile(state->read_handle, buffer, requested, &count, NULL) || count == 0)
        return JAPIC_ERR_PROTOCOL;
    *read_size = (size_t)count;
    return JAPIC_OK;
}

static japic_status_t win32_write(void *userdata, const uint8_t *buffer,
                                  size_t size, size_t *written_size)
{
    win32_transport_state_t *state = (win32_transport_state_t *)userdata;
    if (state->is_socket) {
        int requested = size > INT_MAX ? INT_MAX : (int)size;
        int result = send(state->socket, (const char *)buffer, requested, 0);
        if (result <= 0) return JAPIC_ERR_PROTOCOL;
        *written_size = (size_t)result;
        return JAPIC_OK;
    }
    DWORD count = 0;
    DWORD requested = size > UINT32_MAX ? UINT32_MAX : (DWORD)size;
    if (!WriteFile(state->write_handle, buffer, requested, &count, NULL) || count == 0)
        return JAPIC_ERR_PROTOCOL;
    *written_size = (size_t)count;
    return JAPIC_OK;
}

static void win32_close(void *userdata)
{
    win32_transport_state_t *state = (win32_transport_state_t *)userdata;
    if (state == NULL) return;
    if (state->is_socket) {
        if (state->socket != INVALID_SOCKET) closesocket(state->socket);
        free(state);
        return;
    }
    if (state->read_handle != NULL) CloseHandle(state->read_handle);
    if (state->write_handle != NULL && state->write_handle != state->read_handle)
        CloseHandle(state->write_handle);
    free(state);
}

static void reset_transport(japic_ipc_transport_t *transport)
{
    transport->io.userdata = NULL;
    transport->io.read = NULL;
    transport->io.write = NULL;
    transport->io.close = NULL;
}

japic_status_t japic_ipc_transport_pair(japic_ipc_transport_t *first,
                                        japic_ipc_transport_t *second)
{
    SECURITY_ATTRIBUTES attributes;
    HANDLE a_read = NULL, a_write = NULL, b_read = NULL, b_write = NULL;
    win32_transport_state_t *a, *b;
    if (first == NULL || second == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    reset_transport(first); reset_transport(second);
    attributes.nLength = sizeof(attributes);
    attributes.lpSecurityDescriptor = NULL;
    attributes.bInheritHandle = FALSE;
    if (!CreatePipe(&a_read, &a_write, &attributes, 0) ||
        !CreatePipe(&b_read, &b_write, &attributes, 0)) {
        if (a_read) CloseHandle(a_read); if (a_write) CloseHandle(a_write);
        if (b_read) CloseHandle(b_read); if (b_write) CloseHandle(b_write);
        return JAPIC_ERR_PROTOCOL;
    }
    a = (win32_transport_state_t *)calloc(1, sizeof(*a));
    b = (win32_transport_state_t *)calloc(1, sizeof(*b));
    if (a == NULL || b == NULL) {
        free(a); free(b); CloseHandle(a_read); CloseHandle(a_write);
        CloseHandle(b_read); CloseHandle(b_write);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    a->read_handle = a_read; a->write_handle = b_write;
    b->read_handle = b_read; b->write_handle = a_write;
    first->io = (japic_ipc_io_t){a, win32_read, win32_write, win32_close};
    second->io = (japic_ipc_io_t){b, win32_read, win32_write, win32_close};
    return JAPIC_OK;
}

void japic_ipc_transport_close(japic_ipc_transport_t *transport)
{
    if (transport == NULL) return;
    if (transport->io.close != NULL)
        transport->io.close(transport->io.userdata);
    reset_transport(transport);
}

static japic_status_t transport_from_handle(HANDLE handle, japic_ipc_transport_t *transport)
{
    win32_transport_state_t *state;
    if (handle == INVALID_HANDLE_VALUE || handle == NULL || transport == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    state = (win32_transport_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) { CloseHandle(handle); return JAPIC_ERR_OUT_OF_MEMORY; }
    state->read_handle = handle; state->write_handle = handle;
    state->socket = INVALID_SOCKET;
    transport->io = (japic_ipc_io_t){state, win32_read, win32_write, win32_close};
    return JAPIC_OK;
}

static int ensure_winsock(void)
{
    static int initialized = 0;
    WSADATA data;
    if (initialized) return 1;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return 0;
    initialized = 1;
    return 1;
}

static japic_status_t transport_from_socket(SOCKET socket,
                                            japic_ipc_transport_t *transport)
{
    win32_transport_state_t *state;
    if (socket == INVALID_SOCKET || transport == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    state = (win32_transport_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) { closesocket(socket); return JAPIC_ERR_OUT_OF_MEMORY; }
    state->socket = socket;
    state->is_socket = 1;
    transport->io = (japic_ipc_io_t){state, win32_read, win32_write, win32_close};
    return JAPIC_OK;
}

japic_status_t japic_ipc_listen(const char *endpoint,
                                japic_ipc_listener_t *listener)
{
    win32_listener_state_t *state;
    HANDLE server;
    if (endpoint == NULL || listener == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    memset(listener, 0, sizeof(*listener));
    listener->userdata = NULL;
    if (strncmp(endpoint, "tcp:", 4) == 0) {
#if defined(JAPIC_IPC_HAS_TCP)
        char host[128];
        const char *port_text = strrchr(endpoint + 4, ':');
        struct addrinfo hints;
        struct addrinfo *result = NULL;
        struct sockaddr_storage bound;
        int bound_size = sizeof(bound);
        SOCKET socket_handle;
        int port;
        win32_listener_state_t *tcp_state;
        if (!ensure_winsock() || port_text == NULL ||
            (size_t)(port_text - (endpoint + 4)) >= sizeof(host))
            return JAPIC_ERR_INVALID_ARGUMENT;
        memcpy(host, endpoint + 4, (size_t)(port_text - (endpoint + 4)));
        host[port_text - (endpoint + 4)] = '\0';
        port = parse_port(port_text + 1);
        if (port < 0 || port > 65535) return JAPIC_ERR_INVALID_ARGUMENT;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_UNSPEC; hints.ai_socktype = SOCK_STREAM;
        hints.ai_flags = AI_PASSIVE;
        if (getaddrinfo(*host ? host : NULL, port_text + 1, &hints, &result) != 0)
            return JAPIC_ERR_PROTOCOL;
        socket_handle = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
        if (socket_handle == INVALID_SOCKET ||
            bind(socket_handle, result->ai_addr, (int)result->ai_addrlen) == SOCKET_ERROR ||
            listen(socket_handle, 1) == SOCKET_ERROR) {
            if (socket_handle != INVALID_SOCKET) closesocket(socket_handle);
            freeaddrinfo(result); return JAPIC_ERR_PROTOCOL;
        }
        getsockname(socket_handle, (struct sockaddr *)&bound, &bound_size);
        if (bound.ss_family == AF_INET)
            port = ntohs(((struct sockaddr_in *)&bound)->sin_port);
        else
            port = ntohs(((struct sockaddr_in6 *)&bound)->sin6_port);
        snprintf(listener->endpoint, sizeof(listener->endpoint), "tcp:%s:%d",
                 *host ? host : "127.0.0.1", port);
        freeaddrinfo(result);
        tcp_state = (win32_listener_state_t *)calloc(1, sizeof(*tcp_state));
        if (tcp_state == NULL) { closesocket(socket_handle); return JAPIC_ERR_OUT_OF_MEMORY; }
        tcp_state->socket = socket_handle; tcp_state->is_socket = 1;
        listener->userdata = tcp_state;
        return JAPIC_OK;
#else
        return JAPIC_ERR_UNSUPPORTED;
#endif
    }
    if (strncmp(endpoint, "pipe:", 5) != 0) return JAPIC_ERR_UNSUPPORTED;
    if (strlen(endpoint + 5) >= JAPIC_IPC_ENDPOINT_SIZE - 1) return JAPIC_ERR_INVALID_ARGUMENT;
    server = CreateNamedPipeA(endpoint + 5, PIPE_ACCESS_DUPLEX,
                              PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                              1, 65536, 65536, 0, NULL);
    if (server == INVALID_HANDLE_VALUE) return JAPIC_ERR_PROTOCOL;
    state = (win32_listener_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) { CloseHandle(server); return JAPIC_ERR_OUT_OF_MEMORY; }
    state->server = server;
    listener->userdata = state;
    strncpy(listener->endpoint, endpoint, sizeof(listener->endpoint) - 1);
    return JAPIC_OK;
}

japic_status_t japic_ipc_accept(japic_ipc_listener_t *listener,
                                japic_ipc_transport_t *transport)
{
    win32_listener_state_t *state;
    SOCKET accepted;
    if (listener == NULL || transport == NULL || listener->userdata == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    state = (win32_listener_state_t *)listener->userdata;
    if (state->is_socket) {
        accepted = accept(state->socket, NULL, NULL);
        if (accepted == INVALID_SOCKET) return JAPIC_ERR_PROTOCOL;
        return transport_from_socket(accepted, transport);
    }
    if (!ConnectNamedPipe(state->server, NULL) && GetLastError() != ERROR_PIPE_CONNECTED)
        return JAPIC_ERR_PROTOCOL;
    {
        HANDLE connected = state->server;
        state->server = NULL;
        return transport_from_handle(connected, transport);
    }
}

japic_status_t japic_ipc_connect(const char *endpoint,
                                 japic_ipc_transport_t *transport)
{
    HANDLE handle;
    if (endpoint == NULL || transport == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (strncmp(endpoint, "tcp:", 4) == 0) {
#if defined(JAPIC_IPC_HAS_TCP)
        char host[128];
        const char *port_text = strrchr(endpoint + 4, ':');
        struct addrinfo hints; struct addrinfo *result = NULL;
        SOCKET socket_handle;
        if (!ensure_winsock() || port_text == NULL ||
            (size_t)(port_text - (endpoint + 4)) >= sizeof(host))
            return JAPIC_ERR_INVALID_ARGUMENT;
        memcpy(host, endpoint + 4, (size_t)(port_text - (endpoint + 4)));
        host[port_text - (endpoint + 4)] = '\0';
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_UNSPEC; hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host, port_text + 1, &hints, &result) != 0)
            return JAPIC_ERR_PROTOCOL;
        socket_handle = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
        if (socket_handle == INVALID_SOCKET ||
            connect(socket_handle, result->ai_addr, (int)result->ai_addrlen) == SOCKET_ERROR) {
            if (socket_handle != INVALID_SOCKET) closesocket(socket_handle);
            freeaddrinfo(result); return JAPIC_ERR_PROTOCOL;
        }
        freeaddrinfo(result);
        return transport_from_socket(socket_handle, transport);
#else
        return JAPIC_ERR_UNSUPPORTED;
#endif
    }
    if (strncmp(endpoint, "pipe:", 5) != 0) return JAPIC_ERR_UNSUPPORTED;
    handle = CreateFileA(endpoint + 5, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                         OPEN_EXISTING, 0, NULL);
    if (handle == INVALID_HANDLE_VALUE) return JAPIC_ERR_PROTOCOL;
    return transport_from_handle(handle, transport);
}

const char *japic_ipc_listener_endpoint(const japic_ipc_listener_t *listener)
{ return listener == NULL ? NULL : listener->endpoint; }

void japic_ipc_listener_close(japic_ipc_listener_t *listener)
{
    win32_listener_state_t *state;
    if (listener == NULL) return;
    state = (win32_listener_state_t *)listener->userdata;
    if (state != NULL) {
        if (state->is_socket) {
            if (state->socket != INVALID_SOCKET) closesocket(state->socket);
        } else if (state->server) {
            CloseHandle(state->server);
        }
        free(state);
    }
    memset(listener, 0, sizeof(*listener));
}
