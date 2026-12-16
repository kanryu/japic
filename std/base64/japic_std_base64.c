#include "japic.h"

#include <stdlib.h>
#include <string.h>

static const char alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static japic_status_t base64_error(japic_env_t *env, const char *message)
{
    (void)japic_throw_error(env, (const uint8_t *)message, strlen(message));
    return JAPIC_ERR_ENGINE;
}

static int value_of(char c)
{
    const char *p = strchr(alphabet, c);
    return p == NULL ? -1 : (int)(p - alphabet);
}

static japic_status_t get_string(japic_env_t *env, japic_handle_t handle,
                                 const uint8_t **data, size_t *size)
{
    japic_value_t value;
    if (japic_get_value(env, handle, &value) != JAPIC_OK ||
        value.type != JAPIC_VALUE_STRING || value.as.string.data == NULL ||
        memchr(value.as.string.data, '\0', value.as.string.size) != NULL)
        return base64_error(env, "base64 expects a NUL-free string");
    *data = value.as.string.data;
    *size = value.as.string.size;
    return JAPIC_OK;
}

static japic_status_t base64_encode(japic_env_t *env, japic_handle_t this_value,
                                    const japic_handle_t *argv, size_t argc,
                                    japic_handle_t *result, void *user_data)
{
    const uint8_t *data;
    size_t size, output_size, i, out = 0;
    uint8_t *encoded;
    (void)this_value;
    (void)user_data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL)
        return JAPIC_ERR_INVALID_ARGUMENT;
    if (get_string(env, argv[0], &data, &size) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    if (size > (SIZE_MAX - 3u) / 4u * 3u)
        return JAPIC_ERR_OUT_OF_MEMORY;
    output_size = ((size + 2u) / 3u) * 4u;
    encoded = (uint8_t *)malloc(output_size == 0 ? 1u : output_size);
    if (encoded == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    for (i = 0; i < size; i += 3u) {
        const size_t remaining = size - i;
        const uint32_t block = ((uint32_t)data[i] << 16u) |
            (remaining > 1u ? (uint32_t)data[i + 1u] << 8u : 0u) |
            (remaining > 2u ? data[i + 2u] : 0u);
        encoded[out++] = (uint8_t)alphabet[(block >> 18u) & 63u];
        encoded[out++] = (uint8_t)alphabet[(block >> 12u) & 63u];
        encoded[out++] = remaining > 1u ? (uint8_t)alphabet[(block >> 6u) & 63u] : '=';
        encoded[out++] = remaining > 2u ? (uint8_t)alphabet[block & 63u] : '=';
    }
    { japic_status_t status = japic_create_string(env, encoded, output_size, result); free(encoded); return status; }
}

static japic_status_t base64_decode(japic_env_t *env, japic_handle_t this_value,
                                    const japic_handle_t *argv, size_t argc,
                                    japic_handle_t *result, void *user_data)
{
    const uint8_t *data;
    size_t size, output_size, i, out = 0;
    uint8_t *decoded;
    (void)this_value;
    (void)user_data;
    if (env == NULL || argv == NULL || argc != 1 || result == NULL)
        return JAPIC_ERR_INVALID_ARGUMENT;
    if (get_string(env, argv[0], &data, &size) != JAPIC_OK)
        return JAPIC_ERR_ENGINE;
    if (size == 0) return japic_create_bytes(env, NULL, 0, result);
    if ((size % 4u) != 0u) return base64_error(env, "invalid base64 length");
    output_size = (size / 4u) * 3u;
    if (data[size - 1u] == '=') --output_size;
    if (size > 1u && data[size - 2u] == '=') --output_size;
    decoded = (uint8_t *)malloc(output_size == 0 ? 1u : output_size);
    if (decoded == NULL) return JAPIC_ERR_OUT_OF_MEMORY;
    for (i = 0; i < size; i += 4u) {
        const int a = value_of((char)data[i]);
        const int b = value_of((char)data[i + 1u]);
        const int c = data[i + 2u] == '=' ? 0 : value_of((char)data[i + 2u]);
        const int d = data[i + 3u] == '=' ? 0 : value_of((char)data[i + 3u]);
        const uint32_t block = ((uint32_t)(a < 0 ? 0 : a) << 18u) |
            ((uint32_t)(b < 0 ? 0 : b) << 12u) |
            ((uint32_t)c << 6u) | (uint32_t)d;
        const int last = i + 4u == size;
        if (a < 0 || b < 0 || c < 0 || d < 0 ||
            (!last && (data[i + 2u] == '=' || data[i + 3u] == '=')) ||
            (data[i + 2u] == '=' && data[i + 3u] != '=') ||
            (!last && (data[i + 2u] == '=' || data[i + 3u] == '=')) ||
            (last && data[i + 2u] == '=' && (b & 15) != 0) ||
            (last && data[i + 3u] == '=' && data[i + 2u] != '=' && (c & 3) != 0)) {
            free(decoded);
            return base64_error(env, "invalid base64 data");
        }
        if (out < output_size) decoded[out++] = (uint8_t)(block >> 16u);
        if (data[i + 2u] != '=' && out < output_size) decoded[out++] = (uint8_t)(block >> 8u);
        if (data[i + 3u] != '=' && out < output_size) decoded[out++] = (uint8_t)block;
    }
    { japic_status_t status = japic_create_bytes(env, decoded, output_size, result); free(decoded); return status; }
}

static japic_status_t base64_initialize(japic_env_t *env, japic_handle_t *exports)
{
    static const japic_property_def_t definitions[] = {
        {"encode", sizeof("encode") - 1u, base64_encode, NULL},
        {"decode", sizeof("decode") - 1u, base64_decode, NULL}
    };
    if (env == NULL || exports == NULL) return JAPIC_ERR_INVALID_ARGUMENT;
    if (japic_create_object(env, exports) != JAPIC_OK) return JAPIC_ERR_OUT_OF_MEMORY;
    return japic_define_properties(env, *exports, definitions, 2u);
}

static const japic_plugin_t base64_plugin = {
    JAPIC_ABI_VERSION, (uint32_t)sizeof(japic_plugin_t),
    "japic-std-base64", sizeof("japic-std-base64") - 1u,
    base64_initialize, NULL
};

const japic_plugin_t *japic_std_base64_plugin(void)
{
    return &base64_plugin;
}
