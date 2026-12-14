#include "japic_ipc_worker.h"
#include "japic_libjs.h"

#include <cstring>

static japic_status_t init_engine(void *data)
{
    return japic_libjs_init(static_cast<japic_libjs_t *>(data));
}

static void shutdown_engine(void *data)
{
    japic_libjs_shutdown(static_cast<japic_libjs_t *>(data));
}

static japic_env_t *get_env(void *data)
{
    return &static_cast<japic_libjs_t *>(data)->env;
}

static japic_status_t eval(void *data, japic_handle_t target,
                           const char *script, size_t script_size,
                           uint8_t **result, size_t *result_size)
{
    return japic_libjs_eval(static_cast<japic_libjs_t *>(data), target, script,
                            script_size, result, result_size);
}

int main(int argc, char **argv)
{
    japic_libjs_t engine {};
    japic_ipc_worker_hooks_t hooks {};
    if (argc != 3 || std::strcmp(argv[1], "--endpoint") != 0)
        return 1;
    hooks.engine = &engine;
    hooks.init = init_engine;
    hooks.shutdown = shutdown_engine;
    hooks.get_env = get_env;
    hooks.eval = eval;
    return japic_ipc_worker_run(argv[2], &hooks) == JAPIC_OK ? 0 : 5;
}
