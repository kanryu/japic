#include "japic_libjs.h"

#include <cstdio>
#include <cstdlib>

int main()
{
    japic_libjs_t instance {};
    auto status = japic_libjs_init(&instance);
    if (status != JAPIC_OK)
        return 1;
    uint8_t *result = nullptr;
    size_t result_size = 0;
    status = japic_libjs_eval(&instance, JAPIC_INVALID_HANDLE, "1 + 1", 5,
                              &result, &result_size);
    std::printf("eval=%d size=%zu text=%s\n", static_cast<int>(status),
                result_size, result ? reinterpret_cast<char *>(result) : "");
    std::free(result);
    japic_libjs_shutdown(&instance);
    return status == JAPIC_OK && result_size == 1 ? 0 : 1;
}
