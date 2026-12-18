#include "japic_cli_common.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct test_state_t {
    int configure_calls;
    int bundle_calls;
    int plugin_calls;
    int eval_calls;
    int shutdown_calls;
    int saw_fs_permission;
    int saw_net_permission;
    japic_status_t configure_status;
    japic_status_t bundle_status;
    japic_status_t plugin_status;
    japic_status_t eval_status;
} test_state_t;

static void test_shutdown(void *data)
{
    ((test_state_t *)data)->shutdown_calls++;
}

static japic_status_t test_configure(void *data,
                                     const japic_permissions_t *permissions)
{
    test_state_t *state = (test_state_t *)data;
    state->configure_calls++;
    state->saw_fs_permission = permissions != NULL && permissions->fs_count == 1u;
    state->saw_net_permission = permissions != NULL && permissions->net_count == 1u;
    return state->configure_status;
}

static japic_status_t test_bundle(void *data, const char *name)
{
    test_state_t *state = (test_state_t *)data;
    assert(name != NULL);
    state->bundle_calls++;
    return state->bundle_status;
}

static japic_status_t test_plugin(void *data, const char *path)
{
    test_state_t *state = (test_state_t *)data;
    assert(path != NULL);
    state->plugin_calls++;
    return state->plugin_status;
}

static japic_status_t test_eval(void *data, const char *source, size_t size)
{
    test_state_t *state = (test_state_t *)data;
    assert(source != NULL);
    assert(size == strlen(source));
    state->eval_calls++;
    return state->eval_status;
}

static japic_cli_engine_t make_engine(test_state_t *state)
{
    japic_cli_engine_t engine = {0};
    engine.state = state;
    engine.eval = test_eval;
    engine.shutdown = test_shutdown;
    engine.configure = test_configure;
    engine.bundle = test_bundle;
    engine.plugin = test_plugin;
    return engine;
}

static void test_help(void)
{
    test_state_t state = {0};
    japic_cli_engine_t engine = make_engine(&state);
    char *argv[] = {(char *)"japic-test", (char *)"--help"};

    assert(japic_cli_main(2, argv, &engine) == 0);
    assert(state.shutdown_calls == 1);
    assert(state.eval_calls == 0);
}

static void test_argument_and_unsupported_hook_errors(void)
{
    test_state_t state = {0};
    japic_cli_engine_t engine = make_engine(&state);
    char *missing[] = {(char *)"japic-test"};
    char *permission[] = {(char *)"japic-test", (char *)"--allow-fs",
                          (char *)"C:/japic", (char *)"--eval", (char *)"1"};

    assert(japic_cli_main(1, missing, &engine) == 2);
    assert(state.shutdown_calls == 1);

    engine.configure = NULL;
    assert(japic_cli_main(5, permission, &engine) == 2);
    assert(state.shutdown_calls == 2);
}

static void test_permission_bundle_and_plugin_flow(void)
{
    test_state_t state = {0};
    japic_cli_engine_t engine = make_engine(&state);
    char *argv[] = {(char *)"japic-test", (char *)"--allow-fs",
                    (char *)"C:/japic", (char *)"--allow-net",
                    (char *)"example.com:443", (char *)"--bundle",
                    (char *)"std/fs", (char *)"--plugin", (char *)"plugin.dll",
                    (char *)"--eval", (char *)"1 + 1"};

    assert(japic_cli_main(11, argv, &engine) == 0);
    assert(state.configure_calls == 1);
    assert(state.saw_fs_permission);
    assert(state.saw_net_permission);
    assert(state.bundle_calls == 1);
    assert(state.plugin_calls == 1);
    assert(state.eval_calls == 1);
    assert(state.shutdown_calls == 1);
}

static void test_bundle_failure(void)
{
    test_state_t state = {0};
    japic_cli_engine_t engine = make_engine(&state);
    char *argv[] = {(char *)"japic-test", (char *)"--bundle", (char *)"std/fs",
                    (char *)"--eval", (char *)"1"};
    state.bundle_status = JAPIC_ERR_ENGINE;

    assert(japic_cli_main(5, argv, &engine) == 1);
    assert(state.bundle_calls == 1);
    assert(state.eval_calls == 0);
    assert(state.shutdown_calls == 1);
}

