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

typedef struct _PSAPI_WS_WATCH_INFORMATION {
    LPVOID FaultingPc;
    LPVOID FaultingVa;
} PSAPI_WS_WATCH_INFORMATION, *PPSAPI_WS_WATCH_INFORMATION;

typedef struct _PSAPI_WS_WATCH_INFORMATION_EX {
    PSAPI_WS_WATCH_INFORMATION BasicInfo;
    ULONG_PTR FaultingThreadId;
    ULONG_PTR Flags;
} PSAPI_WS_WATCH_INFORMATION_EX, *PPSAPI_WS_WATCH_INFORMATION_EX;

typedef union _PSAPI_WORKING_SET_EX_BLOCK {
    ULONG_PTR Flags;
    struct {
        ULONG_PTR Valid : 1;
        ULONG_PTR ShareCount : 3;
        ULONG_PTR Win32Protection : 11;
        ULONG_PTR Shared : 1;
        ULONG_PTR Node : 6;
        ULONG_PTR Locked : 1;
        ULONG_PTR LargePage : 1;
        ULONG_PTR Priority : 3;
        ULONG_PTR Reserved : 5;
        ULONG_PTR SharedOriginal : 1;
        ULONG_PTR Bad : 1;
    };
} PSAPI_WORKING_SET_EX_BLOCK;

typedef struct _PSAPI_WORKING_SET_EX_INFORMATION {
    PVOID VirtualAddress;
    PSAPI_WORKING_SET_EX_BLOCK VirtualAttributes;
} PSAPI_WORKING_SET_EX_INFORMATION, *PPSAPI_WORKING_SET_EX_INFORMATION;

static inline BOOL QueryWorkingSetEx(HANDLE h, PVOID info, DWORD cb) {
    (void)h;
    if (info && cb >= sizeof(PSAPI_WORKING_SET_EX_INFORMATION)) {
        size_t n = cb / sizeof(PSAPI_WORKING_SET_EX_INFORMATION);
        PSAPI_WORKING_SET_EX_INFORMATION *arr = (PSAPI_WORKING_SET_EX_INFORMATION *)info;
        for (size_t i = 0; i < n; ++i) arr[i].VirtualAttributes.Valid = 1;
    }
    return TRUE;
}

static inline BOOL InitializeProcessForWsWatch(HANDLE h) { (void)h; return FALSE; }
static inline BOOL GetWsChangesEx(HANDLE h, PPSAPI_WS_WATCH_INFORMATION_EX info, DWORD *cb) {
    (void)h; (void)info; if (cb) *cb = 0; return FALSE;
}

#ifdef __cplusplus
}
#endif

#endif
