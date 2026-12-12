#ifndef JAPIC_PERMISSIONS_H
#define JAPIC_PERMISSIONS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JAPIC_MAX_PERMISSION_RULES 16u
#define JAPIC_PERMISSION_TEXT_SIZE 512u

typedef struct japic_permissions_t {
    size_t fs_count;
    size_t net_count;
    char fs_roots[JAPIC_MAX_PERMISSION_RULES][JAPIC_PERMISSION_TEXT_SIZE];
    char net_hosts[JAPIC_MAX_PERMISSION_RULES][JAPIC_PERMISSION_TEXT_SIZE];
} japic_permissions_t;

void japic_permissions_init(japic_permissions_t *permissions);

/* Rules must be normalized absolute paths. A rule grants the directory and
 * everything below it, with path-separator boundary checking. */
int japic_permissions_allow_fs(japic_permissions_t *permissions,
                               const char *absolute_path);

/* A network rule is an exact host[:port] match. */
int japic_permissions_allow_net(japic_permissions_t *permissions,
                                const char *host_and_optional_port);

int japic_permissions_check_fs(const japic_permissions_t *permissions,
                               const char *absolute_path);
int japic_permissions_check_net(const japic_permissions_t *permissions,
                                const char *host_and_optional_port);

#ifdef __cplusplus
}
#endif

#endif /* JAPIC_PERMISSIONS_H */
