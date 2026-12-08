/* fefw-ps5-recomp — Win32 dbghelp.h stub for PS5 (symbolization done offline via llvm-addr2line) */
#ifndef FEFW_PS5_WIN32_COMPAT_DBGHELP_H
#define FEFW_PS5_WIN32_COMPAT_DBGHELP_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SYMOPT_UNDNAME 0x00000002u
#define SYMOPT_DEFERRED_LOADS 0x00000004u
#define SYMOPT_LOAD_LINES 0x00000010u
#define UNDNAME_NO_ACCESS_SPECIFIERS 0x0080u
#define UNDNAME_NO_MS_KEYWORDS       0x0002u
#define UNDNAME_NO_FUNCTION_RETURNS  0x0004u
#define UNDNAME_COMPLETE             0x0000u
#define MAX_SYM_NAME 2000

typedef struct _SYMBOL_INFO {
    ULONG SizeOfStruct;
    ULONG TypeIndex;
    uint64_t Reserved[2];
    ULONG Index;
    ULONG Size;
    uint64_t ModBase;
    ULONG Flags;
    uint64_t Value;
    uint64_t Address;
    ULONG Register;
    ULONG Scope;
    ULONG Tag;
    ULONG NameLen;
    ULONG MaxNameLen;
    char Name[1];
} SYMBOL_INFO, *PSYMBOL_INFO;

typedef struct _IMAGEHLP_LINE64 {
    DWORD SizeOfStruct;
    PVOID Key;
    DWORD LineNumber;
    char *FileName;
    uint64_t Address;
} IMAGEHLP_LINE64, *PIMAGEHLP_LINE64;

static inline DWORD SymSetOptions(DWORD opts) { (void)opts; return 0; }
static inline BOOL SymInitialize(HANDLE h, LPCSTR path, BOOL inv) { (void)h; (void)path; (void)inv; return FALSE; }
static inline BOOL SymCleanup(HANDLE h) { (void)h; return TRUE; }
static inline BOOL SymFromAddr(HANDLE h, uint64_t a, uint64_t *disp, PSYMBOL_INFO si) {
    (void)h; (void)a; (void)disp; (void)si; return FALSE;
}
static inline BOOL SymGetLineFromAddr64(HANDLE h, uint64_t a, DWORD *disp, PIMAGEHLP_LINE64 ln) {
    (void)h; (void)a; (void)disp; (void)ln; return FALSE;
}

#ifdef __cplusplus
}
#endif

#endif
