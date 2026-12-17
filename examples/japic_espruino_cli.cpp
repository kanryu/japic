#include "japic_cli_common.h"
#include "japic_espruino.h"

#include <cstdlib>

static japic_status_t eval_source(void *state, const char *source, size_t size)
{
    uint8_t *result = nullptr;
    size_t result_size = 0;
    japic_status_t status = japic_espruino_eval(
        static_cast<japic_espruino_t *>(state), JAPIC_INVALID_HANDLE,
        source, size, &result, &result_size);
    std::free(result);
    return status;
}

static void shutdown_engine(void *state)
{
    japic_espruino_shutdown(static_cast<japic_espruino_t *>(state));
}

static japic_status_t configure_engine(
    void *state, const japic_permissions_t *permissions)
{
    static_cast<japic_espruino_t *>(state)->env.permissions = permissions;
    return JAPIC_OK;
}

int main(int argc, char **argv)
{
    japic_espruino_t instance{};
    japic_cli_engine_t engine;
    if (japic_espruino_init(&instance) != JAPIC_OK) return 1;
    engine.state = &instance;
    engine.eval = eval_source;
    engine.shutdown = shutdown_engine;
    engine.configure = configure_engine;
    engine.bundle = nullptr;
    engine.plugin = nullptr;
    return japic_cli_main(argc, argv, &engine);
}
