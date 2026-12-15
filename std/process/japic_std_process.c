#include "japic.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#include <process.h>
#define japic_getcwd _getcwd
#define japic_getpid _getpid
#else
#include <sys/types.h>
#include <unistd.h>
#define japic_getcwd getcwd
#define japic_getpid getpid
#endif

static japic_status_t process_error(japic_env_t *env, const char *message)
{
    if (env != NULL)
        (void)japic_throw_error(env, (const uint8_t *)message, strlen(message));
    return JAPIC_ERR_ENGINE;
}

static japic_status_t process_cwd(japic_env_t *env, japic_handle_t this_value,
                                  const japic_handle_t *argv, size_t argc,
                                  japic_handle_t *result, void *user_data)
{
    char *cwd;
    size_t capacity = 256u;
    (void)this_value;
    (void)argv;
    (void)user_data;
    if (env == NULL || result == NULL || argc != 0u)
        return process_error(env, "process.cwd expects no arguments");
    for (;;) {
        cwd = (char *)malloc(capacity);
        if (cwd == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
        if (japic_getcwd(cwd, capacity) != NULL) {
            japic_status_t status = japic_create_string(
                env, (const uint8_t *)cwd, strlen(cwd), result);
            free(cwd);
            return status;
        }
        free(cwd);
        if (errno != ERANGE || capacity > (size_t)-1 / 2u)
            return process_error(env, "unable to determine current directory");
        capacity *= 2u;
    }
}

static japic_status_t process_pid(japic_env_t *env, japic_handle_t this_value,
                                  const japic_handle_t *argv, size_t argc,
                                  japic_handle_t *result, void *user_data)
{
    (void)this_value;
    (void)argv;
    (void)user_data;
    if (env == NULL || result == NULL || argc != 0u)
        return process_error(env, "process.pid expects no arguments");
    return japic_create_integer(env, (int64_t)japic_getpid(), result);
}

static japic_status_t process_platform(japic_env_t *env, japic_handle_t this_value,
                                       const japic_handle_t *argv, size_t argc,
                                       japic_handle_t *result, void *user_data)
{
    static const char *name =
#if defined(_WIN32)
        "windows";
#elif defined(__APPLE__)
        "darwin";
#elif defined(__linux__)
        "linux";
#else
        "unknown";
#endif
    (void)this_value;
    (void)argv;
    (void)user_data;
    if (env == NULL || result == NULL || argc != 0u)
        return process_error(env, "process.platform expects no arguments");
    return japic_create_string(env, (const uint8_t *)name, strlen(name), result);
}

static japic_status_t process_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"cwd", sizeof("cwd") - 1u, process_cwd, NULL},
        {"pid", sizeof("pid") - 1u, process_pid, NULL},
        {"platform", sizeof("platform") - 1u, process_platform, NULL}
    };
    if (env == NULL || exports == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (japic_create_object(env, exports) != JAPIC_OK)
        return JAPIC_ERR_OUT_OF_MEMORY;
    return japic_define_properties(env, *exports, definitions, 3u);
}

static const japic_plugin_t process_plugin = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_plugin_t),
    "japic-std-process", sizeof("japic-std-process") - 1u,
    process_initialize, NULL
};

const japic_plugin_t *japic_std_process_plugin(void)
{
    return &process_plugin;
}
