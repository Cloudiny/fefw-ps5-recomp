/* fefw-ps5-recomp — Win32 avrt.h stub for PS5 (thread priority handled by scePthreadSetprio) */
#ifndef FEFW_PS5_WIN32_COMPAT_AVRT_H
#define FEFW_PS5_WIN32_COMPAT_AVRT_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum _AVRT_PRIORITY {
    AVRT_PRIORITY_VERYLOW = -2,
    AVRT_PRIORITY_LOW = -1,
    AVRT_PRIORITY_NORMAL = 0,
    AVRT_PRIORITY_HIGH = 1,
    AVRT_PRIORITY_CRITICAL = 2
} AVRT_PRIORITY;

static inline BOOL AvSetMmThreadPriority(HANDLE h, AVRT_PRIORITY prio) { (void)h; (void)prio; return TRUE; }
static inline HANDLE AvSetMmThreadCharacteristicsW(LPCWSTR taskName, DWORD *taskIndex) {
    (void)taskName;
    if (taskIndex) *taskIndex = 0;
    return (HANDLE)(uintptr_t)1;
}
static inline HANDLE AvSetMmThreadCharacteristicsA(LPCSTR taskName, DWORD *taskIndex) {
    (void)taskName;
    if (taskIndex) *taskIndex = 0;
    return (HANDLE)(uintptr_t)1;
}
static inline BOOL AvRevertMmThreadCharacteristics(HANDLE h) { (void)h; return TRUE; }

#ifdef __cplusplus
}
#endif

#endif
