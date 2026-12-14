#include "japic.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#  include <direct.h>
#  include <sys/stat.h>
#else
#  include <sys/stat.h>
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
        for (cursor = result; *cursor != '\0'; ++cursor)
            if (*cursor == '\\') *cursor = '/';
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
    char *path = NULL;
    (void)this_value;
    (void)user_data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL)
        return fs_error(env, "readFile expects one path argument");
    status = japic_get_value(env, argv[0], &path_value);
    if (status != JAPIC_OK || path_value.type != JAPIC_VALUE_STRING ||
        path_value.as.string.data == NULL)
        return fs_error(env, "readFile path must be a string");
    if (memchr(path_value.as.string.data, '\0', path_value.as.string.size) != NULL ||
        has_parent_segment((const char *)path_value.as.string.data,
                           path_value.as.string.size))
        return fs_error(env, "unsafe filesystem path");
    path = (char *)malloc(path_value.as.string.size + 1u);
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

static japic_status_t fs_read_text_file(japic_env_t *env,
                                        japic_handle_t this_value,
                                        const japic_handle_t *argv, size_t argc,
                                        japic_handle_t *result, void *user_data)
{
    japic_handle_t promise = JAPIC_INVALID_HANDLE;
    japic_handle_t resolve = JAPIC_INVALID_HANDLE;
    japic_handle_t reject = JAPIC_INVALID_HANDLE;
    japic_handle_t text = JAPIC_INVALID_HANDLE;
    japic_status_t status;
    (void)user_data;
    if (env == NULL || argv == NULL || argc != 1u || result == NULL)
        return fs_error(env, "readTextFile expects one path argument");
    status = japic_create_promise(env, &promise, &resolve, &reject);
    if (status != JAPIC_OK) return status;
    status = fs_read_file(env, this_value, argv, argc, &text, user_data);
    if (status != JAPIC_OK) {
        (void)japic_promise_reject(env, reject, JAPIC_INVALID_HANDLE);
        return status;
    }
    status = japic_promise_resolve(env, resolve, text);
    if (status != JAPIC_OK) return status;
    *result = promise;
    return JAPIC_OK;
}

