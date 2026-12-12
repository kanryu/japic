#include "japic.h"

#include <assert.h>

const japic_plugin_t *japic_plugin_entry(void);

int main(void)
{
    japic_env_t env = {0};
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    const japic_plugin_t *plugin = japic_plugin_entry();

    assert(japic_plugin_validate(plugin) == JAPIC_OK);
    assert(plugin->initialize(&env, &exports) == JAPIC_OK);
    assert(exports == JAPIC_INVALID_HANDLE);
    plugin->shutdown(&env);
    return 0;
}
