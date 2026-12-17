#include "japic_quickjs.h"

#include "quickjs.h"

#include <string.h>

JSModuleDef *japic_env_module_create(JSContext *context,
                                     const char *module_name);
japic_status_t japic_quickjs_adapter_bind(japic_quickjs_t *instance);
void japic_quickjs_adapter_unbind(japic_quickjs_t *instance);
JSValue japic_quickjs_handle_value(japic_env_t *env, japic_handle_t handle);

static JSModuleDef *japic_module_loader(JSContext *context,
                                        const char *module_name,
                                        void *opaque)
{
    (void)opaque;
    if (strcmp(module_name, "japic:env") == 0) {
        return japic_env_module_create(context, module_name);
    }
    return NULL;
}

static JSValue japic_global(JSContext *context)
{
    JSValue global = JS_GetGlobalObject(context);
    JSValue object = JS_NewObject(context);
    JS_SetPropertyStr(context, object, "abiVersion",
                      JS_NewInt32(context, (int32_t)JAPIC_ABI_VERSION));
    JS_SetPropertyStr(context, global, "japic", object);
    return global;
}

static japic_status_t japic_quickjs_init_internal(
    japic_quickjs_t *instance,
    const japic_permissions_t *permissions)
{
    JSRuntime *runtime;
    JSContext *context;
    JSValue global;

    if (instance == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    memset(instance, 0, sizeof(*instance));
    runtime = JS_NewRuntime();
    if (runtime == NULL) {
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    context = JS_NewContext(runtime);
    if (context == NULL) {
        JS_FreeRuntime(runtime);
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    JS_SetModuleLoaderFunc(runtime, NULL, japic_module_loader, NULL);
    instance->runtime = runtime;
    instance->context = context;
    if (japic_quickjs_adapter_bind(instance) != JAPIC_OK) {
        JS_FreeContext(context);
        JS_FreeRuntime(runtime);
        memset(instance, 0, sizeof(*instance));
        return JAPIC_ERR_OUT_OF_MEMORY;
    }
    instance->env.permissions = permissions;
    JS_SetContextOpaque(context, &instance->env);
    global = japic_global(context);
    JS_FreeValue(context, global);
    return JAPIC_OK;
}

japic_status_t japic_quickjs_init(japic_quickjs_t *instance)
{
    return japic_quickjs_init_internal(instance, NULL);
}

japic_status_t japic_quickjs_init_with_permissions(
    japic_quickjs_t *instance,
    const japic_permissions_t *permissions)
{
    return japic_quickjs_init_internal(instance, permissions);
}

japic_status_t japic_quickjs_eval_module(japic_quickjs_t *instance,
                                         const char *source)
{
    if (source == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    return japic_quickjs_eval_module_n(instance, source, strlen(source));
}

japic_status_t japic_quickjs_eval_module_n(japic_quickjs_t *instance,
                                           const char *source,
                                           size_t source_size)
{
    JSValue value;
    if (instance == NULL || instance->context == NULL || source == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    value = JS_Eval((JSContext *)instance->context, source, source_size,
                    "<japic-module>", JS_EVAL_TYPE_MODULE);
    if (JS_IsException(value)) {
        JS_FreeValue((JSContext *)instance->context, value);
        return JAPIC_ERR_ENGINE;
    }
    JS_FreeValue((JSContext *)instance->context, value);
    return JAPIC_OK;
}

japic_status_t japic_quickjs_publish_global(japic_quickjs_t *instance,
                                            const char *name,
                                            japic_handle_t value)
{
    JSContext *context;
    JSValue global;
    JSValue js_value;
    if (instance == NULL || instance->context == NULL || name == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    context = (JSContext *)instance->context;
    js_value = japic_quickjs_handle_value(&instance->env, value);
    if (JS_IsException(js_value)) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    global = JS_GetGlobalObject(context);
    if (JS_SetPropertyStr(context, global, name, js_value) < 0) {
        JS_FreeValue(context, global);
        return JAPIC_ERR_ENGINE;
    }
    JS_FreeValue(context, global);
    return JAPIC_OK;
}

void japic_quickjs_shutdown(japic_quickjs_t *instance)
{
    if (instance == NULL) {
        return;
    }
    japic_quickjs_adapter_unbind(instance);
    if (instance->context != NULL) {
        JS_FreeContext((JSContext *)instance->context);
    }
    if (instance->runtime != NULL) {
        JS_FreeRuntime((JSRuntime *)instance->runtime);
    }
    memset(instance, 0, sizeof(*instance));
}

japic_status_t japic_quickjs_eval_bool(japic_quickjs_t *instance,
                                       const char *source, int *result)
{
    JSValue value;
    if (instance == NULL || instance->context == NULL || source == NULL ||
        result == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    value = JS_Eval((JSContext *)instance->context, source, strlen(source),
                    "<japic>", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(value)) {
        JS_FreeValue((JSContext *)instance->context, value);
        return JAPIC_ERR_ENGINE;
    }
    *result = JS_ToBool((JSContext *)instance->context, value);
    JS_FreeValue((JSContext *)instance->context, value);
    return JAPIC_OK;
}

japic_status_t japic_quickjs_run_pending_jobs(japic_quickjs_t *instance)
{
    JSContext *context = NULL;
    int status;
    if (instance == NULL || instance->runtime == NULL) {
        return JAPIC_ERR_INVALID_ARGUMENT;
    }
    do {
        status = JS_ExecutePendingJob((JSRuntime *)instance->runtime, &context);
        if (status < 0) return JAPIC_ERR_ENGINE;
    } while (status > 0);
    return JAPIC_OK;
}
