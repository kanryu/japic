#include "japic.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#    include <direct.h>
#    define japic_getcwd _getcwd
#else
#    include <unistd.h>
#    define japic_getcwd getcwd
#endif

static japic_status_t path_error(japic_env_t *env, const char *message)
{
    (void)japic_throw_error(env, (const uint8_t *)message, strlen(message));
    return JAPIC_ERR_ENGINE;
}

static int is_separator(char value)
{
    return value == '/' || value == '\\';
}

static int is_absolute_path(const char *path, size_t size)
{
    return size > 0 && (is_separator(path[0]) ||
                        (size > 2 && isalpha((unsigned char)path[0]) &&
                         path[1] == ':' && is_separator(path[2])));
}

static char *copy_value(japic_env_t *env, japic_handle_t handle, size_t *size)
{
    japic_value_t value;
    char *copy;
    if (japic_get_value(env, handle, &value) != JAPIC_OK ||
        value.type != JAPIC_VALUE_STRING || value.as.string.data == NULL ||
        memchr(value.as.string.data, '\0', value.as.string.size) != NULL)
        return NULL;
    copy = (char *)malloc(value.as.string.size + 1u);
    if (copy == NULL) return NULL;
    memcpy(copy, value.as.string.data, value.as.string.size);
    copy[value.as.string.size] = '\0';
    *size = value.as.string.size;
    return copy;
}

static japic_status_t return_string(japic_env_t *env, char *value,
                                     japic_handle_t *result)
{
    japic_status_t status = japic_create_string(
        env, (const uint8_t *)value, strlen(value), result);
    free(value);
    return status;
}

static char *normalize_copy(const char *input, size_t input_size)
{
    char *work = (char *)malloc(input_size + 2u);
    char **segments = (char **)malloc((input_size + 1u) * sizeof(*segments));
    size_t count = 0;
    size_t i = 0;
    size_t output_size = 0;
    char *output;
    int absolute;
    if (work == NULL || segments == NULL) {
        free(work);
        free(segments);
        return NULL;
    }
    memcpy(work, input, input_size);
    work[input_size] = '\0';
    absolute = is_absolute_path(work, input_size);
    while (i < input_size) {
        size_t start;
        while (i < input_size && is_separator(work[i])) ++i;
        start = i;
        while (i < input_size && !is_separator(work[i])) ++i;
        if (i == start) continue;
        if (i < input_size) {
            work[i] = '\0';
            ++i;
        }
        if (strcmp(work + start, ".") == 0) continue;
        if (strcmp(work + start, "..") == 0) {
            if (count > 0 && strcmp(segments[count - 1], "..") != 0)
                --count;
            else if (!absolute)
                segments[count++] = work + start;
        } else {
            segments[count++] = work + start;
        }
    }
    output_size = absolute ? 1u : 0u;
    for (i = 0; i < count; ++i)
        output_size += strlen(segments[i]) + (i != 0 ? 1u : 0u);
    if (output_size == 0) output_size = absolute ? 1u : 1u;
    output = (char *)malloc(output_size + 1u);
    if (output == NULL) {
        free(work);
        free(segments);
        return NULL;
    }
    output[0] = '\0';
    if (absolute) strcat(output, "/");
    for (i = 0; i < count; ++i) {
        if (i != 0) strcat(output, "/");
        strcat(output, segments[i]);
    }
    if (output[0] == '\0') strcpy(output, ".");
    free(work);
    free(segments);
    return output;
}

static japic_status_t path_one_string(japic_env_t *env,
                                      const japic_handle_t *argv, size_t argc,
                                      japic_handle_t *result,
                                      char *(*transform)(const char *, size_t))
{
    char *input;
    char *output;
    size_t size;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL)
        return path_error(env, "path method expects one string argument");
    input = copy_value(env, argv[0], &size);
    if (input == NULL) return path_error(env, "path argument must be a string");
    output = transform(input, size);
    free(input);
    if (output == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    return return_string(env, output, result);
}

static japic_status_t path_normalize(japic_env_t *env, japic_handle_t self,
                                      const japic_handle_t *argv, size_t argc,
                                      japic_handle_t *result, void *data)
{
    (void)self; (void)data;
    return path_one_string(env, argv, argc, result, normalize_copy);
}

