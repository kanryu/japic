#include "japic_ipc_process.h"

#if !defined(_WIN32)
#error "ipc_process_win32.c must only be compiled on Windows"
#endif

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct win32_process_state_t { PROCESS_INFORMATION info; } win32_process_state_t;

japic_status_t japic_ipc_process_start(const char *executable,
                                       const char *endpoint,
                                       japic_ipc_process_t *process)
{
    STARTUPINFOA startup; PROCESS_INFORMATION info; char *command;
    size_t size; win32_process_state_t *state;
    if (executable == NULL || endpoint == NULL || process == NULL)
        return JAPIC_ERR_INVALID_ARGUMENT;
    size = strlen(executable) + strlen(endpoint) + 32;
    command = (char *)calloc(size, 1);
    if (command == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    snprintf(command, size, "\"%s\" --endpoint \"%s\"", executable, endpoint);
    memset(&startup, 0, sizeof(startup)); startup.cb = sizeof(startup);
    memset(&info, 0, sizeof(info));
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL,
                        &startup, &info)) {
        free(command); return JAPIC_ERR_ENGINE;
    }
    free(command);
    state = (win32_process_state_t *)calloc(1, sizeof(*state));
    if (state == NULL) { TerminateProcess(info.hProcess, 127); CloseHandle(info.hProcess); CloseHandle(info.hThread); return JAPIC_ERR_OUT_OF_MEMORY; }
    state->info = info; process->userdata = state;
    return JAPIC_OK;
}

japic_status_t japic_ipc_process_wait(japic_ipc_process_t *process,
                                      uint32_t timeout_ms, int *exit_code)
{
    win32_process_state_t *state; DWORD result, code = 0;
    if (process == NULL || process->userdata == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    state = (win32_process_state_t *)process->userdata;
    result = WaitForSingleObject(state->info.hProcess, timeout_ms == UINT32_MAX ? INFINITE : timeout_ms);
    if (result != WAIT_OBJECT_0) return JAPIC_ERR_ENGINE;
    GetExitCodeProcess(state->info.hProcess, &code);
    if (exit_code != NULL) *exit_code = (int)code;
    CloseHandle(state->info.hThread); CloseHandle(state->info.hProcess);
    free(state); process->userdata = NULL;
    return JAPIC_OK;
}

void japic_ipc_process_close(japic_ipc_process_t *process)
{
    win32_process_state_t *state;
    if (process == NULL) return;
    state = (win32_process_state_t *)process->userdata;
    if (state != NULL) { CloseHandle(state->info.hThread); CloseHandle(state->info.hProcess); free(state); }
    process->userdata = NULL;
}
