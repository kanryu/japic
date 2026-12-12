#include "quickjs.h"
#include "japic_quickjs.h"

#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  include <windows.h>
#else
extern char **environ;
#endif

JSValue japic_quickjs_handle_value(japic_env_t *env, japic_handle_t handle);

static int add_environment_entry(japic_env_t *env, japic_handle_t object,
                                 const char *entry)
{
    const char *separator;
    size_t key_size;
    japic_handle_t value;

    /* Windows may expose drive-current-directory entries such as =C:=... . */
    if (entry == NULL || entry[0] == '\0' || entry[0] == '=') {
        return 0;
    }
    separator = strchr(entry, '=');
    if (separator == NULL || separator == entry) {
        return 0;
    }
    key_size = (size_t)(separator - entry);
    if (japic_create_string(env, (const uint8_t *)(separator + 1),
                            strlen(separator + 1), &value) != JAPIC_OK) {
        return -1;
    }
    if (japic_set_property(env, object, entry, key_size, value) != JAPIC_OK) {
        return -1;
    }
    return 0;
}

static JSValue japic_env_get(JSContext *context, JSValueConst this_value,
                             int argc, JSValueConst *argv)
{
    japic_env_t *env = (japic_env_t *)JS_GetContextOpaque(context);
    japic_handle_scope_t *scope = NULL;
    japic_handle_t object;
    JSValue result;
    (void)this_value;
    (void)argc;
    (void)argv;

    if (env == NULL || japic_begin_scope(env, &scope) != JAPIC_OK) {
        return JS_ThrowInternalError(context, "japic environment is unavailable");
    }
    if (japic_create_object(env, &object) != JAPIC_OK) {
        japic_end_scope(env, scope);
        return JS_ThrowInternalError(context, "unable to create environment object");
    }

#if defined(_WIN32)
    {
        LPCH block = GetEnvironmentStringsA();
        LPCH cursor;
        if (block == NULL) {
            japic_end_scope(env, scope);
            return JS_ThrowInternalError(context, "GetEnvironmentStrings failed");
        }
        for (cursor = block; *cursor != '\0'; cursor += strlen(cursor) + 1) {
            if (add_environment_entry(env, object, cursor) < 0) {
                FreeEnvironmentStringsA(block);
                japic_end_scope(env, scope);
                return JS_EXCEPTION;
            }
        }
        FreeEnvironmentStringsA(block);
    }
#else
    {
        char **entry;
        for (entry = environ; entry != NULL && *entry != NULL; ++entry) {
            if (add_environment_entry(env, object, *entry) < 0) {
                japic_end_scope(env, scope);
                return JS_EXCEPTION;
            }
        }
    }
#endif
    result = japic_quickjs_handle_value(env, object);
    japic_end_scope(env, scope);
    return result;
}

static int japic_env_module_init(JSContext *context, JSModuleDef *module)
{
    JSValue function = JS_NewCFunction(context, japic_env_get, "getEnv", 0);
    if (JS_IsException(function)) {
        return -1;
    }
    return JS_SetModuleExport(context, module, "getEnv", function);
}

JSModuleDef *japic_env_module_create(JSContext *context,
                                     const char *module_name)
{
    JSModuleDef *module = JS_NewCModule(context, module_name,
                                        japic_env_module_init);
    if (module == NULL || JS_AddModuleExport(context, module, "getEnv") < 0) {
        return NULL;
    }
    return module;
}
