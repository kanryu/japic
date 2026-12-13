#include "japic_ipc_transport.h"

#if defined(_WIN32)
#error "ipc_transport_unix.c must not be compiled on Windows"
#endif

#include <errno.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

typedef struct unix_transport_state_t {
    int fd;
} unix_transport_state_t;

typedef struct unix_listener_state_t {
    int fd;
    int is_unix;
    char path[JAPIC_IPC_ENDPOINT_SIZE];
} unix_listener_state_t;

static japic_status_t unix_read(void *userdata, uint8_t *buffer,
                                size_t size, size_t *read_size)
{
    unix_transport_state_t *state = (unix_transport_state_t *)userdata;
    ssize_t result;
    do { result = read(state->fd, buffer, size); } while (result < 0 && errno == EINTR);
    if (result <= 0) return JAPIC_ERR_PROTOCOL;
    *read_size = (size_t)result;
    return JAPIC_OK;
}

static japic_status_t unix_write(void *userdata, const uint8_t *buffer,
                                 size_t size, size_t *written_size)
{
    unix_transport_state_t *state = (unix_transport_state_t *)userdata;
    ssize_t result;
    do {
#if defined(MSG_NOSIGNAL)
        result = send(state->fd, buffer, size, MSG_NOSIGNAL);
#else
        result = write(state->fd, buffer, size);
#endif
    } while (result < 0 && errno == EINTR);
    if (result <= 0) return JAPIC_ERR_PROTOCOL;
    *written_size = (size_t)result;
    return JAPIC_OK;
}

