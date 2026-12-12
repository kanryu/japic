#include "japic.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#  include <direct.h>
#endif

static japic_status_t fs_error(japic_env_t *env, const char *message)
{
    (void)japic_throw_error(env, (const uint8_t *)message, strlen(message));
    return JAPIC_ERR_ENGINE;
}

static int has_parent_segment(const char *path, size_t size)
{
    size_t i = 0;
    while (i < size) {
        size_t start = i;
        while (i < size && path[i] != '/' && path[i] != '\\') ++i;
        if (i - start == 2 && path[start] == '.' && path[start + 1] == '.') return 1;
        while (i < size && (path[i] == '/' || path[i] == '\\')) ++i;
    }
    return 0;
}

static char *canonical_path(const char *path)
{
#if defined(_WIN32)
    char *result = _fullpath(NULL, path, 0);
    char *cursor;
    if (result != NULL) {
        for (cursor = result; *cursor != '\0'; ++cursor) {
            if (*cursor == '\\') *cursor = '/';
        }
    }
    return result;
#else
    return realpath(path, NULL);
#endif
}

static japic_status_t fs_read_file(japic_env_t *env, japic_handle_t this_value,
                                   const japic_handle_t *argv, size_t argc,
                                   japic_handle_t *result, void *user_data)
{
    japic_value_t path_value;
    FILE *file = NULL;
    long file_size;
    uint8_t *data = NULL;
    size_t read_size;
    japic_status_t status;
    char *canonical = NULL;
    (void)this_value;
    (void)user_data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL) {
        return fs_error(env, "readFile expects one path argument");
    }
    status = japic_get_value(env, argv[0], &path_value);
    if (status != JAPIC_OK || path_value.type != JAPIC_VALUE_STRING ||
        path_value.as.string.data == NULL) {
        return fs_error(env, "readFile path must be a string");
    }
    if (memchr(path_value.as.string.data, '\0', path_value.as.string.size) != NULL ||
        has_parent_segment((const char *)path_value.as.string.data,
                           path_value.as.string.size)) {
        return fs_error(env, "unsafe filesystem path");
    }
    {
        char *path = (char *)malloc(path_value.as.string.size + 1u);
        if (path == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
        memcpy(path, path_value.as.string.data, path_value.as.string.size);
        path[path_value.as.string.size] = '\0';
        status = japic_env_check_fs(env, path);
        if (status != JAPIC_OK) {
            free(path);
            return fs_error(env, "filesystem permission denied");
        }
        canonical = canonical_path(path);
        free(path);
    }
    if (canonical == NULL) return fs_error(env, "unable to normalize file path");
    status = japic_env_check_fs(env, canonical);
    if (status != JAPIC_OK) {
        free(canonical);
        return fs_error(env, "filesystem permission denied");
    }
    file = fopen(canonical, "rb");
    free(canonical);
    if (file == NULL) return fs_error(env, "unable to open file");
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return fs_error(env, "unable to seek file");
    }
    file_size = ftell(file);
    if (file_size < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return fs_error(env, "unable to inspect file");
    }
    data = (uint8_t *)malloc((size_t)file_size + 1u);
    if (data == NULL) {
        fclose(file);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    read_size = fread(data, 1u, (size_t)file_size, file);
    fclose(file);
    if (read_size != (size_t)file_size) {
        free(data);
        return fs_error(env, "unable to read file");
    }
    status = japic_create_string(env, data, read_size, result);
    free(data);
    return status;
}

static japic_status_t fs_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"readFile", sizeof("readFile") - 1u, fs_read_file, NULL}
    };
    if (env == NULL || exports == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (japic_create_object(env, exports) != JAPIC_OK) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    return japic_define_properties(env, *exports, definitions,
                                   sizeof(definitions) / sizeof(definitions[0]));
}

static const japic_plugin_t fs_plugin = {
    JAPIC_ABI_VERSION,
    (uint32_t)sizeof(japic_plugin_t),
    "japic-fs",
    sizeof("japic-fs") - 1u,
    fs_initialize,
    NULL
};

JAPIC_PLUGIN_EXPORT const japic_plugin_t *japic_plugin_entry(void)
{
    return &fs_plugin;
}
