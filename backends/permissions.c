#include "japic.h"
#include "japic_permissions.h"

#include <string.h>

static int copy_rule(char *destination, const char *source)
{
    size_t length;
    if (source == NULL || source[0] == '\0') {
        return 0;
    }
    length = strlen(source);
    if (length >= JAPIC_PERMISSION_TEXT_SIZE) {
        return 0;
    }
    memcpy(destination, source, length + 1u);
    return 1;
}

void japic_permissions_init(japic_permissions_t *permissions)
{
    if (permissions != NULL) {
        memset(permissions, 0, sizeof(*permissions));
    }
}

int japic_permissions_allow_fs(japic_permissions_t *permissions,
                               const char *absolute_path)
{
    if (permissions == NULL || permissions->fs_count >= JAPIC_MAX_PERMISSION_RULES) {
        return 0;
    }
    if (!copy_rule(permissions->fs_roots[permissions->fs_count], absolute_path)) {
        return 0;
    }
    permissions->fs_count++;
    return 1;
}

int japic_permissions_allow_net(japic_permissions_t *permissions,
                                const char *host_and_optional_port)
{
    if (permissions == NULL || permissions->net_count >= JAPIC_MAX_PERMISSION_RULES) {
        return 0;
    }
    if (!copy_rule(permissions->net_hosts[permissions->net_count], host_and_optional_port)) {
        return 0;
    }
    permissions->net_count++;
    return 1;
}

int japic_permissions_check_fs(const japic_permissions_t *permissions,
                               const char *absolute_path)
{
    size_t i;
    size_t root_length;
    if (permissions == NULL || absolute_path == NULL) {
        return 0;
    }
    for (i = 0; i < permissions->fs_count; ++i) {
        root_length = strlen(permissions->fs_roots[i]);
        if (strncmp(permissions->fs_roots[i], absolute_path, root_length) == 0 &&
            (absolute_path[root_length] == '\0' ||
             absolute_path[root_length] == '/' ||
             absolute_path[root_length] == '\\')) {
            return 1;
        }
    }
    return 0;
}

int japic_permissions_check_net(const japic_permissions_t *permissions,
                                const char *host_and_optional_port)
{
    size_t i;
    if (permissions == NULL || host_and_optional_port == NULL) {
        return 0;
    }
    for (i = 0; i < permissions->net_count; ++i) {
        if (strcmp(permissions->net_hosts[i], host_and_optional_port) == 0) {
            return 1;
        }
    }
    return 0;
}

japic_status_t japic_env_check_fs(const japic_env_t *env, const char *absolute_path)
{
    if (env == NULL || env->permissions == NULL || absolute_path == NULL) {
        return JAPIC_ERR_PERMISSION_DENIED;
    }
    return japic_permissions_check_fs(env->permissions, absolute_path)
        ? JAPIC_OK : JAPIC_ERR_PERMISSION_DENIED;
}

japic_status_t japic_env_check_net(const japic_env_t *env,
                                   const char *host_and_optional_port)
{
    if (env == NULL || env->permissions == NULL || host_and_optional_port == NULL) {
        return JAPIC_ERR_PERMISSION_DENIED;
    }
    return japic_permissions_check_net(env->permissions, host_and_optional_port)
        ? JAPIC_OK : JAPIC_ERR_PERMISSION_DENIED;
}
