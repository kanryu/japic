#define _POSIX_C_SOURCE 200809L
#include "japic_ipc_process.h"

#if defined(_WIN32)
#error "ipc_process_unix.c must not be compiled on Windows"
#endif

#include <errno.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct unix_process_state_t { pid_t pid; } unix_process_state_t;

japic_status_t japic_ipc_process_start(const char *executable,
                                       const char *endpoint,
                                       japic_ipc_process_t *process)
{
    unix_process_state_t *state;
    pid_t pid;
    if (executable == NULL || endpoint == NULL || process == NULL)
        return JAPIC_ERR_INVALID_ARGUMENT;
    process->userdata = NULL;
    pid = fork();
    if (pid < 0) return JAPIC_ERR_ENGINE;
    if (pid == 0) {
        execl(executable, executable, "--endpoint", endpoint, (char *)NULL);
        _exit(127);
    }
    state = (unix_process_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    state->pid = pid; process->userdata = state;
    return JAPIC_OK;
}

japic_status_t japic_ipc_process_wait(japic_ipc_process_t *process,
                                      uint32_t timeout_ms, int *exit_code)
{
    unix_process_state_t *state;
    int status; pid_t result;
    uint64_t elapsed_ms = 0;
    if (process == NULL || process->userdata == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    state = (unix_process_state_t *)process->userdata;
    for (;;) {
        result = waitpid(state->pid, &status,
                         timeout_ms == UINT32_MAX ? 0 : WNOHANG);
        if (result < 0 && errno == EINTR) continue;
        if (result != 0) break;
        if (timeout_ms != UINT32_MAX && elapsed_ms >= timeout_ms)
            return JAPIC_ERR_ENGINE;
        {
            struct timespec delay = {0, 1000000L};
            nanosleep(&delay, NULL);
        }
        ++elapsed_ms;
    }
    if (result < 0) return JAPIC_ERR_ENGINE;
    if (exit_code != NULL) *exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    free(state); process->userdata = NULL;
    return JAPIC_OK;
}

void japic_ipc_process_close(japic_ipc_process_t *process)
{
    if (process == NULL) return;
    free(process->userdata); process->userdata = NULL;
}