static japic_status_t fs_stat_sync(japic_env_t *env, japic_handle_t this_value,
                                   const japic_handle_t *argv, size_t argc,
                                   japic_handle_t *result, void *user_data)
{
    japic_value_t path_value;
    struct stat info;
    japic_handle_t object = JAPIC_INVALID_HANDLE;
    japic_handle_t value = JAPIC_INVALID_HANDLE;
    char *path = NULL;
    char *canonical = NULL;
    japic_status_t status;
    (void)this_value;
    (void)user_data;
    if (env == NULL || argv == NULL || argc != 1u || result == NULL)
        return fs_error(env, "stat expects one path argument");
    memset(&path_value, 0, sizeof(path_value));
    status = japic_get_value(env, argv[0], &path_value);
    if (status != JAPIC_OK || path_value.type != JAPIC_VALUE_STRING ||
        path_value.as.string.data == NULL ||
        memchr(path_value.as.string.data, '\0', path_value.as.string.size) != NULL ||
        has_parent_segment((const char *)path_value.as.string.data,
                           path_value.as.string.size))
        return fs_error(env, "unsafe filesystem path");
    path = (char *)malloc(path_value.as.string.size + 1u);
    if (path == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(path, path_value.as.string.data, path_value.as.string.size);
    path[path_value.as.string.size] = '\0';
    if (japic_env_check_fs(env, path) != JAPIC_OK) {
        free(path);
        return fs_error(env, "filesystem permission denied");
    }
    canonical = canonical_path(path);
    free(path);
    if (canonical == NULL || japic_env_check_fs(env, canonical) != JAPIC_OK) {
        free(canonical);
        return fs_error(env, "filesystem permission denied");
    }
    if (stat(canonical, &info) != 0) {
        free(canonical);
        return fs_error(env, "unable to inspect path");
    }
    free(canonical);
    status = japic_create_object(env, &object);
    if (status != JAPIC_OK) return status;
    status = japic_create_boolean(env, S_ISREG(info.st_mode), &value);
    if (status == JAPIC_OK) status = japic_set_property(env, object, "isFile", 6u, value);
    if (status == JAPIC_OK) status = japic_create_boolean(env, S_ISDIR(info.st_mode), &value);
    if (status == JAPIC_OK) status = japic_set_property(env, object, "isDirectory", 11u, value);
    if (status == JAPIC_OK) status = japic_create_number(env, (double)info.st_size, &value);
    if (status == JAPIC_OK) status = japic_set_property(env, object, "size", 4u, value);
    if (status == JAPIC_OK) status = japic_create_number(env, (double)info.st_mtime * 1000.0, &value);
    if (status == JAPIC_OK) status = japic_set_property(env, object, "mtimeMs", 7u, value);
    if (status == JAPIC_OK) *result = object;
    return status;
}

static japic_status_t fs_stat(japic_env_t *env, japic_handle_t this_value,
                              const japic_handle_t *argv, size_t argc,
                              japic_handle_t *result, void *user_data)
{
    japic_handle_t promise = JAPIC_INVALID_HANDLE;
    japic_handle_t resolve = JAPIC_INVALID_HANDLE;
    japic_handle_t reject = JAPIC_INVALID_HANDLE;
    japic_handle_t value = JAPIC_INVALID_HANDLE;
    japic_status_t status;
    status = japic_create_promise(env, &promise, &resolve, &reject);
    if (status != JAPIC_OK) return status;
    status = fs_stat_sync(env, this_value, argv, argc, &value, user_data);
    if (status != JAPIC_OK) {
        (void)japic_promise_reject(env, reject, JAPIC_INVALID_HANDLE);
        return status;
    }
    status = japic_promise_resolve(env, resolve, value);
    if (status == JAPIC_OK) *result = promise;
    return status;
}

static japic_status_t fs_write_text_file_sync(japic_env_t *env,
                                              japic_handle_t this_value,
                                              const japic_handle_t *argv,
                                              size_t argc,
                                              japic_handle_t *result,
                                              void *user_data)
{
    japic_value_t path_value;
    japic_value_t text_value;
    FILE *file = NULL;
    char *path = NULL;
    japic_status_t status;
    (void)this_value;
    (void)user_data;
    if (env == NULL || argv == NULL || (argc != 2u && argc != 3u) || !result)
        return fs_error(env, "writeTextFileSync expects path and data");
    status = japic_get_value(env, argv[0], &path_value);
    if (status != JAPIC_OK || path_value.type != JAPIC_VALUE_STRING ||
        path_value.as.string.data == NULL ||
        memchr(path_value.as.string.data, '\0', path_value.as.string.size) != NULL ||
        has_parent_segment((const char *)path_value.as.string.data,
                           path_value.as.string.size))
        return fs_error(env, "unsafe filesystem path");
    path = (char *)malloc(path_value.as.string.size + 1u);
    if (path == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(path, path_value.as.string.data, path_value.as.string.size);
    path[path_value.as.string.size] = '\0';
    status = japic_env_check_fs(env, path);
    if (status != JAPIC_OK) {
        free(path);
        return fs_error(env, "filesystem permission denied");
    }
    status = japic_get_value(env, argv[1], &text_value);
    if (status != JAPIC_OK || text_value.type != JAPIC_VALUE_STRING ||
        text_value.as.string.data == NULL) {
        free(path);
        return fs_error(env, "writeTextFileSync data must be a string");
    }
    file = fopen(path, "wb");
    free(path);
    if (file == NULL) return fs_error(env, "unable to open file for writing");
    if (fwrite(text_value.as.string.data, 1u, text_value.as.string.size, file) !=
        text_value.as.string.size) {
        fclose(file);
        return fs_error(env, "unable to write file");
    }
    fclose(file);
    *result = JAPIC_INVALID_HANDLE;
    return JAPIC_OK;
}

static japic_status_t fs_write_text_file(japic_env_t *env,
                                         japic_handle_t this_value,
                                         const japic_handle_t *argv, size_t argc,
                                         japic_handle_t *result, void *user_data)
{
    japic_handle_t promise = JAPIC_INVALID_HANDLE;
    japic_handle_t resolve = JAPIC_INVALID_HANDLE;
    japic_handle_t reject = JAPIC_INVALID_HANDLE;
    japic_handle_t ignored = JAPIC_INVALID_HANDLE;
    japic_status_t status;
    status = japic_create_promise(env, &promise, &resolve, &reject);
    if (status != JAPIC_OK) return status;
    status = fs_write_text_file_sync(env, this_value, argv, argc, &ignored, user_data);
    if (status != JAPIC_OK) {
        (void)japic_promise_reject(env, reject, JAPIC_INVALID_HANDLE);
        return status;
    }
    status = japic_promise_resolve(env, resolve, JAPIC_INVALID_HANDLE);
    if (status == JAPIC_OK) *result = promise;
    return status;
}

static japic_status_t fs_mkdir_sync(japic_env_t *env, japic_handle_t this_value,
                                    const japic_handle_t *argv, size_t argc,
                                    japic_handle_t *result, void *user_data)
{
    japic_value_t path_value;
    char *path;
    int rc;
    (void)this_value;
    (void)user_data;
    if (env == NULL || argv == NULL || (argc != 1u && argc != 2u) || !result)
        return fs_error(env, "mkdirSync expects a path");
    memset(&path_value, 0, sizeof(path_value));
    if (japic_get_value(env, argv[0], &path_value) != JAPIC_OK ||
        path_value.type != JAPIC_VALUE_STRING || path_value.as.string.data == NULL ||
        memchr(path_value.as.string.data, '\0', path_value.as.string.size) != NULL ||
        has_parent_segment((const char *)path_value.as.string.data,
                           path_value.as.string.size))
        return fs_error(env, "unsafe filesystem path");
    path = (char *)malloc(path_value.as.string.size + 1u);
    if (path == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    memcpy(path, path_value.as.string.data, path_value.as.string.size);
    path[path_value.as.string.size] = '\0';
    if (japic_env_check_fs(env, path) != JAPIC_OK) {
        free(path);
        return fs_error(env, "filesystem permission denied");
    }
#if defined(_WIN32)
    rc = _mkdir(path);
#else
    rc = mkdir(path, 0777);
#endif
    free(path);
    if (rc != 0) return fs_error(env, "unable to create directory");
    *result = JAPIC_INVALID_HANDLE;
    return JAPIC_OK;
}

static japic_status_t fs_mkdir(japic_env_t *env, japic_handle_t this_value,
                               const japic_handle_t *argv, size_t argc,
                               japic_handle_t *result, void *user_data)
{
    japic_handle_t promise = JAPIC_INVALID_HANDLE;
    japic_handle_t resolve = JAPIC_INVALID_HANDLE;
    japic_handle_t reject = JAPIC_INVALID_HANDLE;
    japic_handle_t ignored = JAPIC_INVALID_HANDLE;
    japic_status_t status;
    status = japic_create_promise(env, &promise, &resolve, &reject);
    if (status != JAPIC_OK) return status;
    status = fs_mkdir_sync(env, this_value, argv, argc, &ignored, user_data);
    if (status != JAPIC_OK) {
        (void)japic_promise_reject(env, reject, JAPIC_INVALID_HANDLE);
        return status;
    }
    status = japic_promise_resolve(env, resolve, JAPIC_INVALID_HANDLE);
    if (status == JAPIC_OK) *result = promise;
    return status;
}

static japic_status_t fs_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"readFile", sizeof("readFile") - 1u, fs_read_file, NULL},
        {"readTextFile", sizeof("readTextFile") - 1u,
         fs_read_text_file, NULL},
        {"readTextFileSync", sizeof("readTextFileSync") - 1u,
         fs_read_file, NULL},
        {"stat", sizeof("stat") - 1u, fs_stat, NULL},
        {"statSync", sizeof("statSync") - 1u, fs_stat_sync, NULL},
        {"writeTextFileSync", sizeof("writeTextFileSync") - 1u,
         fs_write_text_file_sync, NULL},
        {"writeTextFile", sizeof("writeTextFile") - 1u,
         fs_write_text_file, NULL},
        {"mkdirSync", sizeof("mkdirSync") - 1u, fs_mkdir_sync, NULL},
        {"mkdir", sizeof("mkdir") - 1u, fs_mkdir, NULL}
    };
    if (env == NULL || exports == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (japic_create_object(env, exports) != JAPIC_OK)
        return JAPIC_ERR_OUT_OF_MEMORY;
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

const japic_plugin_t *japic_std_fs_plugin(void)
{
    return &fs_plugin;
}

#if !defined(JAPIC_STD_FS_STATIC)
JAPIC_PLUGIN_EXPORT const japic_plugin_t *japic_plugin_entry(void)
{
    return japic_std_fs_plugin();
}
#endif
