#include "japic_duktape.h"
#include "japic_ipc_worker.h"
#include "duktape.h"
#include <stdlib.h>
#include <string.h>

static japic_status_t init_engine(void *data) { return japic_duktape_init((japic_duktape_t *)data); }
static void shutdown_engine(void *data) { japic_duktape_shutdown((japic_duktape_t *)data); }
static japic_env_t *get_env(void *data) { return &((japic_duktape_t *)data)->env; }

static japic_status_t eval(void *data, japic_handle_t target, const char *script,
                           size_t script_size, uint8_t **result, size_t *result_size)
{
    japic_duktape_t *engine = (japic_duktape_t *)data;
    duk_context *context;
    const char *text;
    size_t text_size;
    uint8_t *copy;
    duk_idx_t top;
    japic_status_t status = JAPIC_OK;
    if (engine == NULL || script == NULL || result == NULL || result_size == NULL)
        return JAPIC_ERR_INVALID_ARGUMENT;
    context = (duk_context *)engine->context;
    if (context == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    *result = NULL; *result_size = 0; top = duk_get_top(context);
    if (target != JAPIC_INVALID_HANDLE)
        status = japic_duktape_publish_global(engine, "__japic_eval_target", target);
    if (status == JAPIC_OK && duk_peval_lstring(context, script, script_size) != 0)
        status = JAPIC_ERR_ENGINE;
    if (status == JAPIC_OK) {
        text = duk_safe_to_lstring(context, -1, &text_size);
        if (text == NULL) status = JAPIC_ERR_ENGINE;
        else {
            copy = (uint8_t *)malloc(text_size + 1u);
            if (copy == NULL) status = JAPIC_ERR_OUT_OF_MEMORY;
            else { memcpy(copy, text, text_size); copy[text_size] = 0; *result = copy; *result_size = text_size; }
        }
    }
    duk_set_top(context, top);
    return status;
}

int main(int argc, char **argv)
{
    japic_duktape_t engine; japic_ipc_worker_hooks_t hooks;
    if (argc != 3 || strcmp(argv[1], "--endpoint") != 0) return 1;
    memset(&engine, 0, sizeof(engine)); hooks.engine = &engine;
    hooks.init = init_engine; hooks.shutdown = shutdown_engine;
    hooks.get_env = get_env; hooks.eval = eval;
    return japic_ipc_worker_run(argv[2], &hooks) == JAPIC_OK ? 0 : 5;
}
