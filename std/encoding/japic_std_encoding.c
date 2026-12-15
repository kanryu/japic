#include "japic.h"

#include <stdlib.h>
#include <string.h>

static japic_status_t encoding_error(japic_env_t *env, const char *message)
{
    if (env != NULL)
        (void)japic_throw_error(env, (const uint8_t *)message, strlen(message));
    return JAPIC_ERR_ENGINE;
}

static japic_status_t get_value(japic_env_t *env, japic_handle_t handle,
                                japic_value_type_t type, const uint8_t **data,
                                size_t *size)
{
    japic_value_t value;
    if (japic_get_value(env, handle, &value) != JAPIC_OK || value.type != type ||
        value.as.string.data == NULL)
        return encoding_error(env, type == JAPIC_VALUE_STRING ?
            "encoding expects a string" : "encoding expects a Uint8Array");
    *data = value.as.string.data;
    *size = value.as.string.size;
    return JAPIC_OK;
}

static int valid_utf8(const uint8_t *data, size_t size)
{
    size_t i = 0;
    while (i < size) {
        uint8_t c = data[i++];
        size_t continuation;
        uint32_t codepoint;
        if (c <= 0x7fu) continue;
        if (c >= 0xc2u && c <= 0xdfu) { continuation = 1u; codepoint = c & 0x1fu; }
        else if (c >= 0xe0u && c <= 0xefu) { continuation = 2u; codepoint = c & 0x0fu; }
        else if (c >= 0xf0u && c <= 0xf4u) { continuation = 3u; codepoint = c & 0x07u; }
        else return 0;
        if (continuation > size - i) return 0;
        while (continuation-- != 0u) {
            if ((data[i] & 0xc0u) != 0x80u) return 0;
            codepoint = (codepoint << 6u) | (data[i++] & 0x3fu);
        }
        if ((codepoint < 0x80u && i >= 2u) ||
            (codepoint < 0x800u && i >= 3u) ||
            (codepoint > 0x10ffffu) ||
            (codepoint >= 0xd800u && codepoint <= 0xdfffu)) return 0;
    }
    return 1;
}

static japic_status_t encoding_encode(japic_env_t *env, japic_handle_t this_value,
                                       const japic_handle_t *argv, size_t argc,
                                       japic_handle_t *result, void *user_data)
{
    const uint8_t *data; size_t size;
    (void)this_value; (void)user_data;
    if (env == NULL || argv == NULL || argc != 1u || result == NULL)
        return JAPIC_ERR_INVALID_ARGUMENT;
    if (get_value(env, argv[0], JAPIC_VALUE_STRING, &data, &size) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    return japic_create_bytes(env, data, size, result);
}

static japic_status_t encoding_decode(japic_env_t *env, japic_handle_t this_value,
                                      const japic_handle_t *argv, size_t argc,
                                      japic_handle_t *result, void *user_data)
{
    const uint8_t *data; size_t size;
    (void)this_value; (void)user_data;
    if (env == NULL || argv == NULL || argc != 1u || result == NULL)
        return JAPIC_ERR_INVALID_ARGUMENT;
    if (get_value(env, argv[0], JAPIC_VALUE_BYTES, &data, &size) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    if (!valid_utf8(data, size)) return encoding_error(env, "invalid UTF-8 data");
    return japic_create_string(env, data, size, result);
}

static japic_status_t encoding_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"encode", sizeof("encode") - 1u, encoding_encode, NULL},
        {"decode", sizeof("decode") - 1u, encoding_decode, NULL}
    };
    if (env == NULL || exports == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (japic_create_object(env, exports) != JAPIC_OK) return JAPIC_ERR_OUT_OF_MEMORY;
    return japic_define_properties(env, *exports, definitions, 2u);
}

static const japic_plugin_t encoding_plugin = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_plugin_t),
    "japic-std-encoding", sizeof("japic-std-encoding") - 1u,
    encoding_initialize, NULL
};

const japic_plugin_t *japic_std_encoding_plugin(void)
{
    return &encoding_plugin;
}
