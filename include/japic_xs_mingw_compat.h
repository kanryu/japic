#ifndef JAPIC_XS_MINGW_COMPAT_H
#define JAPIC_XS_MINGW_COMPAT_H

#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif

#if !defined(_WIN32)
#include <dlfcn.h>
#endif

#include <stdlib.h>

#if defined(__GNUC__) || defined(__clang__)
#ifndef mxFallThrough
#define mxFallThrough __attribute__((fallthrough))
#endif
#endif

#ifndef c_abort
#define c_abort abort
#endif

#if defined(__GNUC__) && defined(_WIN32)
#include <intrin.h>

static __inline unsigned char japic_xs_bit_scan_reverse(unsigned long *index,
                                                        unsigned long mask)
{
    return _BitScanReverse(index, mask);
}

#define _BitScanReverse(index, mask) \
    japic_xs_bit_scan_reverse((unsigned long *)(index), (unsigned long)(mask))
#endif

#endif
