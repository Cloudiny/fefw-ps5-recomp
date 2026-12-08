/* fefw-ps5-recomp — Win32 intrin.h shim for PS5 Clang x86_64-sie-ps5 */
#ifndef FEFW_PS5_WIN32_COMPAT_INTRIN_H
#define FEFW_PS5_WIN32_COMPAT_INTRIN_H

#include <stdint.h>
#include <x86intrin.h>

#ifndef _ReadWriteBarrier
#define _ReadWriteBarrier() __asm__ __volatile__("" ::: "memory")
#endif
#ifndef _mm_pause
#define _mm_pause() __builtin_ia32_pause()
#endif

static inline unsigned char _BitScanForward(unsigned long *idx, unsigned long mask) {
    if (!mask) return 0;
    *idx = (unsigned long)__builtin_ctzl(mask);
    return 1;
}

static inline unsigned char _BitScanReverse(unsigned long *idx, unsigned long mask) {
    if (!mask) return 0;
    *idx = (unsigned long)(63 - __builtin_clzl(mask));
    return 1;
}

static inline unsigned char _BitScanForward64(unsigned long *idx, uint64_t mask) {
    if (!mask) return 0;
    *idx = (unsigned long)__builtin_ctzll(mask);
    return 1;
}

static inline unsigned char _BitScanReverse64(unsigned long *idx, uint64_t mask) {
    if (!mask) return 0;
    *idx = (unsigned long)(63 - __builtin_clzll(mask));
    return 1;
}

static inline void __cpuidex(int cpuInfo[4], int function_id, int subfunction_id) {
    uint32_t eax, ebx, ecx, edx;
    __asm__ __volatile__("cpuid"
                         : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                         : "a"(function_id), "c"(subfunction_id));
    cpuInfo[0] = (int)eax;
    cpuInfo[1] = (int)ebx;
    cpuInfo[2] = (int)ecx;
    cpuInfo[3] = (int)edx;
}

static inline void __cpuid(int cpuInfo[4], int function_id) {
    __cpuidex(cpuInfo, function_id, 0);
}

#endif
