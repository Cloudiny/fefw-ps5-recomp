/* fefw-ps5-recomp — Win32 bcrypt.h shim backed by FreeBSD/PS5 arc4random_buf */
#ifndef FEFW_PS5_WIN32_COMPAT_BCRYPT_H
#define FEFW_PS5_WIN32_COMPAT_BCRYPT_H

#include <windows.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BCRYPT_USE_SYSTEM_PREFERRED_RNG 0x00000002u
#ifndef BCRYPT_SUCCESS
#define BCRYPT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif

static inline int32_t BCryptGenRandom(void *alg, BYTE *buf, ULONG len, ULONG flags) {
    (void)alg; (void)flags;
    if (!buf) return -1;
    arc4random_buf(buf, (size_t)len);
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif
