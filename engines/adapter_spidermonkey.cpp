#include "japic.h"

/* SpiderMonkey-specific rooting and JS::Handle conversion will be implemented
 * here. Keeping this translation unit in C++ isolates the engine ABI. */

extern "C" japic_status_t japic_spidermonkey_adapter_init(
    japic_env_t *env, void *runtime, void *context)
{
    if (env == nullptr || runtime == nullptr || context == nullptr) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    env->engine_data = runtime;
    env->backend_data = context;
    return JAPIC_ERR_UNSUPPORTED;
}