static void test_file_errors(void)
{
    const char *fixture = "japic_cli_common_fixture.tmp";
    test_state_t state = {0};
    japic_cli_engine_t engine = make_engine(&state);
    char *missing[] = {(char *)"japic-test", (char *)"--file",
                       (char *)"japic_cli_common_missing.tmp"};
    char *embedded[] = {(char *)"japic-test", (char *)"--file",
                        (char *)fixture};
    FILE *file;

    remove(fixture);
    assert(japic_cli_main(3, missing, &engine) == 1);
    assert(state.shutdown_calls == 1);

    file = fopen(fixture, "wb");
    assert(file != NULL);
    assert(fwrite("a\0b", 1u, 3u, file) == 3u);
    assert(fclose(file) == 0);

    assert(japic_cli_main(3, embedded, &engine) == 1);
    assert(state.eval_calls == 0);
    assert(state.shutdown_calls == 2);
    remove(fixture);
}

static void test_parser_edge_errors(void)
{
    test_state_t state = {0};
    japic_cli_engine_t engine = make_engine(&state);
    char *duplicate_source[] = {(char *)"japic-test", (char *)"--eval",
                                (char *)"1", (char *)"--file", (char *)"x"};
    char *unsupported_bundle[] = {(char *)"japic-test", (char *)"--bundle",
                                  (char *)"std/fs", (char *)"--eval", (char *)"1"};
    char *unsupported_plugin[] = {(char *)"japic-test", (char *)"--plugin",
                                  (char *)"plugin.dll", (char *)"--eval", (char *)"1"};
    char *empty_permission[] = {(char *)"japic-test", (char *)"--allow-net",
                                (char *)"", (char *)"--eval", (char *)"1"};

    assert(japic_cli_main(5, duplicate_source, &engine) == 2);
    assert(state.shutdown_calls == 1);

    engine.bundle = NULL;
    assert(japic_cli_main(5, unsupported_bundle, &engine) == 2);
    assert(state.shutdown_calls == 2);

    engine.bundle = test_bundle;
    engine.plugin = NULL;
    assert(japic_cli_main(5, unsupported_plugin, &engine) == 2);
    assert(state.shutdown_calls == 3);

    engine.plugin = test_plugin;
    assert(japic_cli_main(5, empty_permission, &engine) == 2);
    assert(state.shutdown_calls == 4);
}

static void test_execution_errors(void)
{
    test_state_t state = {0};
    japic_cli_engine_t engine = make_engine(&state);
    char *permission[] = {(char *)"japic-test", (char *)"--allow-fs",
                          (char *)"C:/japic", (char *)"--eval", (char *)"1"};
    char *plugin[] = {(char *)"japic-test", (char *)"--plugin",
                      (char *)"plugin.dll", (char *)"--eval", (char *)"1"};
    char *eval[] = {(char *)"japic-test", (char *)"--eval", (char *)"1"};

    state.configure_status = JAPIC_ERR_ENGINE;
    assert(japic_cli_main(5, permission, &engine) == 1);
    assert(state.configure_calls == 1);
    assert(state.eval_calls == 0);
    assert(state.shutdown_calls == 1);

    state.configure_status = JAPIC_OK;
    state.plugin_status = JAPIC_ERR_ENGINE;
    assert(japic_cli_main(5, plugin, &engine) == 1);
    assert(state.plugin_calls == 1);
    assert(state.eval_calls == 0);
    assert(state.shutdown_calls == 2);

    state.plugin_status = JAPIC_OK;
    state.eval_status = JAPIC_ERR_ENGINE;
    assert(japic_cli_main(3, eval, &engine) == 1);
    assert(state.eval_calls == 1);
    assert(state.shutdown_calls == 3);
}

static void test_plugin_limit(void)
{
    test_state_t state = {0};
    japic_cli_engine_t engine = make_engine(&state);
    char *argv[37];
    int i;

    argv[0] = (char *)"japic-test";
    for (i = 0; i < 17; ++i) {
        argv[i * 2 + 1] = (char *)"--plugin";
        argv[i * 2 + 2] = (char *)"plugin.dll";
    }
    argv[35] = (char *)"--eval";
    argv[36] = (char *)"1";
    assert(japic_cli_main(37, argv, &engine) == 2);
    assert(state.plugin_calls == 0);
    assert(state.shutdown_calls == 1);
}

int main(void)
{
    test_help();
    test_argument_and_unsupported_hook_errors();
    test_permission_bundle_and_plugin_flow();
    test_bundle_failure();
    test_file_errors();
    test_parser_edge_errors();
    test_execution_errors();
    test_plugin_limit();
    return 0;
}
