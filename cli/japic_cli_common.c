#include "japic_cli_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *program)
{
    fprintf(stderr, "Usage: %s [OPTIONS] (--eval SOURCE | --file PATH)\n", program);
    fprintf(stderr, "       --allow-fs PATH       Allow filesystem access below PATH\n");
    fprintf(stderr, "       --allow-net HOST:PORT Allow network access to HOST:PORT\n");
    fprintf(stderr, "       --bundle NAME         Expose a bundled standard module\n");
    fprintf(stderr, "       --plugin PATH         Load and expose a native plugin\n");
    fprintf(stderr, "       %s --help\n", program);
}

static int read_file(const char *path, char **source, size_t *source_size)
{
    FILE *file;
    long length;
    size_t size;
    char *buffer;

    if (path == NULL || source == NULL || source_size == NULL) return -1;
    file = fopen(path, "rb");
    if (file == NULL) return -1;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return -1; }
    length = ftell(file);
    if (length < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return -1; }
    size = (size_t)length;
    if (size == SIZE_MAX) { fclose(file); return -1; }
    buffer = (char *)malloc(size + 1u);
    if (buffer == NULL) { fclose(file); return -1; }
    if (size != 0u && fread(buffer, 1u, size, file) != size) {
        free(buffer);
        fclose(file);
        return -1;
    }
    buffer[size] = '\0';
    fclose(file);
    *source = buffer;
    *source_size = size;
    return 0;
}

int japic_cli_main(int argc, char **argv, japic_cli_engine_t *engine)
{
    const char *source = NULL;
    const char *file_path = NULL;
    char *file_source = NULL;
    size_t source_size = 0;
    int result;
    int source_is_eval = 0;
    int permissions_requested = 0;
    const char *bundles[16];
    size_t bundle_count = 0u;
    const char *plugins[16];
    size_t plugin_count = 0u;
    int i;
    japic_permissions_t permissions;

    if (argc < 1 || argv == NULL || engine == NULL || engine->eval == NULL) {
        return 2;
    }
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_usage(argv[0]);
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 0;
    }

    japic_permissions_init(&permissions);
    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--allow-fs") == 0 ||
            strcmp(argv[i], "--allow-net") == 0) {
            int is_fs = strcmp(argv[i], "--allow-fs") == 0;
            if (i + 1 >= argc || argv[i + 1][0] == '\0' ||
                (is_fs ? !japic_permissions_allow_fs(&permissions, argv[i + 1])
                       : !japic_permissions_allow_net(&permissions, argv[i + 1]))) {
                print_usage(argv[0]);
                if (engine->shutdown != NULL) engine->shutdown(engine->state);
                return 2;
            }
            permissions_requested = 1;
            ++i;
            continue;
        }
        if (strcmp(argv[i], "--bundle") == 0) {
            if (i + 1 >= argc || argv[i + 1][0] == '\0' ||
                bundle_count >= sizeof(bundles) / sizeof(bundles[0])) {
                print_usage(argv[0]);
                if (engine->shutdown != NULL) engine->shutdown(engine->state);
                return 2;
            }
            bundles[bundle_count++] = argv[i + 1];
            ++i;
            continue;
        }
        if (strcmp(argv[i], "--plugin") == 0) {
            if (i + 1 >= argc || argv[i + 1][0] == '\0' ||
                plugin_count >= sizeof(plugins) / sizeof(plugins[0])) {
                print_usage(argv[0]);
                if (engine->shutdown != NULL) engine->shutdown(engine->state);
                return 2;
            }
            plugins[plugin_count++] = argv[i + 1];
            ++i;
            continue;
        }
        if (strcmp(argv[i], "--eval") == 0 || strcmp(argv[i], "--file") == 0) {
            if (source != NULL || file_path != NULL || i + 1 >= argc ||
                argv[i + 1][0] == '\0') {
                print_usage(argv[0]);
                if (engine->shutdown != NULL) engine->shutdown(engine->state);
                return 2;
            }
            source_is_eval = strcmp(argv[i], "--eval") == 0;
            if (source_is_eval) source = argv[i + 1];
            else file_path = argv[i + 1];
            ++i;
            continue;
        }
        print_usage(argv[0]);
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 2;
    }
    if (source == NULL && file_path == NULL) {
        print_usage(argv[0]);
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 2;
    }
    if (permissions_requested && engine->configure == NULL) {
        fprintf(stderr, "japic: this engine does not support permission options\n");
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 2;
    }
    if (bundle_count != 0u && engine->bundle == NULL) {
        fprintf(stderr, "japic: this engine does not support bundled modules\n");
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 2;
    }
    if (plugin_count != 0u && engine->plugin == NULL) {
        fprintf(stderr, "japic: this engine does not support native plugins\n");
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 2;
    }
    if (engine->configure != NULL &&
        engine->configure(engine->state, &permissions) != JAPIC_OK) {
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 1;
    }
    for (i = 0; (size_t)i < bundle_count; ++i) {
        if (engine->bundle(engine->state, bundles[i]) != JAPIC_OK) {
            fprintf(stderr, "japic: unable to load bundle '%s'\n", bundles[i]);
            if (engine->shutdown != NULL) engine->shutdown(engine->state);
            return 1;
        }
    }
    for (i = 0; (size_t)i < plugin_count; ++i) {
        if (engine->plugin(engine->state, plugins[i]) != JAPIC_OK) {
            fprintf(stderr, "japic: unable to load plugin '%s'\n", plugins[i]);
            if (engine->shutdown != NULL) engine->shutdown(engine->state);
            return 1;
        }
    }
    if (source_is_eval) {
        source_size = strlen(source);
    } else if (read_file(file_path, &file_source, &source_size) != 0) {
        fprintf(stderr, "japic: unable to read '%s'\n", file_path);
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 1;
    } else {
        source = file_source;
    }
    if (memchr(source, '\0', source_size) != NULL) {
        fprintf(stderr, "japic: source contains an embedded NUL byte\n");
        free(file_source);
        if (engine->shutdown != NULL) engine->shutdown(engine->state);
        return 1;
    }
    result = engine->eval(engine->state, source, source_size) == JAPIC_OK ? 0 : 1;
    free(file_source);
    if (engine->shutdown != NULL) engine->shutdown(engine->state);
    return result;
}
