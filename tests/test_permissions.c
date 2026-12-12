#include "japic_permissions.h"
#include "japic.h"

#include <assert.h>

int main(void)
{
    japic_permissions_t permissions;
    japic_permissions_init(&permissions);

    assert(!japic_permissions_check_fs(&permissions, "C:/plugins/data/a.txt"));
    assert(japic_permissions_allow_fs(&permissions, "C:/plugins/data"));
    assert(japic_permissions_check_fs(&permissions, "C:/plugins/data/a.txt"));
    assert(japic_permissions_check_fs(&permissions, "C:/plugins/data"));
    assert(!japic_permissions_check_fs(&permissions, "C:/plugins/database/a.txt"));

    assert(japic_permissions_allow_net(&permissions, "example.com:443"));
    assert(japic_permissions_check_net(&permissions, "example.com:443"));
    assert(!japic_permissions_check_net(&permissions, "example.com:80"));
    assert(!japic_permissions_check_net(&permissions, "other.example.com:443"));

    {
        japic_env_t env;
        japic_vtable_t api = {0};
        api.abi_version = JAPIC_ABI_VERSION;
        api.struct_size = (uint32_t)sizeof(api);
        assert(japic_direct_init_with_permissions(&env, &api, &permissions) == JAPIC_OK);
        assert(japic_env_check_fs(&env, "C:/plugins/data/a.txt") == JAPIC_OK);
        assert(japic_env_check_fs(&env, "C:/private/a.txt") == JAPIC_ERR_PERMISSION_DENIED);
        assert(japic_env_check_net(&env, "example.com:443") == JAPIC_OK);
        assert(japic_env_check_net(&env, "example.com:80") == JAPIC_ERR_PERMISSION_DENIED);
    }
    return 0;
}
