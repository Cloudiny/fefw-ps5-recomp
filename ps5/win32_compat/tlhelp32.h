/* fefw-ps5-recomp — Win32 tlhelp32.h stub for PS5 */
#ifndef FEFW_PS5_WIN32_COMPAT_TLHELP32_H
#define FEFW_PS5_WIN32_COMPAT_TLHELP32_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TH32CS_SNAPTHREAD 0x00000004u

typedef struct tagTHREADENTRY32 {
    DWORD dwSize;
    DWORD cntUsage;
    DWORD th32ThreadID;
    DWORD th32OwnerProcessID;
    LONG tpBasePri;
    LONG tpDeltaPri;
    DWORD dwFlags;
} THREADENTRY32, *LPTHREADENTRY32;

static inline HANDLE CreateToolhelp32Snapshot(DWORD flags, DWORD pid) {
    (void)flags; (void)pid;
    return INVALID_HANDLE_VALUE;
}
static inline BOOL Thread32First(HANDLE snap, LPTHREADENTRY32 te) { (void)snap; (void)te; return FALSE; }
static inline BOOL Thread32Next(HANDLE snap, LPTHREADENTRY32 te) { (void)snap; (void)te; return FALSE; }

#ifdef __cplusplus
}
#endif

#endif
