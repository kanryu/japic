#ifndef JAPIC_XS_MINGW_COMPAT_H
#define JAPIC_XS_MINGW_COMPAT_H

#if defined(__GNUC__) && defined(_WIN32)
#include <intrin.h>
#include <stdlib.h>

#ifndef mxFallThrough
#define mxFallThrough __attribute__((fallthrough))
#endif
#ifndef c_abort
#define c_abort abort
#endif

static __inline unsigned char japic_xs_bit_scan_reverse(unsigned long *index,
                                                        unsigned long mask)
{
    return _BitScanReverse(index, mask);
}

#define _BitScanReverse(index, mask) \
    japic_xs_bit_scan_reverse((unsigned long *)(index), (unsigned long)(mask))
#endif

#endif
