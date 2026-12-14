#ifndef JAPIC_H
#define JAPIC_H

/* japic: JavaScript API for C */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JAPIC_ABI_VERSION 1u

#if defined(_WIN32)
#  define JAPIC_PLUGIN_EXPORT __declspec(dllexport)
#else
#  define JAPIC_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

typedef uint64_t japic_handle_t;
typedef uint64_t japic_request_id_t;

#define JAPIC_INVALID_HANDLE ((japic_handle_t)0)

typedef enum japic_status_t {
    JAPIC_OK = 0,
    JAPIC_ERR_INVALID_ARGUMENT = 1,
    JAPIC_ERR_OUT_OF_MEMORY = 2,
    JAPIC_ERR_ENGINE = 3,
    JAPIC_ERR_PERMISSION_DENIED = 4,
    JAPIC_ERR_UNSUPPORTED = 5,
    JAPIC_ERR_PROTOCOL = 6
} japic_status_t;

typedef enum japic_value_type_t {
    JAPIC_VALUE_UNDEFINED = 0,
    JAPIC_VALUE_NULL = 1,
    JAPIC_VALUE_BOOLEAN = 2,
    JAPIC_VALUE_NUMBER = 3,
    JAPIC_VALUE_STRING = 4,
    JAPIC_VALUE_OBJECT = 5,
    JAPIC_VALUE_FUNCTION = 6,
    JAPIC_VALUE_EXTERNAL = 7,
    JAPIC_VALUE_BYTES = 8
} japic_value_type_t;

typedef struct japic_bytes_t {
    const uint8_t *data;
    size_t size;
} japic_bytes_t;

typedef struct japic_value_t {
    japic_value_type_t type;
    union {
        int boolean;
        double number;
        japic_bytes_t string;
        japic_handle_t handle;
    } as;
} japic_value_t;

typedef struct japic_env_t japic_env_t;
typedef struct japic_handle_scope_t japic_handle_scope_t;
typedef struct japic_permissions_t japic_permissions_t;

typedef japic_status_t (*japic_native_callback_fn)(
    japic_env_t *env,
    japic_handle_t this_value,
    const japic_handle_t *argv,
    size_t argc,
    japic_handle_t *result,
    void *user_data);

typedef struct japic_property_def_t {
    const char *name;
    size_t name_size;
    japic_native_callback_fn callback;
    void *user_data;
} japic_property_def_t;

typedef struct japic_vtable_t {
    uint32_t abi_version;
    uint32_t struct_size;

    japic_status_t (*begin_scope)(japic_env_t *, japic_handle_scope_t **);
    void (*end_scope)(japic_env_t *, japic_handle_scope_t *);

    japic_status_t (*create_object)(japic_env_t *, japic_handle_t *);
    japic_status_t (*create_string)(japic_env_t *, const uint8_t *, size_t, japic_handle_t *);
    japic_status_t (*get_value)(japic_env_t *, japic_handle_t, japic_value_t *);
    japic_status_t (*set_property)(japic_env_t *, japic_handle_t, const char *, size_t, japic_handle_t);
    japic_status_t (*define_properties)(japic_env_t *, japic_handle_t, const japic_property_def_t *, size_t);
    japic_status_t (*call)(japic_env_t *, japic_handle_t, japic_handle_t, const japic_handle_t *, size_t, japic_handle_t *);
    japic_status_t (*throw_error)(japic_env_t *, const uint8_t *, size_t);
    japic_status_t (*attach_external)(japic_env_t *, japic_handle_t, void *, void (*finalizer)(void *));
    japic_status_t (*get_external)(japic_env_t *, japic_handle_t, void **);

    /* Optional primitive, byte-buffer, and Promise operations. */
    japic_status_t (*create_boolean)(japic_env_t *, int, japic_handle_t *);
    japic_status_t (*create_number)(japic_env_t *, double, japic_handle_t *);
    japic_status_t (*create_integer)(japic_env_t *, int64_t, japic_handle_t *);
    japic_status_t (*create_bytes)(japic_env_t *, const uint8_t *, size_t,
                                   japic_handle_t *);
    japic_status_t (*create_promise)(japic_env_t *, japic_handle_t *,
                                     japic_handle_t *, japic_handle_t *);
    japic_status_t (*promise_resolve)(japic_env_t *, japic_handle_t,
                                      japic_handle_t);
    japic_status_t (*promise_reject)(japic_env_t *, japic_handle_t,
                                     japic_handle_t);
} japic_vtable_t;

