#include "japic_quickjs.h"
#include "japic_ipc_worker.h"
#include "quickjs.h"

#include <stdlib.h>
#include <string.h>

static japic_status_t quickjs_init(void *data) { return japic_quickjs_init((japic_quickjs_t *)data); }
static void quickjs_shutdown(void *data) { japic_quickjs_shutdown((japic_quickjs_t *)data); }
static japic_env_t *quickjs_get_env(void *data) { return &((japic_quickjs_t *)data)->env; }

static japic_status_t quickjs_eval(void *data, japic_handle_t target,
                                   const char *script, size_t script_size,
                                   uint8_t **result, size_t *result_size)
{
    japic_quickjs_t *instance = (japic_quickjs_t *)data;
    JSContext *context = instance == NULL ? NULL : (JSContext *)instance->context;
    JSValue value = JS_UNDEFINED;
    const char *text = NULL;
    size_t text_size = 0;
    uint8_t *copy;
    japic_status_t status = JAPIC_OK;
    if (context == NULL || script == NULL || result == NULL || result_size == NULL)
        return JAPIC_ERR_INVALID_ARGUMENT;
    *result = NULL; *result_size = 0;
    if (target != JAPIC_INVALID_HANDLE)
        status = japic_quickjs_publish_global(instance, "__japic_eval_target", target);
    if (status == JAPIC_OK) {
        value = JS_Eval(context, script, script_size, "<japic-ipc>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(value)) status = JAPIC_ERR_ENGINE;
    }
    if (status == JAPIC_OK) {
        text = JS_ToCStringLen(context, &text_size, value);
        if (text == NULL) status = JAPIC_ERR_ENGINE;
    }
    if (status == JAPIC_OK) {
        copy = (uint8_t *)malloc(text_size + 1u);
        if (copy == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
        else { memcpy(copy, text, text_size); copy[text_size] = 0; *result = copy; *result_size = text_size; }
    }
    if (text != NULL) JS_FreeCString(context, text);
    JS_FreeValue(context, value);
    return status;
}

int main(int argc, char **argv)
{
    japic_quickjs_t instance;
    japic_ipc_worker_hooks_t hooks;
    if (argc != 3 || strcmp(argv[1], "--endpoint") != 0) return 1;
    memset(&instance, 0, sizeof(instance)); memset(&hooks, 0, sizeof(hooks));
    hooks.engine = &instance; hooks.init = quickjs_init; hooks.shutdown = quickjs_shutdown;
    hooks.get_env = quickjs_get_env; hooks.eval = quickjs_eval;
    return japic_ipc_worker_run(argv[2], &hooks) == JAPIC_OK ? 0 : 5;
}
