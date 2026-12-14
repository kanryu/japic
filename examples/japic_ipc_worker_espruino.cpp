#include "japic_espruino.h"
#include "japic_ipc_worker.h"

#include <cstring>

static japic_status_t init_engine(void *engine)
{
    return japic_espruino_init(static_cast<japic_espruino_t *>(engine));
}

static void shutdown_engine(void *engine)
{
    japic_espruino_shutdown(static_cast<japic_espruino_t *>(engine));
}

static japic_env_t *get_env(void *engine)
{
    auto *instance = static_cast<japic_espruino_t *>(engine);
    return instance ? &instance->env : nullptr;
}

static japic_status_t eval_engine(void *engine, japic_handle_t target,
                                  const char *script, size_t script_size,
                                  uint8_t **result, size_t *result_size)
{
    return japic_espruino_eval(static_cast<japic_espruino_t *>(engine), target,
                               script, script_size, result, result_size);
}

int main(int argc, char **argv)
{
    japic_espruino_t engine;
    japic_ipc_worker_hooks_t hooks;

    if (argc != 3 || std::strcmp(argv[1], "--endpoint") != 0)
        return 2;
    std::memset(&engine, 0, sizeof(engine));
    std::memset(&hooks, 0, sizeof(hooks));
    hooks.engine = &engine;
    hooks.init = init_engine;
    hooks.shutdown = shutdown_engine;
    hooks.get_env = get_env;
    hooks.eval = eval_engine;
    return japic_ipc_worker_run(argv[2], &hooks) == JAPIC_OK ? 0 : 1;
}
