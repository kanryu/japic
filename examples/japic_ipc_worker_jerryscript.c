#include "japic_jerryscript.h"
#include "japic_ipc_worker.h"
#include "jerryscript.h"
#include <stdlib.h>
#include <string.h>

static japic_status_t init_engine(void *data) { return japic_jerryscript_init((japic_jerryscript_t *)data); }
static void shutdown_engine(void *data) { japic_jerryscript_shutdown((japic_jerryscript_t *)data); }
static japic_env_t *get_env(void *data) { return &((japic_jerryscript_t *)data)->env; }

static japic_status_t eval(void *data, japic_handle_t target, const char *script,
                           size_t script_size, uint8_t **result, size_t *result_size)
{
    japic_jerryscript_t *engine = (japic_jerryscript_t *)data;
    jerry_value_t parsed, value, text;
    jerry_size_t size;
    uint8_t *copy;
    if (engine == NULL || engine->adapter_data == NULL || script == NULL ||
        result == NULL || result_size == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    *result = NULL; *result_size = 0;
    if (target != JAPIC_INVALID_HANDLE &&
        japic_jerryscript_publish_global(engine, "__japic_eval_target", target) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    parsed = jerry_parse((const jerry_char_t *)script, script_size, NULL);
    if (jerry_value_is_exception(parsed)) { jerry_value_free(parsed); return JAPIC_ERR_ENGINE; }
    value = jerry_run(parsed); jerry_value_free(parsed);
    if (jerry_value_is_exception(value)) { jerry_value_free(value); return JAPIC_ERR_ENGINE; }
    text = jerry_value_to_string(value); jerry_value_free(value);
    if (jerry_value_is_exception(text)) { jerry_value_free(text); return JAPIC_ERR_ENGINE; }
    size = jerry_string_size(text, JERRY_ENCODING_UTF8);
    copy = (uint8_t *)malloc((size_t)size + 1u);
    if (copy == NULL) { jerry_value_free(text); return JAPIC_ERR_OUT_OF_MEMORY; }
    jerry_string_to_buffer(text, JERRY_ENCODING_UTF8, (jerry_char_t *)copy, size);
    copy[size] = 0; *result = copy; *result_size = size;
    jerry_value_free(text);
    return JAPIC_OK;
}

int main(int argc, char **argv)
{
    japic_jerryscript_t engine; japic_ipc_worker_hooks_t hooks;
    if (argc != 3 || strcmp(argv[1], "--endpoint") != 0) return 1;
    memset(&engine, 0, sizeof(engine)); hooks.engine = &engine;
    hooks.init = init_engine; hooks.shutdown = shutdown_engine;
    hooks.get_env = get_env; hooks.eval = eval;
    return japic_ipc_worker_run(argv[2], &hooks) == JAPIC_OK ? 0 : 5;
}
