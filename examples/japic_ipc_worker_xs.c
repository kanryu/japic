#include "japic_ipc_worker.h"
#include "japic_xs.h"

#include <string.h>

static japic_status_t init_engine(void *data)
{
    return japic_xs_init((japic_xs_t *)data);
}

static void shutdown_engine(void *data)
{ japic_xs_shutdown((japic_xs_t *)data); }

static japic_env_t *get_env(void *data)
{ return &((japic_xs_t *)data)->env; }

static japic_status_t eval(void *data, japic_handle_t target, const char *script,
                           size_t script_size, uint8_t **result,
                           size_t *result_size)
{ return japic_xs_eval((japic_xs_t *)data, target, script, script_size, result, result_size); }

int main(int argc, char **argv)
{
    japic_xs_t engine;
    japic_ipc_worker_hooks_t hooks;
    if (argc != 3 || strcmp(argv[1], "--endpoint") != 0) return 1;
    memset(&engine, 0, sizeof(engine));
    memset(&hooks, 0, sizeof(hooks));
    hooks.engine = &engine;
    hooks.init = init_engine;
    hooks.shutdown = shutdown_engine;
    hooks.get_env = get_env;
    hooks.eval = eval;
    return japic_ipc_worker_run(argv[2], &hooks) == JAPIC_OK ? 0 : 5;
}