struct japic_env_t {
    uint32_t abi_version;
    uint32_t struct_size;
    const japic_vtable_t *api;
    void *engine_data;
    void *backend_data;
    const japic_permissions_t *permissions;
};

typedef struct japic_plugin_t {
    uint32_t abi_version;
    uint32_t struct_size;
    const char *name;
    size_t name_size;
    japic_status_t (*initialize)(japic_env_t *, japic_handle_t *exports);
    void (*shutdown)(japic_env_t *);
} japic_plugin_t;

typedef const japic_plugin_t *(*japic_plugin_entry_fn)(void);

static inline int japic_has_field(size_t struct_size, size_t field_end) {
    return struct_size >= field_end;
}

/* Implemented by the selected backend. */
japic_status_t japic_direct_init(japic_env_t *env, const japic_vtable_t *api);
japic_status_t japic_direct_init_with_permissions(
    japic_env_t *env,
    const japic_vtable_t *api,
    const japic_permissions_t *permissions);
void japic_direct_shutdown(japic_env_t *env);
japic_status_t japic_plugin_validate(const japic_plugin_t *plugin);
japic_status_t japic_plugin_shutdown(const japic_plugin_t *plugin,
                                     japic_env_t *env);

/* Safe VTable dispatchers; old/smaller VTables return UNSUPPORTED. */
japic_status_t japic_begin_scope(japic_env_t *env, japic_handle_scope_t **scope);
japic_status_t japic_end_scope(japic_env_t *env, japic_handle_scope_t *scope);
japic_status_t japic_create_object(japic_env_t *env, japic_handle_t *result);
japic_status_t japic_create_string(japic_env_t *env, const uint8_t *data,
                                   size_t size, japic_handle_t *result);
japic_status_t japic_create_boolean(japic_env_t *env, int value,
                                    japic_handle_t *result);
japic_status_t japic_create_number(japic_env_t *env, double value,
                                   japic_handle_t *result);
japic_status_t japic_create_integer(japic_env_t *env, int64_t value,
                                    japic_handle_t *result);
japic_status_t japic_create_bytes(japic_env_t *env, const uint8_t *data,
                                  size_t size, japic_handle_t *result);
japic_status_t japic_create_promise(japic_env_t *env, japic_handle_t *promise,
                                    japic_handle_t *resolve,
                                    japic_handle_t *reject);
japic_status_t japic_promise_resolve(japic_env_t *env, japic_handle_t resolve,
                                     japic_handle_t value);
japic_status_t japic_promise_reject(japic_env_t *env, japic_handle_t reject,
                                    japic_handle_t value);
japic_status_t japic_set_property(japic_env_t *env, japic_handle_t object,
                                  const char *name, size_t name_size,
                                  japic_handle_t value);
japic_status_t japic_get_value(japic_env_t *env, japic_handle_t value,
                               japic_value_t *result);
japic_status_t japic_define_properties(japic_env_t *env, japic_handle_t object,
                                       const japic_property_def_t *defs,
                                       size_t count);
japic_status_t japic_call(japic_env_t *env, japic_handle_t function,
                          japic_handle_t this_value, const japic_handle_t *argv,
                          size_t argc, japic_handle_t *result);
japic_status_t japic_attach_external(japic_env_t *env, japic_handle_t object,
                                     void *pointer, void (*finalizer)(void *));
japic_status_t japic_get_external(japic_env_t *env, japic_handle_t object,
                                  void **pointer);
japic_status_t japic_throw_error(japic_env_t *env, const uint8_t *message,
                                 size_t message_size);

/* Centralized checks used by host-provided OS libraries. */
japic_status_t japic_env_check_fs(const japic_env_t *env, const char *absolute_path);
japic_status_t japic_env_check_net(const japic_env_t *env, const char *host_and_optional_port);

#ifdef __cplusplus
}
#endif

#endif /* JAPIC_H */
