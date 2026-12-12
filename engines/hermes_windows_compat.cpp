#if defined(_WIN32) && !defined(_MSC_VER)

#include <windows.h>
#include "llvh/Support/Atomic.h"

namespace llvh {
namespace sys {

void MemoryFence()
{
    ::MemoryBarrier();
}

cas_flag CompareAndSwap(volatile cas_flag *ptr, cas_flag new_value,
                        cas_flag old_value)
{
    return static_cast<cas_flag>(::InterlockedCompareExchange(
        reinterpret_cast<volatile LONG *>(ptr), static_cast<LONG>(new_value),
        static_cast<LONG>(old_value)));
}

} // namespace sys
} // namespace llvh

#endif