static void unix_close(void *userdata)
{
    unix_transport_state_t *state = (unix_transport_state_t *)userdata;
    if (state == NULL) return;
    if (state->fd >= 0) close(state->fd);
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
    int fds[2];
    unix_transport_state_t *a;
    unix_transport_state_t *b;
    if (first == NULL || second == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    reset_transport(first);
    reset_transport(second);
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0)
        return JAPIC_ERR_PROTOCOL;
    a = (unix_transport_state_t *)calloc(1, sizeof(*a));
    b = (unix_transport_state_t *)calloc(1, sizeof(*b));
    if (a == NULL || b == NULL) {
        free(a); free(b); close(fds[0]); close(fds[1]);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    a->fd = fds[0]; b->fd = fds[1];
    first->io = (japic_ipc_io_t){a, unix_read, unix_write, unix_close};
    second->io = (japic_ipc_io_t){b, unix_read, unix_write, unix_close};
    return JAPIC_OK;
}

void japic_ipc_transport_close(japic_ipc_transport_t *transport)
{
    if (transport == NULL) return;
    if (transport->io.close != NULL)
        transport->io.close(transport->io.userdata);
    reset_transport(transport);
}

static japic_status_t transport_from_fd(int fd, japic_ipc_transport_t *transport)
{
    unix_transport_state_t *state;
    if (fd < 0 || transport == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    state = (unix_transport_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) { close(fd); return JAPIC_ERR_OUT_OF_MEMORY; }
    state->fd = fd;
    transport->io = (japic_ipc_io_t){state, unix_read, unix_write, unix_close};
    return JAPIC_OK;
}

static int parse_port(const char *text)
{
    char *end = NULL;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < 0 || value > 65535) return -1;
    return (int)value;
}

japic_status_t japic_ipc_listen(const char *endpoint,
                                japic_ipc_listener_t *listener)
{
    unix_listener_state_t *state;
    int fd;
    if (endpoint == NULL || listener == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    memset(listener, 0, sizeof(*listener));
    state = (unix_listener_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    state->fd = -1;
    if (strncmp(endpoint, "unix:", 5) == 0) {
        struct sockaddr_un address;
        const char *path = endpoint + 5;
        if (*path == '\0' || strlen(path) >= sizeof(address.sun_path)) { free(state); return JAPIC_ERR_INVALID_ARGUMENT; }
        fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0) { free(state); return JAPIC_ERR_PROTOCOL; }
        memset(&address, 0, sizeof(address)); address.sun_family = AF_UNIX;
        strncpy(address.sun_path, path, sizeof(address.sun_path) - 1);
        unlink(path);
        if (bind(fd, (struct sockaddr *)&address, sizeof(address)) != 0 || listen(fd, 1) != 0) {
            close(fd); free(state); return JAPIC_ERR_PROTOCOL;
        }
        state->fd = fd; state->is_unix = 1;
        strncpy(state->path, path, sizeof(state->path) - 1);
        strncpy(listener->endpoint, endpoint, sizeof(listener->endpoint) - 1);
    } else if (strncmp(endpoint, "tcp:", 4) == 0) {
#if defined(JAPIC_IPC_HAS_TCP)
        char host[128]; const char *port_text = strrchr(endpoint + 4, ':');
        struct addrinfo hints, *result = NULL;
        struct sockaddr_storage bound; socklen_t bound_size = sizeof(bound);
        int port;
        if (port_text == NULL || (size_t)(port_text - (endpoint + 4)) >= sizeof(host)) { free(state); return JAPIC_ERR_INVALID_ARGUMENT; }
        memcpy(host, endpoint + 4, (size_t)(port_text - (endpoint + 4))); host[port_text - (endpoint + 4)] = '\0';
        port = parse_port(port_text + 1); if (port < 0) { free(state); return JAPIC_ERR_INVALID_ARGUMENT; }
        memset(&hints, 0, sizeof(hints)); hints.ai_family = AF_UNSPEC; hints.ai_socktype = SOCK_STREAM; hints.ai_flags = AI_PASSIVE;
        if (getaddrinfo(*host ? host : NULL, port_text + 1, &hints, &result) != 0) { free(state); return JAPIC_ERR_PROTOCOL; }
        fd = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
        if (fd < 0 || bind(fd, result->ai_addr, (int)result->ai_addrlen) != 0 || listen(fd, 1) != 0) {
            if (fd >= 0) close(fd); freeaddrinfo(result); free(state); return JAPIC_ERR_PROTOCOL;
        }
        getsockname(fd, (struct sockaddr *)&bound, &bound_size);
        if (bound.ss_family == AF_INET) port = ntohs(((struct sockaddr_in *)&bound)->sin_port);
        else port = ntohs(((struct sockaddr_in6 *)&bound)->sin6_port);
        snprintf(listener->endpoint, sizeof(listener->endpoint), "tcp:%s:%d", *host ? host : "127.0.0.1", port);
        freeaddrinfo(result); state->fd = fd;
#else
        free(state); return JAPIC_ERR_UNSUPPORTED;
#endif
    } else { free(state); return JAPIC_ERR_UNSUPPORTED; }
    listener->userdata = state;
    return JAPIC_OK;
}

japic_status_t japic_ipc_accept(japic_ipc_listener_t *listener,
                                japic_ipc_transport_t *transport)
{
    unix_listener_state_t *state;
    int fd;
    if (listener == NULL || transport == NULL || listener->userdata == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    state = (unix_listener_state_t *)listener->userdata;
    fd = accept(state->fd, NULL, NULL);
    if (fd < 0) return JAPIC_ERR_PROTOCOL;
    return transport_from_fd(fd, transport);
}

japic_status_t japic_ipc_connect(const char *endpoint,
                                 japic_ipc_transport_t *transport)
{
    int fd;
    if (endpoint == NULL || transport == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (strncmp(endpoint, "unix:", 5) == 0) {
        struct sockaddr_un address;
        const char *path = endpoint + 5;
        fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0 || strlen(path) >= sizeof(address.sun_path)) { if (fd >= 0) close(fd); return JAPIC_ERR_PROTOCOL; }
        memset(&address, 0, sizeof(address)); address.sun_family = AF_UNIX;
        strncpy(address.sun_path, path, sizeof(address.sun_path) - 1);
        if (connect(fd, (struct sockaddr *)&address, sizeof(address)) != 0) { close(fd); return JAPIC_ERR_PROTOCOL; }
    } else if (strncmp(endpoint, "tcp:", 4) == 0) {
#if defined(JAPIC_IPC_HAS_TCP)
        char host[128]; const char *port_text = strrchr(endpoint + 4, ':');
        struct addrinfo hints, *result = NULL;
        if (port_text == NULL || (size_t)(port_text - (endpoint + 4)) >= sizeof(host)) return JAPIC_ERR_INVALID_ARGUMENT;
        memcpy(host, endpoint + 4, (size_t)(port_text - (endpoint + 4))); host[port_text - (endpoint + 4)] = '\0';
        memset(&hints, 0, sizeof(hints)); hints.ai_family = AF_UNSPEC; hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host, port_text + 1, &hints, &result) != 0) return JAPIC_ERR_PROTOCOL;
        fd = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
        if (fd < 0 || connect(fd, result->ai_addr, (int)result->ai_addrlen) != 0) { if (fd >= 0) close(fd); freeaddrinfo(result); return JAPIC_ERR_PROTOCOL; }
        freeaddrinfo(result);
#else
        return JAPIC_ERR_UNSUPPORTED;
#endif
    } else return JAPIC_ERR_UNSUPPORTED;
    return transport_from_fd(fd, transport);
}

const char *japic_ipc_listener_endpoint(const japic_ipc_listener_t *listener)
{
    return listener == NULL ? NULL : listener->endpoint;
}

void japic_ipc_listener_close(japic_ipc_listener_t *listener)
{
    unix_listener_state_t *state;
    if (listener == NULL) return;
    state = (unix_listener_state_t *)listener->userdata;
    if (state != NULL) { close(state->fd); if (state->is_unix) unlink(state->path); free(state); }
    memset(listener, 0, sizeof(*listener));
}
