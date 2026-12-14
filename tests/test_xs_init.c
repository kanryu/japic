#include "japic_xs.h"
#include <stdio.h>
#include <stdlib.h>

static japic_status_t callback(japic_env_t *env, japic_handle_t self,
                               const japic_handle_t *argv, size_t argc,
                               japic_handle_t *result, void *data)
{
    static const uint8_t text[] = "callback-result";
    (void)self; (void)argv; (void)argc; (void)data;
    return japic_create_string(env, text, sizeof(text) - 1u, result);
}

int main(void)
{
    japic_xs_t instance;
    japic_status_t status = japic_xs_init(&instance);
    printf("init=%d\n", (int)status);
    if (status == JAPIC_OK) {
        uint8_t *result = NULL;
        size_t result_size = 0;
        status = japic_xs_eval(&instance, JAPIC_INVALID_HANDLE, "1 + 1", 5,
                               &result, &result_size);
        printf("eval=%d size=%zu text=%s\n", (int)status, result_size,
               result ? (char *)result : "");
        free(result);
        {
            japic_handle_t object;
            japic_property_def_t def = {"callback", 8, callback, NULL};
            status = japic_create_object(&instance.env, &object);
            printf("object=%d\n", (int)status);
            status = japic_define_properties(&instance.env, object, &def, 1);
            printf("define=%d\n", (int)status);
            status = japic_xs_publish_global(&instance, "probe", object);
            printf("publish=%d\n", (int)status);
            result = NULL; result_size = 0;
            status = japic_xs_eval(&instance, object, "probe.callback()", 16,
                                   &result, &result_size);
            printf("callback=%d size=%zu text=%s\n", (int)status, result_size,
                   result ? (char *)result : "");
            free(result);
        }
        japic_xs_shutdown(&instance);
    }
    return status == JAPIC_OK ? 0 : 1;
}
