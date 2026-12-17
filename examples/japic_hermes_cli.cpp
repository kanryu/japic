#include "japic_cli_common.h"
#include "hermes_script_buffer.h"

#include <jsi/jsi.h>
#include <memory>

namespace {
using RuntimePtr = std::unique_ptr<facebook::jsi::Runtime>;

japic_status_t eval_source(void *state, const char *source, size_t size)
{
    RuntimePtr *runtime = static_cast<RuntimePtr *>(state);
    if (runtime->get() == nullptr) return JAPIC_ERR_ENGINE;
    try {
        (void)(*runtime)->evaluateJavaScript(
            std::make_shared<JapicHermesScriptBuffer>(source, size),
            "<japic-cli>");
        return JAPIC_OK;
    } catch (...) {
        return JAPIC_ERR_ENGINE;
    }
}

void shutdown_engine(void *state)
{
    static_cast<RuntimePtr *>(state)->reset();
}
}

namespace japic_hermes {
std::unique_ptr<facebook::jsi::Runtime> create_runtime();
}

int main(int argc, char **argv)
{
    std::unique_ptr<facebook::jsi::Runtime> runtime =
        japic_hermes::create_runtime();
    if (runtime == nullptr) return 1;
    japic_cli_engine_t engine{&runtime, eval_source, shutdown_engine, nullptr,
                              nullptr, nullptr};
    return japic_cli_main(argc, argv, &engine);
}
