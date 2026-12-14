#include "japic_espruino.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

static japic_status_t callback(japic_env_t *env, japic_handle_t,
                               const japic_handle_t *, size_t,
                               japic_handle_t *result, void *)
{
    static const uint8_t text[] = "callback-result";
    return japic_create_string(env, text, sizeof(text) - 1u, result);
}

int main()
{
    japic_espruino_t engine;
    uint8_t *result = nullptr;
    size_t result_size = 0;
    const char script[] = "1 + 1";

    if (japic_espruino_init(&engine) != JAPIC_OK)
        return 1;
    const japic_status_t status = japic_espruino_eval(
        &engine, JAPIC_INVALID_HANDLE, script, sizeof(script) - 1u,
        &result, &result_size);
    const bool ok = status == JAPIC_OK && result_size == 1u &&
                    result != nullptr && result[0] == '2';
    std::printf("Espruino eval: %s\n", ok ? "PASS" : "FAIL");
    std::free(result);

    japic_handle_t object = JAPIC_INVALID_HANDLE;
    japic_property_def_t definition = {
        "callback", sizeof("callback") - 1u, callback, nullptr};
    const auto callback_status = japic_create_object(&engine.env, &object);
    const auto define_status = callback_status == JAPIC_OK
                                   ? japic_define_properties(
                                         &engine.env, object, &definition, 1u)
                                   : callback_status;
    japic_handle_t function = JAPIC_INVALID_HANDLE;
    const auto get_property_status =
        define_status == JAPIC_OK
            ? japic_espruino_get_property(&engine, object, "callback",
                                          sizeof("callback") - 1u, &function)
            : define_status;
    japic_handle_t call_result = JAPIC_INVALID_HANDLE;
    const auto call_status =
        get_property_status == JAPIC_OK
            ? japic_call(&engine.env, function, object, nullptr, 0u,
                         &call_result)
            : get_property_status;
    japic_value_t call_value;
    std::memset(&call_value, 0, sizeof(call_value));
    const auto get_value_status =
        call_status == JAPIC_OK
            ? japic_get_value(&engine.env, call_result, &call_value)
            : call_status;
    const bool direct_call_ok =
        get_value_status == JAPIC_OK && call_value.type == JAPIC_VALUE_STRING &&
        call_value.as.string.size == sizeof("callback-result") - 1u &&
        std::memcmp(call_value.as.string.data, "callback-result",
                    call_value.as.string.size) == 0;
    std::printf("Espruino japic_call: %s\n",
                direct_call_ok ? "PASS" : "FAIL");
    if (call_value.type == JAPIC_VALUE_STRING)
        std::free((void *)call_value.as.string.data);
    result = nullptr;
    result_size = 0;
    const char callback_script[] = "__japic_eval_target.callback()";
    const auto eval_callback_status =
        define_status == JAPIC_OK
            ? japic_espruino_eval(&engine, object, callback_script,
                                  sizeof(callback_script) - 1u, &result,
                                  &result_size)
            : define_status;
    const bool callback_ok =
        eval_callback_status == JAPIC_OK && result != nullptr &&
        result_size == sizeof("callback-result") - 1u &&
        std::memcmp(result, "callback-result", result_size) == 0;
    std::printf("Espruino callback: %s\n", callback_ok ? "PASS" : "FAIL");
    std::free(result);
    japic_espruino_shutdown(&engine);
    return ok && callback_ok && direct_call_ok ? 0 : 1;
}