static japic_status_t path_join(japic_env_t *env, japic_handle_t self,
                                const japic_handle_t *argv, size_t argc,
                                japic_handle_t *result, void *data)
{
    char *joined = NULL;
    size_t joined_size = 0;
    size_t i;
    (void)self; (void)data;
    if (env == NULL || argv == NULL || argc == 0 || result == NULL)
        return path_error(env, "join expects one or more string arguments");
    for (i = 0; i < argc; ++i) {
        size_t size;
        char *part = copy_value(env, argv[i], &size);
        if (part == NULL) { free(joined); return path_error(env, "path argument must be a string"); }
        if (size != 0) {
            char *next = (char *)realloc(joined, joined_size + size + 2u);
            if (next == NULL) { free(part); free(joined); return JAPIC_ERR_OUT_OF_MEMORY; }
            joined = next;
            if (joined_size != 0 && !is_separator(joined[joined_size - 1]))
                joined[joined_size++] = '/';
            memcpy(joined + joined_size, part, size);
            joined_size += size;
            joined[joined_size] = '\0';
        }
        free(part);
    }
    if (joined == NULL) {
        joined = (char *)malloc(1u);
        if (joined != NULL) joined[0] = '\0';
    }
    if (joined == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    {
        char *normalized = normalize_copy(joined, joined_size);
        free(joined);
        if (normalized == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
        return return_string(env, normalized, result);
    }
}

static japic_status_t path_resolve(japic_env_t *env, japic_handle_t self,
                                   const japic_handle_t *argv, size_t argc,
                                   japic_handle_t *result, void *data)
{
    char cwd[4096];
    size_t size;
    char *input;
    char *combined;
    char *output;
    (void)self; (void)data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL)
        return path_error(env, "resolve expects one string argument");
    input = copy_value(env, argv[0], &size);
    if (input == NULL) return path_error(env, "path argument must be a string");
    if (is_absolute_path(input, size)) {
        output = normalize_copy(input, size);
        free(input);
        if (output == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
        return return_string(env, output, result);
    }
    if (japic_getcwd(cwd, sizeof(cwd)) == NULL) { free(input); return path_error(env, "unable to get current directory"); }
    combined = (char *)malloc(strlen(cwd) + size + 2u);
    if (combined == NULL) { free(input); return JAPIC_ERR_OUT_OF_MEMORY; }
    sprintf(combined, "%s/%s", cwd, input);
    output = normalize_copy(combined, strlen(combined));
    free(combined); free(input);
    if (output == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    return return_string(env, output, result);
}

static japic_status_t path_basename(japic_env_t *env, japic_handle_t self,
                                    const japic_handle_t *argv, size_t argc,
                                    japic_handle_t *result, void *data)
{
    char *input; size_t size; size_t end; size_t start; (void)self; (void)data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL) return path_error(env, "basename expects one string argument");
    input = copy_value(env, argv[0], &size); if (input == NULL) return path_error(env, "path argument must be a string");
    end = size; while (end > 0 && is_separator(input[end - 1])) --end;
    start = end; while (start > 0 && !is_separator(input[start - 1])) --start;
    input[end] = '\0'; memmove(input, input + start, end - start + 1u);
    return return_string(env, input, result);
}

static japic_status_t path_dirname(japic_env_t *env, japic_handle_t self,
                                   const japic_handle_t *argv, size_t argc,
                                   japic_handle_t *result, void *data)
{
    char *input; size_t size; size_t end; size_t slash; (void)self; (void)data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL) return path_error(env, "dirname expects one string argument");
    input = copy_value(env, argv[0], &size); if (input == NULL) return path_error(env, "path argument must be a string");
    end = size; while (end > 1 && is_separator(input[end - 1])) --end;
    slash = end; while (slash > 0 && !is_separator(input[slash - 1])) --slash;
    if (slash == 0) strcpy(input, "."); else { while (slash > 1 && is_separator(input[slash - 1])) --slash; input[slash] = '\0'; }
    return return_string(env, input, result);
}

static japic_status_t path_extname(japic_env_t *env, japic_handle_t self,
                                   const japic_handle_t *argv, size_t argc,
                                   japic_handle_t *result, void *data)
{
    char *input; size_t size; size_t start; char *dot; (void)self; (void)data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL) return path_error(env, "extname expects one string argument");
    input = copy_value(env, argv[0], &size); if (input == NULL) return path_error(env, "path argument must be a string");
    start = size; while (start > 0 && !is_separator(input[start - 1])) --start;
    dot = strrchr(input + start, '.');
    if (dot == NULL || dot == input + start) { input[0] = '\0'; } else memmove(input, dot, strlen(dot) + 1u);
    return return_string(env, input, result);
}

static japic_status_t path_is_absolute(japic_env_t *env, japic_handle_t self,
                                       const japic_handle_t *argv, size_t argc,
                                       japic_handle_t *result, void *data)
{
    japic_value_t value; (void)self; (void)data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL) return path_error(env, "isAbsolute expects one string argument");
    if (japic_get_value(env, argv[0], &value) != JAPIC_OK || value.type != JAPIC_VALUE_STRING)
        return path_error(env, "path argument must be a string");
    return japic_create_boolean(env, is_absolute_path((const char *)value.as.string.data, value.as.string.size), result);
}

static japic_status_t path_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"join", 4, path_join, NULL}, {"resolve", 7, path_resolve, NULL},
        {"normalize", 9, path_normalize, NULL}, {"basename", 8, path_basename, NULL},
        {"dirname", 7, path_dirname, NULL}, {"extname", 7, path_extname, NULL},
        {"isAbsolute", 10, path_is_absolute, NULL}
    };
    if (japic_create_object(env, exports) != JAPIC_OK) return JAPIC_ERR_OUT_OF_MEMORY;
    return japic_define_properties(env, *exports, definitions,
                                   sizeof(definitions) / sizeof(definitions[0]));
}

static const japic_plugin_t path_plugin = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_plugin_t), "japic-path", 10,
    path_initialize, NULL
};

const japic_plugin_t *japic_std_path_plugin(void) { return &path_plugin; }
