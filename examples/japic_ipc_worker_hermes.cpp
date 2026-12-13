#include "japic_ipc_worker.h"
#include <jsi/jsi.h>
#include <cstring>
#include <memory>

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime();
japic_env_t *get_env(facebook::jsi::Runtime &runtime);
japic_status_t eval(facebook::jsi::Runtime &runtime, japic_handle_t target,
                    const char *script, size_t script_size,
                    uint8_t **result, size_t *result_size);
}

static japic_status_t init_engine(void *data)
{
    std::unique_ptr<facebook::jsi::Runtime> *runtime =
        static_cast<std::unique_ptr<facebook::jsi::Runtime> *>(data);
    *runtime = japic_hermes::create_runtime();
    return runtime->get() == nullptr ? JAPIC_ERR_ENGINE : JAPIC_OK;
}

static void shutdown_engine(void *data)
{
    static_cast<std::unique_ptr<facebook::jsi::Runtime> *>(data)->reset();
}

static japic_env_t *get_engine_env(void *data)
{
    std::unique_ptr<facebook::jsi::Runtime> *runtime =
        static_cast<std::unique_ptr<facebook::jsi::Runtime> *>(data);
    return runtime->get() == nullptr ? nullptr : japic_hermes::get_env(**runtime);
}

static japic_status_t eval_engine(void *data, japic_handle_t target,
                                  const char *script, size_t script_size,
                                  uint8_t **result, size_t *result_size)
{
    std::unique_ptr<facebook::jsi::Runtime> *runtime =
        static_cast<std::unique_ptr<facebook::jsi::Runtime> *>(data);
    return runtime->get() == nullptr ? JAPIC_ERR_ENGINE :
        japic_hermes::eval(**runtime, target, script, script_size,
                           result, result_size);
}

int main(int argc, char **argv)
{
    japic_ipc_worker_hooks_t hooks{};
    std::unique_ptr<facebook::jsi::Runtime> runtime;
    if (argc != 3 || std::strcmp(argv[1], "--endpoint") != 0) return 1;
    hooks.engine = &runtime; hooks.init = init_engine; hooks.shutdown = shutdown_engine;
    hooks.get_env = get_engine_env; hooks.eval = eval_engine;
    return japic_ipc_worker_run(argv[2], &hooks) == JAPIC_OK ? 0 : 5;
}
