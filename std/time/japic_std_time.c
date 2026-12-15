#include "japic.h"

#include <stdint.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <time.h>
#endif

static japic_status_t time_error(japic_env_t *env, const char *message)
{
    if (env != NULL)
        (void)japic_throw_error(env, (const uint8_t *)message, strlen(message));
    return JAPIC_ERR_ENGINE;
}

static double epoch_milliseconds(void)
{
#if defined(_WIN32)
    FILETIME file_time;
    ULARGE_INTEGER value;
    GetSystemTimeAsFileTime(&file_time);
    value.LowPart = file_time.dwLowDateTime;
    value.HighPart = file_time.dwHighDateTime;
    return ((double)(value.QuadPart - UINT64_C(116444736000000000))) / 10000.0;
#else
    struct timespec value;
    if (clock_gettime(CLOCK_REALTIME, &value) != 0) return -1.0;
    return (double)value.tv_sec * 1000.0 + (double)value.tv_nsec / 1000000.0;
#endif
}

static double monotonic_milliseconds(void)
{
#if defined(_WIN32)
    LARGE_INTEGER frequency;
    LARGE_INTEGER counter;
    if (!QueryPerformanceFrequency(&frequency) ||
        !QueryPerformanceCounter(&counter)) return -1.0;
    return (double)counter.QuadPart * 1000.0 / (double)frequency.QuadPart;
#else
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) return -1.0;
    return (double)value.tv_sec * 1000.0 + (double)value.tv_nsec / 1000000.0;
#endif
}

static japic_status_t time_value(japic_env_t *env, size_t argc,
                                 japic_handle_t *result, double (*read)(void),
                                 const char *name)
{
    double value;
    if (env == NULL || result == NULL || argc != 0u)
        return time_error(env, name);
    value = read();
    if (value < 0.0) return time_error(env, "unable to read system clock");
    return japic_create_number(env, value, result);
}

static japic_status_t time_now(japic_env_t *env, japic_handle_t this_value,
                               const japic_handle_t *argv, size_t argc,
                               japic_handle_t *result, void *user_data)
{
    (void)this_value; (void)argv; (void)user_data;
    return time_value(env, argc, result, epoch_milliseconds,
                      "time.now expects no arguments");
}

static japic_status_t time_monotonic_now(japic_env_t *env, japic_handle_t this_value,
                                         const japic_handle_t *argv, size_t argc,
                                         japic_handle_t *result, void *user_data)
{
    (void)this_value; (void)argv; (void)user_data;
    return time_value(env, argc, result, monotonic_milliseconds,
                      "time.monotonicNow expects no arguments");
}

static japic_status_t time_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"now", sizeof("now") - 1u, time_now, NULL},
        {"monotonicNow", sizeof("monotonicNow") - 1u, time_monotonic_now, NULL}
    };
    if (env == NULL || exports == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (japic_create_object(env, exports) != JAPIC_OK)
        return JAPIC_ERR_OUT_OF_MEMORY;
    return japic_define_properties(env, *exports, definitions, 2u);
}

static const japic_plugin_t time_plugin = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_plugin_t),
    "japic-std-time", sizeof("japic-std-time") - 1u,
    time_initialize, NULL
};

const japic_plugin_t *japic_std_time_plugin(void)
{
    return &time_plugin;
}
