/* fefw-ps5-recomp — Win32 psapi.h shim for PS5 (x86_64-sie-ps5) */
#ifndef FEFW_PS5_WIN32_COMPAT_PSAPI_H
#define FEFW_PS5_WIN32_COMPAT_PSAPI_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _PROCESS_MEMORY_COUNTERS {
    DWORD cb;
    DWORD PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
} PROCESS_MEMORY_COUNTERS;

typedef struct _PROCESS_MEMORY_COUNTERS_EX {
    DWORD cb;
    DWORD PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
    SIZE_T PrivateUsage;
} PROCESS_MEMORY_COUNTERS_EX;

typedef struct _MODULEINFO {
    LPVOID lpBaseOfDll;
    DWORD SizeOfImage;
    LPVOID EntryPoint;
} MODULEINFO, *LPMODULEINFO;

static inline BOOL GetProcessMemoryInfo(HANDLE hProc, PROCESS_MEMORY_COUNTERS *pmc, DWORD cb) {
    (void)hProc;
    if (!pmc || cb < sizeof(PROCESS_MEMORY_COUNTERS)) return FALSE;
    memset(pmc, 0, cb);
    pmc->cb = cb;
    return TRUE;
}

static inline BOOL GetModuleInformation(HANDLE hProc, HMODULE hMod, LPMODULEINFO mi, DWORD cb) {
    (void)hProc; (void)hMod;
    if (!mi || cb < sizeof(MODULEINFO)) return FALSE;
    memset(mi, 0, cb);
    mi->lpBaseOfDll = (LPVOID)(uintptr_t)0x400000;
    mi->SizeOfImage = 0x10000000u;
    return TRUE;
}

static inline BOOL EnumProcessModules(HANDLE hProc, HMODULE *lphModule, DWORD cb, DWORD *lpcbNeeded) {
    (void)hProc;
    if (lpcbNeeded) *lpcbNeeded = sizeof(HMODULE);
    if (lphModule && cb >= sizeof(HMODULE)) lphModule[0] = (HMODULE)(uintptr_t)0x400000;
    return TRUE;
}

static inline DWORD GetModuleBaseNameA(HANDLE hProc, HMODULE hMod, LPSTR lpBaseName, DWORD nSize) {
    (void)hProc; (void)hMod;
    const char *name = "eboot.bin";
    if (!lpBaseName || nSize == 0) return 0;
    size_t len = strlen(name);
    if (len >= nSize) len = nSize - 1;
    memcpy(lpBaseName, name, len);
    lpBaseName[len] = '\0';
    return (DWORD)len;
}

#ifdef __cplusplus
}
#endif

#endif
