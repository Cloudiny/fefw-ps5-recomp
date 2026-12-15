/*
 * fefw-ps5-recomp — Win32-on-PS5 Compatibility Shim Header for Immutable Upstream nxrt
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Keeps third_party/upstream/runtime/ 100% unmodified (Golden Rule §1.1 & §19.1) by
 * providing Win32 primitives on x86_64-sie-ps5 (FreeBSD/Prospero), while true
 * OS-boundary TUs (memory, write_watch, audio_xaudio2, movie_mf, platform, eh) are
 * replaced by native ps5/ TUs.
 */
#ifndef FEFW_PS5_WIN32_COMPAT_WINDOWS_H
#define FEFW_PS5_WIN32_COMPAT_WINDOWS_H

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifdef __PROSPERO__
#include <ps5platform/kernel.h>
#ifdef __cplusplus
extern "C" {
#endif
extern int32_t sceKernelUsleep(uint32_t microseconds);
#ifdef __cplusplus
}
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef int BOOL;
typedef uint8_t BYTE;
typedef uint8_t UCHAR;
typedef char CHAR;
typedef uint16_t WORD;
typedef uint16_t USHORT;
typedef int16_t SHORT;
typedef uint32_t DWORD;
typedef uint32_t UINT;
typedef uint32_t UINT32;
typedef int32_t INT;
typedef int32_t INT32;
typedef int32_t LONG;
typedef uint32_t ULONG;
typedef int64_t LONGLONG;
typedef uint64_t ULONGLONG;
typedef uint64_t DWORD64;
typedef uint64_t ULONG64;
typedef uint64_t UINT64;
typedef int64_t INT64;
typedef uintptr_t ULONG_PTR;
typedef uintptr_t DWORD_PTR;
typedef uintptr_t UINT_PTR;
typedef intptr_t LONG_PTR;
typedef intptr_t INT_PTR;
typedef size_t SIZE_T;
typedef void *HANDLE;
typedef void *PVOID;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef void *HMODULE;
typedef void *HINSTANCE;
typedef void *HWND;
typedef void *HDC;
typedef void *HICON;
typedef void *HKEY;
typedef LONG LSTATUS;
typedef LONG NTSTATUS;
typedef WORD LANGID;
typedef char *LPSTR;
typedef char *LPCH;
typedef const char *LPCSTR;
typedef wchar_t WCHAR;
typedef WCHAR *LPWSTR;
typedef const WCHAR *LPCWSTR;
typedef int32_t HRESULT;
typedef uint64_t KAFFINITY;

#ifndef WINAPI
#define WINAPI
#endif
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef INFINITE
#define INFINITE 0xFFFFFFFFu
#endif
#ifndef INVALID_HANDLE_VALUE
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#endif
#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
#endif
#ifndef MAX_PATH
#define MAX_PATH 260
#endif

#define WAIT_OBJECT_0  0x00000000u
#define WAIT_ABANDONED 0x00000080u
#define WAIT_TIMEOUT   0x00000102u
#define WAIT_FAILED    0xFFFFFFFFu

#define ERROR_SUCCESS           0u
#define ERROR_FILE_NOT_FOUND    2u
#define ERROR_PATH_NOT_FOUND    3u
#define ERROR_ACCESS_DENIED     5u
#define ERROR_INVALID_HANDLE    6u
#define ERROR_NOT_ENOUGH_MEMORY 8u
#define ERROR_NO_MORE_FILES     18u
#define ERROR_SHARING_VIOLATION 32u
#define ERROR_LOCK_VIOLATION    33u
#define ERROR_HANDLE_EOF        38u
#ifndef HIWORD
#define HIWORD(l) ((WORD)(((DWORD_PTR)(l) >> 16) & 0xFFFFu))
#endif
#ifndef LOWORD
#define LOWORD(l) ((WORD)((DWORD_PTR)(l) & 0xFFFFu))
#endif
#define ERROR_FILE_EXISTS       80u
#define ERROR_INVALID_PARAMETER 87u
#define ERROR_INSUFFICIENT_BUFFER 122u
#define ERROR_ALREADY_EXISTS    183u
#define ERROR_NO_MORE_ITEMS     259u
#define ERROR_COMMITMENT_MINIMUM 1454u
#define ERROR_COMMITMENT_LIMIT  1455u
#define ERROR_TIMEOUT           1460u
#define CREATE_SUSPENDED        0x00000004u
#define STD_INPUT_HANDLE        ((DWORD)-10)
#define STD_OUTPUT_HANDLE       ((DWORD)-11)
#define STD_ERROR_HANDLE        ((DWORD)-12)
#define THREAD_SET_INFORMATION  0x0020u
#define THREAD_PRIORITY_ERROR_RETURN 0x7FFFFFFF
#define UNW_FLAG_NHANDLER       0x0u
#define EXCEPTION_SINGLE_STEP   0x80000004u
#define EXCEPTION_BREAKPOINT    0x80000003u
#define SUBLANG_ENGLISH_CAN     0x04u
#define SUBLANG_ENGLISH_AUS     0x03u
#define SUBLANG_SPANISH_MODERN  0x03u
#define SUBLANG_SPANISH         0x01u
#define SUBLANG_FRENCH          0x01u
#define SUBLANG_GERMAN          0x01u
#define SUBLANG_ITALIAN         0x01u
#define SUBLANG_DUTCH           0x01u
#define SUBLANG_PORTUGUESE      0x02u
#define SUBLANG_RUSSIAN         0x01u
#define SUBLANG_KOREAN          0x01u
#define SUBLANG_JAPANESE_JAPAN  0x01u

#define CP_UTF8 65001u
#define CP_ACP  0u
#define WC_ERR_INVALID_CHARS 0x00000080u
#define MB_ERR_INVALID_CHARS 0x00000008u

#define PRIMARYLANGID(lgid) ((WORD)((lgid) & 0x3FFu))
#define SUBLANGID(lgid)     ((WORD)((lgid) >> 10))
#define LANG_JAPANESE   0x11u
#define LANG_ENGLISH    0x09u
#define LANG_FRENCH     0x0Cu
#define LANG_GERMAN     0x07u
#define LANG_ITALIAN    0x10u
#define LANG_SPANISH    0x0Au
#define LANG_CHINESE    0x04u
#define LANG_KOREAN     0x12u
#define LANG_DUTCH      0x13u
#define LANG_PORTUGUESE 0x16u
#define LANG_RUSSIAN    0x19u
#define SUBLANG_ENGLISH_US 0x01u
#define SUBLANG_ENGLISH_UK 0x02u
#define SUBLANG_SPANISH_MEXICAN 0x02u
#define SUBLANG_CHINESE_SIMPLIFIED 0x02u
#define SUBLANG_CHINESE_TRADITIONAL 0x01u
#define SUBLANG_CHINESE_HONGKONG 0x03u
#define SUBLANG_CHINESE_MACAU    0x05u
#define SUBLANG_FRENCH_CANADIAN 0x03u
#define SUBLANG_PORTUGUESE_BRAZILIAN 0x01u
#define FILE_ATTRIBUTE_REPARSE_POINT 0x00000400u
#define LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR 0x00000100u
#define LOAD_LIBRARY_SEARCH_DEFAULT_DIRS 0x00001000u
#define LOAD_LIBRARY_SEARCH_SYSTEM32     0x00000800u
#define GR_GDIOBJECTS   0u
#define GR_USEROBJECTS  1u
#define MB_OK           0x00000000u
#define MB_ICONERROR    0x00000010u
#define IMAGE_DOS_SIGNATURE 0x5A4Du
#define IMAGE_NT_SIGNATURE  0x00004550u
#define HIGH_PRIORITY_CLASS 0x00000080u
#define ABOVE_NORMAL_PRIORITY_CLASS 0x00008000u
#define NORMAL_PRIORITY_CLASS 0x00000020u
#define TIME_ZONE_ID_UNKNOWN  0u
#define TIME_ZONE_ID_STANDARD 1u
#define TIME_ZONE_ID_DAYLIGHT 2u
#define TIME_ZONE_ID_INVALID  0xFFFFFFFFu
#define STACK_SIZE_PARAM_IS_A_RESERVATION 0x00010000u

#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS        0x00000004u
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT  0x00000002u
#define DUPLICATE_SAME_ACCESS                         0x00000002u

#define HKEY_LOCAL_MACHINE ((HKEY)(uintptr_t)0x80000002u)
#define HKEY_CURRENT_USER  ((HKEY)(uintptr_t)0x80000001u)
#define KEY_READ           0x20019u
#define RRF_RT_REG_SZ      0x00000002u
#define RRF_RT_REG_DWORD   0x00000010u

/* Memory constants */
#define MEM_COMMIT      0x00001000u
#define MEM_RESERVE     0x00002000u
#define MEM_DECOMMIT    0x00004000u
#define MEM_RELEASE     0x00008000u
#define MEM_FREE        0x00010000u
#define MEM_PRIVATE     0x00020000u
#define MEM_MAPPED      0x00040000u
#define MEM_IMAGE       0x01000000u
#define MEM_TOP_DOWN    0x00100000u
#define MEM_WRITE_WATCH 0x00200000u

#define PAGE_NOACCESS          0x01u
#define PAGE_READONLY          0x02u
#define PAGE_READWRITE         0x04u
#define PAGE_WRITECOPY         0x08u
#define PAGE_EXECUTE           0x10u
#define PAGE_EXECUTE_READ      0x20u
#define PAGE_EXECUTE_READWRITE 0x40u
#define PAGE_EXECUTE_WRITECOPY 0x80u
#define PAGE_GUARD             0x100u

#define SEC_RESERVE 0x04000000u
#define SEC_COMMIT  0x08000000u

/* Exception / signal constants */
#define EXCEPTION_NONCONTINUABLE      0x1u
#define EXCEPTION_ACCESS_VIOLATION    0xC0000005u
#define EXCEPTION_ILLEGAL_INSTRUCTION 0xC000001Du
#define EXCEPTION_INT_DIVIDE_BY_ZERO  0xC0000094u
#define EXCEPTION_STACK_OVERFLOW      0xC00000FDu
#define EXCEPTION_CONTINUE_EXECUTION  (-1)
#define EXCEPTION_CONTINUE_SEARCH     0
#define EXCEPTION_EXECUTE_HANDLER     1

/* Thread priorities */
#define THREAD_PRIORITY_IDLE          (-15)
#define THREAD_PRIORITY_LOWEST        (-2)
#define THREAD_PRIORITY_BELOW_NORMAL  (-1)
#define THREAD_PRIORITY_NORMAL        0
#define THREAD_PRIORITY_ABOVE_NORMAL  1
#define THREAD_PRIORITY_HIGHEST       2
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define THREAD_MODE_BACKGROUND_BEGIN  0x00010000
#define THREAD_MODE_BACKGROUND_END    0x00020000

#define PROCESS_QUERY_INFORMATION         0x0400u
#define PROCESS_QUERY_LIMITED_INFORMATION 0x1000u
#define THREAD_ALL_ACCESS                 0x001FFFFFu
#define THREAD_SUSPEND_RESUME             0x0002u
#define THREAD_GET_CONTEXT                0x0008u
#define THREAD_QUERY_INFORMATION          0x0040u
#define THREAD_QUERY_LIMITED_INFORMATION  0x0800u
#define IO_REPARSE_TAG_SYMLINK            0xA000000Cu
#define IO_REPARSE_TAG_MOUNT_POINT        0xA0000003u
#define CONTEXT_CONTROL                   0x00100001u
#define CONTEXT_INTEGER                   0x00100002u
#define CONTEXT_FULL                      0x0010000Bu

#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002u
#define TIMER_ALL_ACCESS                      0x001F0003u
#define CONDITION_VARIABLE_LOCKMODE_SHARED    0x1u

/* File flags */
#define GENERIC_READ          0x80000000u
#define GENERIC_WRITE         0x40000000u
#define SYNCHRONIZE           0x00100000u
#define QS_SENDMESSAGE        0x0040u
#define QS_ALLINPUT           0x04FFu
#define FILE_SHARE_READ       0x00000001u
#define FILE_SHARE_WRITE      0x00000002u
#define FILE_SHARE_DELETE     0x00000004u
#define CREATE_NEW            1u
#define CREATE_ALWAYS         2u
#define OPEN_EXISTING         3u
#define OPEN_ALWAYS           4u
#define TRUNCATE_EXISTING     5u
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010u
#define FILE_ATTRIBUTE_NORMAL    0x00000080u
#define FILE_FLAG_OVERLAPPED        0x40000000u
#define FILE_FLAG_SEQUENTIAL_SCAN   0x08000000u
#define FILE_FLAG_RANDOM_ACCESS     0x10000000u
#define FILE_FLAG_WRITE_THROUGH     0x80000000u
#define FILE_BEGIN            0u
#define FILE_CURRENT          1u
#define FILE_END              2u
#define MOVEFILE_REPLACE_EXISTING 0x1u
#define MOVEFILE_WRITE_THROUGH    0x8u

typedef union _LARGE_INTEGER {
    struct {
        DWORD LowPart;
        LONG HighPart;
    };
    LONGLONG QuadPart;
} LARGE_INTEGER;

typedef union _ULARGE_INTEGER {
    struct {
        DWORD LowPart;
        DWORD HighPart;
    };
    ULONGLONG QuadPart;
} ULARGE_INTEGER;

typedef struct _GUID {
    DWORD Data1;
    WORD Data2;
    WORD Data3;
    BYTE Data4[8];
} GUID;

typedef struct _OSVERSIONINFOW {
    DWORD dwOSVersionInfoSize;
    DWORD dwMajorVersion;
    DWORD dwMinorVersion;
    DWORD dwBuildNumber;
    DWORD dwPlatformId;
    WCHAR szCSDVersion[128];
} OSVERSIONINFOW, *LPOSVERSIONINFOW;

typedef struct _IMAGE_DOS_HEADER {
    WORD e_magic;
    WORD e_cblp;
    WORD e_cp;
    WORD e_crlc;
    WORD e_cparhdr;
    WORD e_minalloc;
    WORD e_maxalloc;
    WORD e_ss;
    WORD e_sp;
    WORD e_csum;
    WORD e_ip;
    WORD e_cs;
    WORD e_lfarlc;
    WORD e_ovno;
    WORD e_res[4];
    WORD e_oemid;
    WORD e_oeminfo;
    WORD e_res2[10];
    LONG e_lfanew;
} IMAGE_DOS_HEADER, *PIMAGE_DOS_HEADER;

typedef struct _IMAGE_FILE_HEADER {
    WORD Machine, NumberOfSections;
    DWORD TimeDateStamp, PointerToSymbolTable, NumberOfSymbols;
    WORD SizeOfOptionalHeader, Characteristics;
} IMAGE_FILE_HEADER;

typedef struct _IMAGE_OPTIONAL_HEADER64 {
    WORD Magic;
    BYTE MajorLinkerVersion, MinorLinkerVersion;
    DWORD SizeOfCode, SizeOfInitializedData, SizeOfUninitializedData, AddressOfEntryPoint, BaseOfCode;
    ULONGLONG ImageBase;
    DWORD SectionAlignment, FileAlignment;
    WORD MajorOSVersion, MinorOSVersion, MajorImageVersion, MinorImageVersion, MajorSubsysVersion, MinorSubsysVersion;
    DWORD Win32VersionValue, SizeOfImage, SizeOfHeaders, CheckSum;
} IMAGE_OPTIONAL_HEADER64;

typedef struct _IMAGE_NT_HEADERS64 {
    DWORD Signature;
    IMAGE_FILE_HEADER FileHeader;
    IMAGE_OPTIONAL_HEADER64 OptionalHeader;
} IMAGE_NT_HEADERS64, IMAGE_NT_HEADERS, *PIMAGE_NT_HEADERS;

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

typedef struct _SYSTEMTIME {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME;

typedef struct _MEMORY_BASIC_INFORMATION {
    PVOID BaseAddress;
    PVOID AllocationBase;
    DWORD AllocationProtect;
    WORD PartitionId;
    SIZE_T RegionSize;
    DWORD State;
    DWORD Protect;
    DWORD Type;
} MEMORY_BASIC_INFORMATION, *PMEMORY_BASIC_INFORMATION;

typedef struct _SYSTEM_INFO {
    DWORD dwOemId;
    DWORD dwPageSize;
    LPVOID lpMinimumApplicationAddress;
    LPVOID lpMaximumApplicationAddress;
    DWORD_PTR dwActiveProcessorMask;
    DWORD dwNumberOfProcessors;
    DWORD dwProcessorType;
    DWORD dwAllocationGranularity;
    WORD wProcessorLevel;
    WORD wProcessorRevision;
} SYSTEM_INFO, *LPSYSTEM_INFO;

typedef struct _MEMORYSTATUSEX {
    DWORD dwLength;
    DWORD dwMemoryLoad;
    DWORD64 ullTotalPhys;
    DWORD64 ullAvailPhys;
    DWORD64 ullTotalPageFile;
    DWORD64 ullAvailPageFile;
    DWORD64 ullTotalVirtual;
    DWORD64 ullAvailVirtual;
    DWORD64 ullAvailExtendedVirtual;
} MEMORYSTATUSEX, *LPMEMORYSTATUSEX;

typedef enum _LOGICAL_PROCESSOR_RELATIONSHIP {
    RelationProcessorCore = 0,
    RelationNumaNode = 1,
    RelationCache = 2,
    RelationProcessorPackage = 3,
    RelationGroup = 4,
    RelationAll = 0xffff
} LOGICAL_PROCESSOR_RELATIONSHIP;

typedef struct _GROUP_AFFINITY {
    KAFFINITY Mask;
    WORD Group;
    WORD Reserved[3];
} GROUP_AFFINITY;

typedef struct _PROCESSOR_RELATIONSHIP {
    BYTE Flags;
    BYTE EfficiencyClass;
    BYTE Reserved[20];
    WORD GroupCount;
    GROUP_AFFINITY GroupMask[1];
} PROCESSOR_RELATIONSHIP;

typedef enum _PROCESSOR_CACHE_TYPE {
    CacheUnified = 0,
    CacheInstruction = 1,
    CacheData = 2,
    CacheTrace = 3
} PROCESSOR_CACHE_TYPE;

typedef struct _CACHE_RELATIONSHIP {
    BYTE Level;
    BYTE Associativity;
    WORD LineSize;
    DWORD CacheSize;
    PROCESSOR_CACHE_TYPE Type;
    BYTE Reserved[18];
    WORD GroupCount;
    GROUP_AFFINITY GroupMask;
} CACHE_RELATIONSHIP;

typedef struct _SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX {
    LOGICAL_PROCESSOR_RELATIONSHIP Relationship;
    DWORD Size;
    union {
        PROCESSOR_RELATIONSHIP Processor;
        CACHE_RELATIONSHIP Cache;
    };
} SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX, *PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX;

typedef struct _RUNTIME_FUNCTION {
    DWORD BeginAddress;
    DWORD EndAddress;
    DWORD UnwindData;
} RUNTIME_FUNCTION, *PRUNTIME_FUNCTION;

typedef struct _CONTEXT {
    DWORD ContextFlags;
    DWORD64 Rax, Rcx, Rdx, Rbx, Rsp, Rbp, Rsi, Rdi;
    DWORD64 R8, R9, R10, R11, R12, R13, R14, R15;
    DWORD64 Rip;
    DWORD EFlags;
} CONTEXT, *PCONTEXT;

typedef struct _EXCEPTION_RECORD {
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    ULONG_PTR ExceptionInformation[15];
} EXCEPTION_RECORD, *PEXCEPTION_RECORD;

typedef struct _EXCEPTION_POINTERS {
    PEXCEPTION_RECORD ExceptionRecord;
    PCONTEXT ContextRecord;
} EXCEPTION_POINTERS, *PEXCEPTION_POINTERS;

typedef LONG (WINAPI *PVECTORED_EXCEPTION_HANDLER)(PEXCEPTION_POINTERS ExceptionInfo);
typedef LONG (WINAPI *LPTOP_LEVEL_EXCEPTION_FILTER)(PEXCEPTION_POINTERS ExceptionInfo);
typedef DWORD (WINAPI *LPTHREAD_START_ROUTINE)(LPVOID lpThreadParameter);

typedef struct _OVERLAPPED {
    ULONG_PTR Internal;
    ULONG_PTR InternalHigh;
    union {
        struct { DWORD Offset; DWORD OffsetHigh; };
        PVOID Pointer;
    };
    HANDLE hEvent;
} OVERLAPPED, *LPOVERLAPPED;

typedef struct _WIN32_FILE_ATTRIBUTE_DATA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA, *LPWIN32_FILE_ATTRIBUTE_DATA;

typedef enum _GET_FILEEX_INFO_LEVELS {
    GetFileExInfoStandard = 0,
    GetFileExMaxInfoLevel = 1
} GET_FILEEX_INFO_LEVELS;

typedef struct tagMSG {
    HWND hwnd;
    UINT message;
    ULONG_PTR wParam;
    LONG_PTR lParam;
    DWORD time;
    LONG pt_x, pt_y;
} MSG, *LPMSG;

#define PM_NOREMOVE       0x0000u
#define PM_REMOVE         0x0001u
#define PM_QS_SENDMESSAGE (QS_SENDMESSAGE << 16)

typedef struct _WIN32_FIND_DATAW {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    WCHAR cFileName[MAX_PATH];
    WCHAR cAlternateFileName[14];
} WIN32_FIND_DATAW, *LPWIN32_FIND_DATAW;

/* ---- High-resolution monotonic clock (Golden Rule §6: sceKernelReadTsc) ---- */
static inline BOOL QueryPerformanceFrequency(LARGE_INTEGER *lpFrequency) {
    if (!lpFrequency) return FALSE;
#ifdef __PROSPERO__
    lpFrequency->QuadPart = (LONGLONG)sceKernelGetTscFrequency();
#else
    lpFrequency->QuadPart = 1000000000LL;
#endif
    return TRUE;
}

static inline BOOL QueryPerformanceCounter(LARGE_INTEGER *lpPerformanceCount) {
    if (!lpPerformanceCount) return FALSE;
#ifdef __PROSPERO__
    lpPerformanceCount->QuadPart = (LONGLONG)sceKernelReadTsc();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    lpPerformanceCount->QuadPart = (LONGLONG)ts.tv_sec * 1000000000LL + (LONGLONG)ts.tv_nsec;
#endif
    return TRUE;
}

static inline ULONGLONG GetTickCount64(void) {
    LARGE_INTEGER freq, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return freq.QuadPart > 0 ? (ULONGLONG)((now.QuadPart * 1000LL) / freq.QuadPart) : 0;
}

static inline DWORD GetTickCount(void) {
    return (DWORD)GetTickCount64();
}

static inline void GetSystemTimeAsFileTime(FILETIME *ft) {
    if (!ft) return;
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    uint64_t t = ((uint64_t)ts.tv_sec + 11644473600ULL) * 10000000ULL + (uint64_t)(ts.tv_nsec / 100);
    ft->dwLowDateTime = (DWORD)(t & 0xFFFFFFFFu);
    ft->dwHighDateTime = (DWORD)(t >> 32);
}

static inline void GetSystemTime(SYSTEMTIME *st) {
    if (!st) return;
    time_t now = time(NULL);
    struct tm tm_utc;
    gmtime_r(&now, &tm_utc);
    st->wYear = (WORD)(tm_utc.tm_year + 1900);
    st->wMonth = (WORD)(tm_utc.tm_mon + 1);
    st->wDayOfWeek = (WORD)tm_utc.tm_wday;
    st->wDay = (WORD)tm_utc.tm_mday;
    st->wHour = (WORD)tm_utc.tm_hour;
    st->wMinute = (WORD)tm_utc.tm_min;
    st->wSecond = (WORD)tm_utc.tm_sec;
    st->wMilliseconds = 0;
}

static inline void GetLocalTime(SYSTEMTIME *st) {
    GetSystemTime(st);
}

/* ---- Process / Thread / System Info ---- */
static inline HANDLE GetCurrentProcess(void) { return (HANDLE)(uintptr_t)0xFFFFFFFFFFFFFFFFULL; }
static inline HANDLE GetCurrentThread(void)  { return (HANDLE)(uintptr_t)pthread_self(); }
static inline DWORD GetCurrentProcessId(void) { return (DWORD)getpid(); }
static inline DWORD GetCurrentThreadId(void) { return (DWORD)(uintptr_t)pthread_self(); }
static inline DWORD GetCurrentProcessorNumber(void) { return 0; }

static inline void GetSystemInfo(LPSYSTEM_INFO si) {
    if (!si) return;
    memset(si, 0, sizeof(*si));
    si->dwPageSize = 4096;
    si->dwAllocationGranularity = 65536;
    si->dwNumberOfProcessors = 8;
    si->dwActiveProcessorMask = 0xFF;
}

static inline BOOL GlobalMemoryStatusEx(LPMEMORYSTATUSEX ms) {
    if (!ms || ms->dwLength < sizeof(MEMORYSTATUSEX)) return FALSE;
    uint64_t total = 12ULL << 30;
    ms->dwMemoryLoad = 25;
    ms->ullTotalPhys = total;
    ms->ullAvailPhys = 10ULL << 30;
    ms->ullTotalPageFile = total;
    ms->ullAvailPageFile = 10ULL << 30;
    ms->ullTotalVirtual = 128ULL << 30;
    ms->ullAvailVirtual = 100ULL << 30;
    ms->ullAvailExtendedVirtual = 0;
    return TRUE;
}

static inline BOOL GetLogicalProcessorInformationEx(
    LOGICAL_PROCESSOR_RELATIONSHIP rel,
    PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX buf,
    DWORD *len
) {
    (void)rel; (void)buf;
    if (len) *len = 0;
    errno = EINVAL;
    return FALSE;
}

static inline void Sleep(DWORD dwMilliseconds) {
    if (dwMilliseconds == 0) {
        sched_yield();
        return;
    }
#ifdef __PROSPERO__
    sceKernelUsleep((uint32_t)dwMilliseconds * 1000u);
#else
    usleep((useconds_t)dwMilliseconds * 1000u);
#endif
}

static inline BOOL SwitchToThread(void) { sched_yield(); return TRUE; }

static inline void YieldProcessor(void) {
#if defined(__x86_64__) || defined(__i386__)
    __asm__ __volatile__("pause" ::: "memory");
#endif
}

static inline DWORD GetLastError(void) { return (DWORD)errno; }
static inline void SetLastError(DWORD err) { errno = (int)err; }
static inline void OutputDebugStringA(LPCSTR s) { if (s) fputs(s, stderr); }

static inline BOOL SetThreadPriority(HANDLE h, int prio) { (void)h; (void)prio; return TRUE; }
static inline DWORD_PTR SetThreadAffinityMask(HANDLE h, DWORD_PTR mask) { (void)h; return mask ? mask : 1; }
static inline HRESULT SetThreadDescription(HANDLE h, LPCWSTR desc) { (void)h; (void)desc; return 0; }
/* Thread power throttling - a Windows-only scheduler hint (stops the OS clocking decoder
   threads down on hybrid/laptop CPUs). No-op on PS5: the kernel manages thread power and
   the runtime's --wrap pthread hooks already intercept decoder threads. These stubs exist
   only so the runtime's movie/AV1 decoder (media/movie_vdec.cpp under NXRT_HAVE_DAV1D)
   compiles on PS5; upstream stays unmodified. */
#define THREAD_POWER_THROTTLING_CURRENT_VERSION 2u
#define THREAD_POWER_THROTTLING_EXECUTION_SPEED 0x00000004u
#define ThreadPowerThrottling 3
typedef struct _THREAD_POWER_THROTTLING_STATE {
    DWORD Version;
    DWORD ControlMask;
    DWORD StateMask;
} THREAD_POWER_THROTTLING_STATE;
static inline BOOL SetThreadInformation(HANDLE h, int infoClass, void* pInfo, DWORD cb) {
    (void)h; (void)infoClass; (void)pInfo; (void)cb; return TRUE;
}
static inline BOOL GetProcessAffinityMask(HANDLE h, DWORD_PTR *pm, DWORD_PTR *sm) {
    (void)h;
    if (pm) *pm = 0xFF;
    if (sm) *sm = 0xFF;
    return TRUE;
}
static inline BOOL SetPriorityClass(HANDLE h, DWORD cls) { (void)h; (void)cls; return TRUE; }
static inline DWORD GetPriorityClass(HANDLE h) { (void)h; return NORMAL_PRIORITY_CLASS; }
static inline void _w32_norm_path(const char *in, char *out, size_t cap) {
    if (!out || cap == 0) return;
    if (!in) { out[0] = '\0'; return; }
    /* Strip Windows extended-length prefix \\?\ if present */
    if (in[0] == '\\' && in[1] == '\\' && in[2] == '?' && in[3] == '\\') in += 4;
    size_t i = 0;
    while (in[i] && i + 1 < cap) {
        out[i] = (in[i] == '\\') ? '/' : in[i];
        ++i;
    }
    out[i] = '\0';
}
static inline size_t _w32_utf8_decode_one(const unsigned char *s, size_t len, uint32_t *out_cp) {
    if (len == 0) { *out_cp = 0; return 0; }
    unsigned char b0 = s[0];
    if (b0 < 0x80u) { *out_cp = b0; return 1; }
    if ((b0 & 0xE0u) == 0xC0u && len >= 2 && (s[1] & 0xC0u) == 0x80u) {
        uint32_t cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(s[1] & 0x3Fu);
        if (cp >= 0x80u) { *out_cp = cp; return 2; }
    } else if ((b0 & 0xF0u) == 0xE0u && len >= 3 && (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u) {
        uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6) | (uint32_t)(s[2] & 0x3Fu);
        if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) { *out_cp = cp; return 3; }
    } else if ((b0 & 0xF8u) == 0xF0u && len >= 4 && (s[1] & 0xC0u) == 0x80u && (s[2] & 0xC0u) == 0x80u && (s[3] & 0xC0u) == 0x80u) {
        uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18) | ((uint32_t)(s[1] & 0x3Fu) << 12) | ((uint32_t)(s[2] & 0x3Fu) << 6) | (uint32_t)(s[3] & 0x3Fu);
        if (cp >= 0x10000u && cp <= 0x10FFFFu) { *out_cp = cp; return 4; }
    }
    *out_cp = 0xFFFDu;
    return 1;
}
static inline size_t _w32_utf8_encode_one(uint32_t cp, char *dst, size_t rem) {
    if (cp < 0x80u) {
        if (dst && rem >= 1) dst[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800u) {
        if (dst && rem >= 2) {
            dst[0] = (char)(0xC0u | (cp >> 6));
            dst[1] = (char)(0x80u | (cp & 0x3Fu));
        }
        return 2;
    }
    if (cp < 0x10000u) {
        if (dst && rem >= 3) {
            dst[0] = (char)(0xE0u | (cp >> 12));
            dst[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
            dst[2] = (char)(0x80u | (cp & 0x3Fu));
        }
        return 3;
    }
    if (cp <= 0x10FFFFu) {
        if (dst && rem >= 4) {
            dst[0] = (char)(0xF0u | (cp >> 18));
            dst[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
            dst[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
            dst[3] = (char)(0x80u | (cp & 0x3Fu));
        }
        return 4;
    }
    if (dst && rem >= 3) { dst[0] = (char)0xEFu; dst[1] = (char)0xBFu; dst[2] = (char)0xBDu; }
    return 3;
}
static inline size_t _w32_wide_to_utf8_core(LPCWSTR src, size_t n, char *dst, size_t cap, int norm_slashes) {
    size_t i = 0, out_n = 0;
    while (i < n) {
        uint32_t cp = (uint32_t)src[i++];
        if (sizeof(WCHAR) == 2 && cp >= 0xD800u && cp <= 0xDBFFu && i < n) {
            uint32_t lo = (uint32_t)src[i];
            if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                cp = 0x10000u + (((cp - 0xD800u) << 10) | (lo - 0xDC00u));
                ++i;
            }
        }
        if (norm_slashes && cp == '\\') cp = '/';
        char tmp[4];
        size_t need = _w32_utf8_encode_one(cp, tmp, sizeof(tmp));
        if (dst) {
            if (out_n + need > cap) break;
            memcpy(dst + out_n, tmp, need);
        }
        out_n += need;
    }
    return out_n;
}
static inline size_t _w32_utf8_to_wide_core(LPCSTR src, size_t n, LPWSTR dst, size_t cap) {
    const unsigned char *s = (const unsigned char *)src;
    size_t i = 0, out_n = 0;
    while (i < n) {
        uint32_t cp = 0;
        size_t adv = _w32_utf8_decode_one(s + i, n - i, &cp);
        i += adv ? adv : 1;
        if (sizeof(WCHAR) == 2 && cp > 0xFFFFu) {
            uint32_t v = cp - 0x10000u;
            if (dst) {
                if (out_n + 2 > cap) break;
                dst[out_n] = (WCHAR)(0xD800u + (v >> 10));
                dst[out_n + 1] = (WCHAR)(0xDC00u + (v & 0x3FFu));
            }
            out_n += 2;
        } else {
            if (dst) {
                if (out_n + 1 > cap) break;
                dst[out_n] = (WCHAR)cp;
            }
            out_n += 1;
        }
    }
    return out_n;
}
static inline void _w32_wide_to_norm(LPCWSTR in, char *out, size_t cap) {
    if (!out || cap == 0) return;
    if (!in) { out[0] = '\0'; return; }
    if (in[0] == '\\' && in[1] == '\\' && in[2] == '?' && in[3] == '\\') in += 4;
    size_t n = 0;
    while (in[n]) ++n;
    size_t written = _w32_wide_to_utf8_core(in, n, out, cap - 1, 1);
    out[written] = '\0';
}
static inline DWORD GetFileAttributesW(LPCWSTR path) {
    if (!path) return INVALID_FILE_ATTRIBUTES;
    char pbuf[2048];
    _w32_wide_to_norm(path, pbuf, sizeof(pbuf));
    struct stat st;
    if (stat(pbuf, &st) != 0) return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
static inline BOOL SetWaitableTimerEx(HANDLE h, const LARGE_INTEGER *due, LONG period, PVOID comp, PVOID arg, PVOID wake, ULONG tol) {
    (void)h; (void)due; (void)period; (void)comp; (void)arg; (void)wake; (void)tol;
    return FALSE;
}
static inline BOOL WaitOnAddress(volatile void *addr, void *cmp, SIZE_T sz, DWORD ms) {
    uint64_t deadline = (ms == INFINITE) ? UINT64_MAX : (GetTickCount64() + ms);
    for (;;) {
        bool same = false;
        if (sz == 4) same = (__atomic_load_n((volatile uint32_t *)addr, __ATOMIC_ACQUIRE) == *(const uint32_t *)cmp);
        else if (sz == 8) same = (__atomic_load_n((volatile uint64_t *)addr, __ATOMIC_ACQUIRE) == *(const uint64_t *)cmp);
        else if (sz == 1) same = (__atomic_load_n((volatile uint8_t *)addr, __ATOMIC_ACQUIRE) == *(const uint8_t *)cmp);
        else if (sz == 2) same = (__atomic_load_n((volatile uint16_t *)addr, __ATOMIC_ACQUIRE) == *(const uint16_t *)cmp);
        if (!same) return TRUE;
        if (GetTickCount64() >= deadline) { errno = ERROR_TIMEOUT; return FALSE; }
        sched_yield();
    }
}
static inline void WakeByAddressSingle(PVOID addr) { (void)addr; }
static inline void WakeByAddressAll(PVOID addr) { (void)addr; }
static inline HANDLE OpenThread(DWORD acc, BOOL inh, DWORD tid) { (void)acc; (void)inh; (void)tid; return NULL; }
static inline DWORD SuspendThread(HANDLE h) { (void)h; return 0; }
static inline DWORD ResumeThread(HANDLE h) { (void)h; return 0; }
static inline BOOL GetThreadContext(HANDLE h, PCONTEXT ctx) { (void)h; if (ctx) memset(ctx, 0, sizeof(*ctx)); return FALSE; }
#define _W32_FD_TAG 0x4644000000000000ULL /* 'FD' << 48: distinguishes file handles from pthread/event handles */
static inline HANDLE _w32_make_fd_handle(int fd) {
    return (fd < 0) ? INVALID_HANDLE_VALUE : (HANDLE)(uintptr_t)(_W32_FD_TAG | (uint64_t)(uint32_t)fd);
}
static inline int _w32_handle_to_fd(HANDLE h) {
    uintptr_t u = (uintptr_t)h;
    if ((u & 0xFFFF000000000000ULL) == _W32_FD_TAG) return (int)(uint32_t)(u & 0xFFFFFFFFULL);
    if (u <= 2u) return (int)u; /* stdin/stdout/stderr from GetStdHandle */
    return -1;
}
static inline BOOL CloseHandle(HANDLE h) {
    uintptr_t u = (uintptr_t)h;
    if ((u & 0xFFFF000000000000ULL) == _W32_FD_TAG) {
        int fd = (int)(uint32_t)(u & 0xFFFFFFFFULL);
        return (fd >= 0 && close(fd) == 0) ? TRUE : FALSE;
    }
    return TRUE;
}

/* ---- VirtualAlloc / VirtualFree / VirtualProtect (host fallback; guest uses fefw_memory_ps5.cpp) ---- */
static inline int _win32_prot_to_posix(DWORD p) {
    switch (p & 0xFFu) {
        case PAGE_READONLY: return PROT_READ;
        case PAGE_READWRITE:
        case PAGE_WRITECOPY: return PROT_READ | PROT_WRITE;
        case PAGE_EXECUTE: return PROT_EXEC;
        case PAGE_EXECUTE_READ: return PROT_READ | PROT_EXEC;
        case PAGE_EXECUTE_READWRITE: return PROT_READ | PROT_WRITE | PROT_EXEC;
        default: return PROT_NONE;
    }
}

static inline LPVOID VirtualAlloc(LPVOID addr, SIZE_T size, DWORD type, DWORD prot) {
    if (size == 0) return NULL;
    const uintptr_t kPg = 16384u; /* PS5 16 KiB hardware page */
    int pp = (type & MEM_COMMIT) ? _win32_prot_to_posix(prot) : PROT_NONE;
    if (addr != NULL && (type & MEM_COMMIT) && !(type & MEM_RESERVE)) {
        uintptr_t a = (uintptr_t)addr;
        uintptr_t p0 = a & ~(kPg - 1u);
        uintptr_t p1 = (a + (uintptr_t)size + kPg - 1u) & ~(kPg - 1u);
        if (mprotect((void *)p0, (size_t)(p1 - p0), pp) == 0) return addr;
        /* Fallback if region wasn't previously reserved */
        void *p = mmap((void *)p0, (size_t)(p1 - p0), pp, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
        return (p == MAP_FAILED) ? NULL : addr;
    }
    uintptr_t a = (uintptr_t)addr;
    uintptr_t p0 = a & ~(kPg - 1u);
    size_t sz = (size_t)(((a + (uintptr_t)size + kPg - 1u) & ~(kPg - 1u)) - p0);
    void *p = mmap((void *)p0, sz, pp, MAP_PRIVATE | MAP_ANON, -1, 0);
    return (p == MAP_FAILED) ? NULL : p;
}

static inline BOOL VirtualFree(LPVOID addr, SIZE_T size, DWORD type) {
    if (!addr) return FALSE;
    const uintptr_t kPg = 16384u;
    uintptr_t a = (uintptr_t)addr;
    if (type & MEM_DECOMMIT) {
        uintptr_t p0 = (a + kPg - 1u) & ~(kPg - 1u);
        uintptr_t p1 = (a + (uintptr_t)size) & ~(kPg - 1u);
        if (p1 > p0) mprotect((void *)p0, (size_t)(p1 - p0), PROT_NONE);
        return TRUE;
    }
    uintptr_t p0 = a & ~(kPg - 1u);
    size_t sz = size ? (size_t)(((a + (uintptr_t)size + kPg - 1u) & ~(kPg - 1u)) - p0) : kPg;
    return munmap((void *)p0, sz) == 0 ? TRUE : FALSE;
}

static inline BOOL VirtualProtect(LPVOID addr, SIZE_T size, DWORD newProt, DWORD *oldProt) {
    if (oldProt) *oldProt = PAGE_READWRITE;
    if (!addr || size == 0) return TRUE;
    const uintptr_t kPg = 16384u;
    int pp = _win32_prot_to_posix(newProt);
    bool grants_write = (pp & PROT_WRITE) != 0;
    uintptr_t a = (uintptr_t)addr;
    uintptr_t p0 = grants_write ? (a & ~(kPg - 1u)) : ((a + kPg - 1u) & ~(kPg - 1u));
    uintptr_t p1 = grants_write ? ((a + (uintptr_t)size + kPg - 1u) & ~(kPg - 1u)) : ((a + (uintptr_t)size) & ~(kPg - 1u));
    if (p1 <= p0) return TRUE;
    return mprotect((void *)p0, (size_t)(p1 - p0), pp) == 0 ? TRUE : FALSE;
}

static inline SIZE_T VirtualQuery(LPCVOID addr, PMEMORY_BASIC_INFORMATION mbi, SIZE_T len) {
    if (!mbi || len < sizeof(MEMORY_BASIC_INFORMATION)) return 0;
    memset(mbi, 0, sizeof(*mbi));
    mbi->BaseAddress = (PVOID)((uintptr_t)addr & ~4095ULL);
    mbi->AllocationBase = mbi->BaseAddress;
    mbi->RegionSize = 4096;
    mbi->State = MEM_COMMIT;
    mbi->Protect = PAGE_READWRITE;
    mbi->Type = MEM_PRIVATE;
    return sizeof(MEMORY_BASIC_INFORMATION);
}

static inline void RaiseException(DWORD code, DWORD flags, DWORD nArgs, const ULONG_PTR *args) {
    (void)code; (void)flags; (void)nArgs; (void)args;
    abort();
}

static inline PVOID AddVectoredExceptionHandler(ULONG first, PVECTORED_EXCEPTION_HANDLER handler) {
    (void)first; (void)handler;
    return (PVOID)(uintptr_t)1;
}

static inline ULONG RemoveVectoredExceptionHandler(PVOID handle) { (void)handle; return 1; }
static inline LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) { (void)f; return NULL; }

/* ---- CRITICAL_SECTION ---- */
typedef struct _CRITICAL_SECTION {
    pthread_mutex_t mtx;
} CRITICAL_SECTION;

static inline void InitializeCriticalSection(CRITICAL_SECTION *cs) {
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&cs->mtx, &attr);
    pthread_mutexattr_destroy(&attr);
}
static inline void DeleteCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_destroy(&cs->mtx); }
static inline void EnterCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_lock(&cs->mtx); }
static inline BOOL TryEnterCriticalSection(CRITICAL_SECTION *cs) { return pthread_mutex_trylock(&cs->mtx) == 0 ? TRUE : FALSE; }
static inline void LeaveCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_unlock(&cs->mtx); }

/* ---- Pointer-sized SRWLOCK & CONDITION_VARIABLE (matches Windows ABI sizeof == sizeof(void*)) ---- */
typedef struct _SRWLOCK {
    void *Ptr;
} SRWLOCK;

#define SRWLOCK_INIT { NULL }

static inline pthread_rwlock_t *_win32_srw_get(SRWLOCK *lock) {
    pthread_rwlock_t *rw = (pthread_rwlock_t *)__atomic_load_n(&lock->Ptr, __ATOMIC_ACQUIRE);
    if (__builtin_expect(rw != NULL, 1)) return rw;
    pthread_rwlock_t *fresh = (pthread_rwlock_t *)malloc(sizeof(pthread_rwlock_t));
    pthread_rwlock_init(fresh, NULL);
    void *expected = NULL;
    if (__atomic_compare_exchange_n(&lock->Ptr, &expected, fresh, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        return fresh;
    }
    pthread_rwlock_destroy(fresh);
    free(fresh);
    return (pthread_rwlock_t *)expected;
}

static inline void InitializeSRWLock(SRWLOCK *lock) { __atomic_store_n(&lock->Ptr, NULL, __ATOMIC_RELEASE); }
static inline void AcquireSRWLockExclusive(SRWLOCK *lock) { pthread_rwlock_wrlock(_win32_srw_get(lock)); }
static inline void ReleaseSRWLockExclusive(SRWLOCK *lock) { pthread_rwlock_unlock(_win32_srw_get(lock)); }
static inline BOOL TryAcquireSRWLockExclusive(SRWLOCK *lock) { return pthread_rwlock_trywrlock(_win32_srw_get(lock)) == 0 ? TRUE : FALSE; }
static inline void AcquireSRWLockShared(SRWLOCK *lock) { pthread_rwlock_rdlock(_win32_srw_get(lock)); }
static inline void ReleaseSRWLockShared(SRWLOCK *lock) { pthread_rwlock_unlock(_win32_srw_get(lock)); }
static inline BOOL TryAcquireSRWLockShared(SRWLOCK *lock) { return pthread_rwlock_tryrdlock(_win32_srw_get(lock)) == 0 ? TRUE : FALSE; }

typedef struct _WIN32_CV_IMPL {
    pthread_mutex_t aux_mtx;
    pthread_cond_t cv;
} _WIN32_CV_IMPL;

typedef struct _CONDITION_VARIABLE {
    void *Ptr;
} CONDITION_VARIABLE;

#define CONDITION_VARIABLE_INIT { NULL }

static inline _WIN32_CV_IMPL *_win32_cv_get(CONDITION_VARIABLE *cv) {
    _WIN32_CV_IMPL *impl = (_WIN32_CV_IMPL *)__atomic_load_n(&cv->Ptr, __ATOMIC_ACQUIRE);
    if (__builtin_expect(impl != NULL, 1)) return impl;
    _WIN32_CV_IMPL *fresh = (_WIN32_CV_IMPL *)malloc(sizeof(_WIN32_CV_IMPL));
    pthread_mutex_init(&fresh->aux_mtx, NULL);
    pthread_cond_init(&fresh->cv, NULL);
    void *expected = NULL;
    if (__atomic_compare_exchange_n(&cv->Ptr, &expected, fresh, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        return fresh;
    }
    pthread_cond_destroy(&fresh->cv);
    pthread_mutex_destroy(&fresh->aux_mtx);
    free(fresh);
    return (_WIN32_CV_IMPL *)expected;
}

static inline void InitializeConditionVariable(CONDITION_VARIABLE *cv) { __atomic_store_n(&cv->Ptr, NULL, __ATOMIC_RELEASE); }
static inline void WakeConditionVariable(CONDITION_VARIABLE *cv) {
    _WIN32_CV_IMPL *impl = _win32_cv_get(cv);
    pthread_mutex_lock(&impl->aux_mtx);
    pthread_cond_signal(&impl->cv);
    pthread_mutex_unlock(&impl->aux_mtx);
}
static inline void WakeAllConditionVariable(CONDITION_VARIABLE *cv) {
    _WIN32_CV_IMPL *impl = _win32_cv_get(cv);
    pthread_mutex_lock(&impl->aux_mtx);
    pthread_cond_broadcast(&impl->cv);
    pthread_mutex_unlock(&impl->aux_mtx);
}

static inline BOOL SleepConditionVariableCS(CONDITION_VARIABLE *cv, CRITICAL_SECTION *cs, DWORD dwMilliseconds) {
    _WIN32_CV_IMPL *impl = _win32_cv_get(cv);
    if (dwMilliseconds == INFINITE) {
        return pthread_cond_wait(&impl->cv, &cs->mtx) == 0 ? TRUE : FALSE;
    }
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += (time_t)(dwMilliseconds / 1000u);
    ts.tv_nsec += (long)(dwMilliseconds % 1000u) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) { ts.tv_sec += 1; ts.tv_nsec -= 1000000000L; }
    int rc = pthread_cond_timedwait(&impl->cv, &cs->mtx, &ts);
    if (rc == ETIMEDOUT) { errno = ERROR_TIMEOUT; return FALSE; }
    return rc == 0 ? TRUE : FALSE;
}

static inline BOOL SleepConditionVariableSRW(CONDITION_VARIABLE *cv, SRWLOCK *srw, DWORD dwMilliseconds, ULONG flags) {
    _WIN32_CV_IMPL *impl = _win32_cv_get(cv);
    pthread_rwlock_t *rw = _win32_srw_get(srw);
    pthread_mutex_lock(&impl->aux_mtx);
    pthread_rwlock_unlock(rw);
    BOOL ok;
    if (dwMilliseconds == INFINITE) {
        ok = pthread_cond_wait(&impl->cv, &impl->aux_mtx) == 0 ? TRUE : FALSE;
    } else {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += (time_t)(dwMilliseconds / 1000u);
        ts.tv_nsec += (long)(dwMilliseconds % 1000u) * 1000000L;
        if (ts.tv_nsec >= 1000000000L) { ts.tv_sec += 1; ts.tv_nsec -= 1000000000L; }
        int rc = pthread_cond_timedwait(&impl->cv, &impl->aux_mtx, &ts);
        if (rc == ETIMEDOUT) { errno = ERROR_TIMEOUT; ok = FALSE; }
        else ok = (rc == 0) ? TRUE : FALSE;
    }
    pthread_mutex_unlock(&impl->aux_mtx);
    if (flags & CONDITION_VARIABLE_LOCKMODE_SHARED) pthread_rwlock_rdlock(rw);
    else pthread_rwlock_wrlock(rw);
    return ok;
}

/* ---- Additional Win32 Process / Module / Timer / File Helpers ---- */
static inline BOOL TerminateProcess(HANDLE h, UINT exitCode) {
    (void)h;
    void *ra = __builtin_return_address(0);
    int fd = open("/mnt/ext1/fefw-ps5/logs/ps5_exit.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        char b[128];
        int n = snprintf(b, sizeof(b), "[fefw-ps5] TerminateProcess(%u) caller=%p\n", exitCode, ra);
        if (n > 0) (void)write(fd, b, (size_t)n);
        close(fd);
    }
    _exit((int)exitCode);
    return TRUE;
}
static inline void ExitProcess(UINT exitCode) { TerminateProcess(NULL, exitCode); }
static inline BOOL DeleteFileA(LPCSTR path) {
    if (!path) return FALSE;
    char pbuf[2048];
    _w32_norm_path(path, pbuf, sizeof(pbuf));
    return unlink(pbuf) == 0 ? TRUE : FALSE;
}
static inline BOOL DeleteFileW(LPCWSTR path) {
    if (!path) return FALSE;
    char pbuf[2048];
    _w32_wide_to_norm(path, pbuf, sizeof(pbuf));
    return unlink(pbuf) == 0 ? TRUE : FALSE;
}
static inline DWORD MsgWaitForMultipleObjects(DWORD n, const HANDLE *hs, BOOL all, DWORD ms, DWORD mask) {
    (void)n; (void)hs; (void)all; (void)mask;
    if (ms && ms != INFINITE) Sleep(ms);
    return WAIT_TIMEOUT;
}
static inline DWORD GetQueueStatus(UINT flags) { (void)flags; return 0; }
static inline BOOL PeekMessageW(LPMSG msg, HWND h, UINT min, UINT max, UINT rem) {
    (void)msg; (void)h; (void)min; (void)max; (void)rem; return FALSE;
}
static inline BOOL TranslateMessage(const MSG *msg) { (void)msg; return FALSE; }
static inline LONG_PTR DispatchMessageW(const MSG *msg) { (void)msg; return 0; }
static inline BOOL GetFileAttributesExA(LPCSTR path, GET_FILEEX_INFO_LEVELS lvl, LPVOID out) {
    (void)lvl;
    if (!path || !out) return FALSE;
    char pbuf[2048];
    _w32_norm_path(path, pbuf, sizeof(pbuf));
    struct stat st;
    if (stat(pbuf, &st) != 0) return FALSE;
    WIN32_FILE_ATTRIBUTE_DATA *d = (WIN32_FILE_ATTRIBUTE_DATA *)out;
    memset(d, 0, sizeof(*d));
    d->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    d->nFileSizeLow = (DWORD)((uint64_t)st.st_size & 0xFFFFFFFFu);
    d->nFileSizeHigh = (DWORD)((uint64_t)st.st_size >> 32);
    return TRUE;
}
static inline BOOL GetFileAttributesExW(LPCWSTR path, GET_FILEEX_INFO_LEVELS lvl, LPVOID out) {
    if (!path) return FALSE;
    char pbuf[2048];
    _w32_wide_to_norm(path, pbuf, sizeof(pbuf));
    return GetFileAttributesExA(pbuf, lvl, out);
}
static inline HANDLE OpenProcess(DWORD acc, BOOL inh, DWORD pid) { (void)acc; (void)inh; (void)pid; return GetCurrentProcess(); }
typedef struct _TIME_ZONE_INFORMATION {
    LONG Bias;
    WCHAR StandardName[32];
    SYSTEMTIME StandardDate;
    LONG StandardBias;
    WCHAR DaylightName[32];
    SYSTEMTIME DaylightDate;
    LONG DaylightBias;
} TIME_ZONE_INFORMATION, *LPTIME_ZONE_INFORMATION;
static inline DWORD GetTimeZoneInformation(LPTIME_ZONE_INFORMATION tzi) {
    if (tzi) memset(tzi, 0, sizeof(*tzi));
    return 0;
}
static inline BOOL SetProcessAffinityMask(HANDLE h, DWORD_PTR mask) { (void)h; (void)mask; return TRUE; }
static inline HMODULE GetModuleHandleA(LPCSTR name) { (void)name; return (HMODULE)(uintptr_t)0x400000; }
static inline HMODULE GetModuleHandleW(LPCWSTR name) { (void)name; return (HMODULE)(uintptr_t)0x400000; }
static inline BOOL GetModuleHandleExA(DWORD fl, LPCSTR name, HMODULE *out) { (void)fl; (void)name; if (out) *out = (HMODULE)(uintptr_t)0x400000; return TRUE; }
static inline BOOL GetModuleHandleExW(DWORD fl, LPCWSTR name, HMODULE *out) { (void)fl; (void)name; if (out) *out = (HMODULE)(uintptr_t)0x400000; return TRUE; }
static inline BOOL ReadProcessMemory(HANDLE h, LPCVOID base, LPVOID buf, SIZE_T sz, SIZE_T *nread) {
    (void)h;
    if (!base || !buf) return FALSE;
    memcpy(buf, base, sz);
    if (nread) *nread = sz;
    return TRUE;
}
static inline BOOL DuplicateHandle(HANDLE sp, HANDLE sh, HANDLE tp, HANDLE *th, DWORD acc, BOOL inh, DWORD opt) {
    (void)sp; (void)tp; (void)acc; (void)inh; (void)opt;
    if (th) *th = sh;
    return TRUE;
}
static inline BOOL GetThreadTimes(HANDLE h, FILETIME *ct, FILETIME *et, FILETIME *kt, FILETIME *ut) {
    (void)h;
    if (ct) memset(ct, 0, sizeof(*ct));
    if (et) memset(et, 0, sizeof(*et));
    if (kt) memset(kt, 0, sizeof(*kt));
    if (ut) memset(ut, 0, sizeof(*ut));
    return TRUE;
}
static inline HANDLE CreateMutexA(PVOID sa, BOOL initOwner, LPCSTR name) { (void)sa; (void)initOwner; (void)name; return (HANDLE)(uintptr_t)1; }
static inline HANDLE CreateMutexW(PVOID sa, BOOL initOwner, LPCWSTR name) { (void)sa; (void)initOwner; (void)name; return (HANDLE)(uintptr_t)1; }
static inline BOOL ReleaseMutex(HANDLE h) { (void)h; return TRUE; }
static inline HANDLE CreateWaitableTimerExW(PVOID sa, LPCWSTR name, DWORD fl, DWORD acc) { (void)sa; (void)name; (void)fl; (void)acc; return NULL; }
static inline BOOL SetWaitableTimer(HANDLE h, const LARGE_INTEGER *due, LONG period, PVOID comp, PVOID arg, BOOL resume) {
    (void)h; (void)due; (void)period; (void)comp; (void)arg; (void)resume;
    return FALSE;
}
static inline DWORD WaitForSingleObject(HANDLE h, DWORD ms) { (void)h; if (ms && ms != INFINITE) Sleep(ms); return WAIT_OBJECT_0; }
static inline BOOL ReadFile(HANDLE h, LPVOID buf, DWORD n, DWORD *nread, LPOVERLAPPED ov) {
    int fd = _w32_handle_to_fd(h);
    if (fd < 0) return FALSE;
    ssize_t r;
    if (ov) {
        off_t off = (off_t)(((uint64_t)ov->OffsetHigh << 32) | (uint64_t)ov->Offset);
        r = pread(fd, buf, (size_t)n, off);
    } else {
        r = read(fd, buf, (size_t)n);
    }
    if (r < 0) return FALSE;
    if (nread) *nread = (DWORD)r;
    return TRUE;
}
static inline BOOL WriteFile(HANDLE h, LPCVOID buf, DWORD n, DWORD *nwritten, LPOVERLAPPED ov) {
    int fd = _w32_handle_to_fd(h);
    if (fd < 0) return FALSE;
    ssize_t w;
    if (ov) {
        off_t off = (off_t)(((uint64_t)ov->OffsetHigh << 32) | (uint64_t)ov->Offset);
        w = pwrite(fd, buf, (size_t)n, off);
    } else {
        w = write(fd, buf, (size_t)n);
    }
    if (w < 0) return FALSE;
    if (nwritten) *nwritten = (DWORD)w;
    return TRUE;
}
typedef struct _PROCESSOR_NUMBER {
    WORD Group;
    BYTE Number;
    BYTE Reserved;
} PROCESSOR_NUMBER, *PPROCESSOR_NUMBER;
#ifdef __PROSPERO__
#ifdef __cplusplus
extern "C"
#endif
int32_t sceSystemServiceParamGetInt(int32_t param_id, int32_t *value);
#endif
static inline LANGID GetUserDefaultUILanguage(void) {
#ifdef __PROSPERO__
    int32_t ps5_lang = -1;
    if (sceSystemServiceParamGetInt(1, &ps5_lang) == 0) {
        switch (ps5_lang) {
            case 0:  return 0x0411u; /* Japanese */
            case 1:  return 0x0409u; /* English (US) */
            case 2:  return 0x040cu; /* French */
            case 3:  return 0x0c0au; /* Spanish (Spain) */
            case 4:  return 0x0407u; /* German */
            case 5:  return 0x0410u; /* Italian */
            case 6:  return 0x0413u; /* Dutch */
            case 7:  return 0x0816u; /* Portuguese (Portugal) */
            case 8:  return 0x0419u; /* Russian */
            case 9:  return 0x0412u; /* Korean */
            case 10: return 0x0404u; /* Traditional Chinese */
            case 11: return 0x0804u; /* Simplified Chinese */
            case 17: return 0x0416u; /* Portuguese (Brazil) — SCE_SYSTEM_PARAM_LANG_PORTUGUESE_BR */
            case 18: return 0x0809u; /* English (UK) */
            case 20: return 0x080au; /* Spanish (Latin America) */
            case 22: return 0x0c0cu; /* French (Canada) — SCE_SYSTEM_PARAM_LANG_FRENCH_CA */
            default: break;
        }
    }
#endif
    return 0x0409u; /* en-US fallback */
}
static inline BOOL QueryThreadCycleTime(HANDLE h, ULONG64 *cycles) {
    (void)h;
    if (cycles) { LARGE_INTEGER c; QueryPerformanceCounter(&c); *cycles = (ULONG64)c.QuadPart; }
    return TRUE;
}
static inline BOOL IsBadReadPtr(const void *lp, UINT_PTR ucb) { (void)ucb; return lp == NULL ? TRUE : FALSE; }
static inline void *GetProcAddress(HMODULE h, LPCSTR name) { (void)h; (void)name; return NULL; }
static inline LPCH GetEnvironmentStringsA(void) { static char empty[2] = {0, 0}; return empty; }
static inline BOOL FreeEnvironmentStringsA(LPCH p) { (void)p; return TRUE; }
static inline LSTATUS RegGetValueW(HKEY h, LPCWSTR sub, LPCWSTR val, DWORD fl, DWORD *type, PVOID data, DWORD *cb) {
    (void)h; (void)sub; (void)val; (void)fl; (void)type; (void)data; (void)cb;
    return ERROR_FILE_NOT_FOUND;
}
static inline DWORD GetFileAttributesA(LPCSTR path) {
    if (!path) return INVALID_FILE_ATTRIBUTES;
    char pbuf[2048];
    _w32_norm_path(path, pbuf, sizeof(pbuf));
    struct stat st;
    if (stat(pbuf, &st) != 0) return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
static inline HANDLE CreateFileA(LPCSTR path, DWORD acc, DWORD sh, PVOID sa, DWORD disp, DWORD fl, HANDLE tmpl) {
    (void)sh; (void)sa; (void)fl; (void)tmpl;
    if (!path) return INVALID_HANDLE_VALUE;
    char pbuf[2048];
    _w32_norm_path(path, pbuf, sizeof(pbuf));
    int oflags = (acc & GENERIC_WRITE) ? ((acc & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
    if (disp == CREATE_ALWAYS) oflags |= O_CREAT | O_TRUNC;
    else if (disp == OPEN_ALWAYS) oflags |= O_CREAT;
    else if (disp == CREATE_NEW) oflags |= O_CREAT | O_EXCL;
    int fd = open(pbuf, oflags, 0644);
    return _w32_make_fd_handle(fd);
}
static inline DWORD GetModuleFileNameW(HMODULE h, LPWSTR buf, DWORD sz) {
    (void)h;
    const char *p = "/app0/eboot.bin";
    if (!buf || sz == 0) return 0;
    size_t n = strlen(p);
    if (n >= sz) n = sz - 1;
    for (size_t i = 0; i < n; ++i) buf[i] = (WCHAR)(unsigned char)p[i];
    buf[n] = 0;
    return (DWORD)n;
}
static inline int GetThreadPriority(HANDLE h) { (void)h; return THREAD_PRIORITY_NORMAL; }
static inline HMODULE LoadLibraryA(LPCSTR name) { (void)name; return NULL; }
static inline HMODULE LoadLibraryW(LPCWSTR name) { (void)name; return NULL; }
static inline HMODULE LoadLibraryExW(LPCWSTR name, HANDLE h, DWORD fl) { (void)name; (void)h; (void)fl; return NULL; }
static inline DWORD GetPrivateProfileStringA(LPCSTR app, LPCSTR key, LPCSTR def, LPSTR out, DWORD sz, LPCSTR fn) {
    (void)app; (void)key; (void)fn;
    if (!out || sz == 0) return 0;
    const char *s = def ? def : "";
    size_t n = strlen(s);
    if (n >= sz) n = sz - 1;
    memcpy(out, s, n);
    out[n] = '\0';
    return (DWORD)n;
}
static inline BOOL FreeLibrary(HMODULE h) { (void)h; return TRUE; }
static inline BOOL GetProcessHandleCount(HANDLE h, DWORD *cnt) { (void)h; if (cnt) *cnt = 32; return TRUE; }
static inline PVOID RtlPcToFileHeader(PVOID pc, PVOID *base) { (void)pc; if (base) *base = NULL; return NULL; }
static inline PRUNTIME_FUNCTION RtlLookupFunctionEntry(DWORD64 pc, DWORD64 *base, PVOID hist) {
    (void)pc; (void)hist; if (base) *base = 0; return NULL;
}
static inline BOOL GetThreadIdealProcessorEx(HANDLE h, PPROCESSOR_NUMBER pn) {
    (void)h; if (pn) { pn->Group = 0; pn->Number = 0; pn->Reserved = 0; } return TRUE;
}
static inline BOOL SetThreadIdealProcessorEx(HANDLE h, PPROCESSOR_NUMBER pn, PPROCESSOR_NUMBER prev) {
    (void)h; (void)pn; if (prev) { prev->Group = 0; prev->Number = 0; prev->Reserved = 0; } return TRUE;
}
static inline void GetCurrentProcessorNumberEx(PPROCESSOR_NUMBER pn) {
    if (pn) { pn->Group = 0; pn->Number = 0; pn->Reserved = 0; }
}
static inline BOOL FlushFileBuffers(HANDLE h) {
    int fd = _w32_handle_to_fd(h);
    return (fd >= 0 && fsync(fd) == 0) ? TRUE : FALSE;
}
static inline BOOL SetFilePointerEx(HANDLE h, LARGE_INTEGER dist, LARGE_INTEGER *newPos, DWORD method) {
    int fd = _w32_handle_to_fd(h);
    if (fd < 0) return FALSE;
    int whence = (method == FILE_CURRENT) ? SEEK_CUR : (method == FILE_END ? SEEK_END : SEEK_SET);
    off_t r = lseek(fd, (off_t)dist.QuadPart, whence);
    if (r == (off_t)-1) return FALSE;
    if (newPos) newPos->QuadPart = (LONGLONG)r;
    return TRUE;
}
static inline BOOL GetFileSizeEx(HANDLE h, LARGE_INTEGER *sz) {
    int fd = _w32_handle_to_fd(h);
    if (fd < 0) return FALSE;
    struct stat st;
    if (fstat(fd, &st) != 0) return FALSE;
    if (sz) sz->QuadPart = (LONGLONG)st.st_size;
    return TRUE;
}
static inline HANDLE GetStdHandle(DWORD id) {
    if (id == STD_OUTPUT_HANDLE) return (HANDLE)(intptr_t)1;
    if (id == STD_ERROR_HANDLE) return (HANDLE)(intptr_t)2;
    return (HANDLE)(intptr_t)0;
}
static inline BOOL GetProcessTimes(HANDLE h, FILETIME *ct, FILETIME *et, FILETIME *kt, FILETIME *ut) {
    return GetThreadTimes(h, ct, et, kt, ut);
}
static inline BOOL GetSystemTimes(FILETIME *idle, FILETIME *kern, FILETIME *user) {
    if (idle) memset(idle, 0, sizeof(*idle));
    if (kern) memset(kern, 0, sizeof(*kern));
    if (user) memset(user, 0, sizeof(*user));
    return TRUE;
}
static inline BOOL SetThreadPriorityBoost(HANDLE h, BOOL disable) { (void)h; (void)disable; return TRUE; }
static inline void ExitThread(DWORD code) {
    /* Golden Rule §17.5: park detached threads instead of pthread_exit to avoid -femulated-tls mspace_free faults. */
    (void)code;
    for (;;) Sleep(60000);
}

typedef enum _FINDEX_INFO_LEVELS {
    FindExInfoStandard = 0,
    FindExInfoBasic = 1,
    FindExInfoMaxInfoLevel = 2
} FINDEX_INFO_LEVELS;

typedef enum _FINDEX_SEARCH_OPS {
    FindExSearchNameMatch = 0,
    FindExSearchLimitToDirectories = 1,
    FindExSearchLimitToDevices = 2,
    FindExSearchMaxSearchOp = 3
} FINDEX_SEARCH_OPS;

#define FIND_FIRST_EX_LARGE_FETCH 0x00000002u

typedef struct _W32_FIND_HANDLE {
    DIR *dir;
    char dir_path[2048];
} _W32_FIND_HANDLE;

static inline BOOL _w32_fill_find_data(_W32_FIND_HANDLE *fh, LPWIN32_FIND_DATAW data) {
    if (!fh || !fh->dir || !data) { SetLastError(ERROR_NO_MORE_FILES); return FALSE; }
    struct dirent *de = readdir(fh->dir);
    if (!de) { SetLastError(ERROR_NO_MORE_FILES); return FALSE; }
    memset(data, 0, sizeof(*data));
    size_t name_len = strlen(de->d_name);
    size_t wlen = _w32_utf8_to_wide_core(de->d_name, name_len, data->cFileName, MAX_PATH - 1);
    data->cFileName[wlen] = 0;
    char full[2304];
    snprintf(full, sizeof(full), "%s/%s", fh->dir_path, de->d_name);
    struct stat st;
    if (stat(full, &st) == 0) {
        data->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
        data->nFileSizeLow = (DWORD)((uint64_t)st.st_size & 0xFFFFFFFFu);
        data->nFileSizeHigh = (DWORD)((uint64_t)st.st_size >> 32);
    } else {
        data->dwFileAttributes = (de->d_type == DT_DIR) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    }
    return TRUE;
}

static inline HANDLE FindFirstFileExW(LPCWSTR pat, FINDEX_INFO_LEVELS il, LPVOID data, FINDEX_SEARCH_OPS op, LPVOID filt, DWORD fl) {
    (void)il; (void)op; (void)filt; (void)fl;
    if (!pat || !data) return INVALID_HANDLE_VALUE;
    char norm[2048];
    _w32_wide_to_norm(pat, norm, sizeof(norm));
    size_t len = strlen(norm);
    /* Strip trailing wildcard such as /* or /*.* */
    char *slash = strrchr(norm, '/');
    if (slash && strchr(slash + 1, '*')) {
        *slash = '\0';
        len = strlen(norm);
    }
    while (len > 1 && norm[len - 1] == '/') norm[--len] = '\0';
    DIR *d = opendir(norm[0] ? norm : ".");
    if (!d) { SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }
    _W32_FIND_HANDLE *fh = (_W32_FIND_HANDLE *)malloc(sizeof(*fh));
    if (!fh) { closedir(d); return INVALID_HANDLE_VALUE; }
    fh->dir = d;
    strncpy(fh->dir_path, norm[0] ? norm : ".", sizeof(fh->dir_path) - 1);
    fh->dir_path[sizeof(fh->dir_path) - 1] = '\0';
    if (!_w32_fill_find_data(fh, (LPWIN32_FIND_DATAW)data)) {
        closedir(d);
        free(fh);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    return (HANDLE)fh;
}
static inline BOOL FindNextFileW(HANDLE h, LPWIN32_FIND_DATAW data) {
    if (!h || h == INVALID_HANDLE_VALUE) return FALSE;
    return _w32_fill_find_data((_W32_FIND_HANDLE *)h, data);
}
static inline BOOL FindClose(HANDLE h) {
    if (!h || h == INVALID_HANDLE_VALUE) return TRUE;
    _W32_FIND_HANDLE *fh = (_W32_FIND_HANDLE *)h;
    if (fh->dir) closedir(fh->dir);
    free(fh);
    return TRUE;
}
static inline int MessageBoxA(HWND h, LPCSTR text, LPCSTR cap, UINT type) {
    (void)h; (void)type;
    if (text) fprintf(stderr, "[%s] %s\n", cap ? cap : "fefw", text);
    return 1;
}
static inline int MessageBoxW(HWND h, LPCWSTR text, LPCWSTR cap, UINT type) {
    (void)h; (void)text; (void)cap; (void)type;
    return 1;
}
static inline DWORD GetEnvironmentVariableW(LPCWSTR name, LPWSTR buf, DWORD sz) {
    (void)name; (void)buf; (void)sz;
    return 0;
}
static inline LPCSTR GetCommandLineA(void) { return "eboot.bin"; }
static inline DWORD GetFullPathNameA(LPCSTR fn, DWORD len, LPSTR buf, LPSTR *fp) {
    if (fp) *fp = NULL;
    if (!fn) return 0;
    size_t n = strlen(fn);
    if (!buf || len <= n) return (DWORD)(n + 1);
    memcpy(buf, fn, n + 1);
    return (DWORD)n;
}
static inline HANDLE CreateFileW(LPCWSTR path, DWORD acc, DWORD sh, PVOID sa, DWORD disp, DWORD fl, HANDLE tmpl) {
    if (!path) return INVALID_HANDLE_VALUE;
    char pbuf[2048];
    _w32_wide_to_norm(path, pbuf, sizeof(pbuf));
    return CreateFileA(pbuf, acc, sh, sa, disp, fl, tmpl);
}
typedef struct _HEAP_SUMMARY {
    DWORD cb;
    SIZE_T cbAllocated;
    SIZE_T cbCommitted;
    SIZE_T cbReserved;
    SIZE_T cbMaxReserve;
} HEAP_SUMMARY, *LPHEAP_SUMMARY;
static inline BOOL HeapSummary(HANDLE h, DWORD fl, LPHEAP_SUMMARY hs) {
    (void)h; (void)fl;
    if (hs) memset(hs, 0, sizeof(*hs));
    return FALSE;
}
static inline BOOL IsEqualGUID(const GUID *a, const GUID *b) { return a && b && memcmp(a, b, sizeof(GUID)) == 0; }
static inline HANDLE CreateEventA(PVOID sa, BOOL manual, BOOL init, LPCSTR name) { (void)sa; (void)manual; (void)init; (void)name; return (HANDLE)(uintptr_t)1; }
static inline HANDLE CreateEventW(PVOID sa, BOOL manual, BOOL init, LPCWSTR name) { (void)sa; (void)manual; (void)init; (void)name; return (HANDLE)(uintptr_t)1; }
static inline BOOL SetEvent(HANDLE h) { (void)h; return TRUE; }
static inline BOOL ResetEvent(HANDLE h) { (void)h; return TRUE; }
static inline DWORD GetGuiResources(HANDLE h, DWORD flags) { (void)h; (void)flags; return 0; }
static inline DWORD GetCurrentDirectoryA(DWORD len, LPSTR buf) {
    const char *d = "/mnt/ext1/fefw-ps5";
    size_t n = strlen(d);
    if (!buf || len <= n) return (DWORD)(n + 1);
    memcpy(buf, d, n + 1);
    return (DWORD)n;
}
static inline DWORD GetCurrentDirectoryW(DWORD len, LPWSTR buf) {
    const char *d = "/mnt/ext1/fefw-ps5";
    size_t n = strlen(d);
    if (!buf || len <= n) return (DWORD)(n + 1);
    for (size_t i = 0; i <= n; ++i) buf[i] = (WCHAR)(unsigned char)d[i];
    return (DWORD)n;
}
static inline PVOID RtlVirtualUnwind(DWORD ht, DWORD64 ib, DWORD64 pc, PRUNTIME_FUNCTION rf, PCONTEXT ctx, PVOID *hd, DWORD64 *ef, PVOID kn) {
    (void)ht; (void)ib; (void)pc; (void)rf; (void)ctx; (void)hd; (void)ef; (void)kn;
    return NULL;
}
static inline DWORD GetProcessHeaps(DWORD n, HANDLE *heaps) { (void)n; (void)heaps; return 0; }
static inline BOOL MoveFileExW(LPCWSTR src, LPCWSTR dst, DWORD fl) {
    (void)fl;
    if (!src || !dst) return FALSE;
    char a[2048], b[2048];
    _w32_wide_to_norm(src, a, sizeof(a));
    _w32_wide_to_norm(dst, b, sizeof(b));
    return rename(a, b) == 0 ? TRUE : FALSE;
}
static inline BOOL CopyFileA(LPCSTR src, LPCSTR dst, BOOL failIfExists) {
    if (!src || !dst) return FALSE;
    char a[2048], b[2048];
    _w32_norm_path(src, a, sizeof(a));
    _w32_norm_path(dst, b, sizeof(b));
    if (failIfExists && access(b, F_OK) == 0) return FALSE;
    FILE *fi = fopen(a, "rb");
    if (!fi) return FALSE;
    FILE *fo = fopen(b, "wb");
    if (!fo) { fclose(fi); return FALSE; }
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fi)) > 0) fwrite(buf, 1, n, fo);
    fclose(fi);
    fclose(fo);
    return TRUE;
}
static inline BOOL SetEndOfFile(HANDLE h) {
    int fd = _w32_handle_to_fd(h);
    if (fd < 0) return FALSE;
    off_t cur = lseek(fd, 0, SEEK_CUR);
    return (cur != (off_t)-1 && ftruncate(fd, cur) == 0) ? TRUE : FALSE;
}

/* Real pthread-backed CreateThread for guest threads on PS5 */
typedef struct _WIN32_THREAD_TRAMPOLINE {
    LPTHREAD_START_ROUTINE fn;
    LPVOID arg;
} _WIN32_THREAD_TRAMPOLINE;

#include <signal.h>
static inline void *_win32_thread_start(void *raw) {
    _WIN32_THREAD_TRAMPOLINE t = *(_WIN32_THREAD_TRAMPOLINE *)raw;
    free(raw);
    void *alt = malloc(32768);
    if (alt) {
        stack_t ss;
        ss.ss_sp = alt;
        ss.ss_size = 32768;
        ss.ss_flags = 0;
        (void)sigaltstack(&ss, NULL);
    }
    if (t.fn) (void)t.fn(t.arg);
    if (alt) {
        stack_t dis;
        dis.ss_sp = NULL;
        dis.ss_size = 0;
        dis.ss_flags = SS_DISABLE;
        (void)sigaltstack(&dis, NULL);
        free(alt);
    }
    return NULL;
}

static inline HANDLE CreateThread(PVOID sa, SIZE_T stackSize, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD flags, DWORD *tid) {
    (void)sa; (void)flags;
    pthread_t pt;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    /*
     * PS5 pthread_attr_setstacksize eagerly commits Flexible Memory (1 GiB total pool).
     * Win32 callers pass STACK_SIZE_PARAM_IS_A_RESERVATION (e.g. 64 MiB); cap to 2 MiB
     * so spawning 40+ guest threads never exhausts PS5 Flexible Memory with ENOMEM.
     */
    const SIZE_T kMinStack = 512u * 1024u;
    const SIZE_T kMaxStack = 4u * 1024u * 1024u;
    SIZE_T eff = (stackSize == 0) ? kMaxStack : stackSize;
    if (eff < kMinStack) eff = kMinStack;
    if (eff > kMaxStack) eff = kMaxStack;
    pthread_attr_setstacksize(&attr, eff);
    _WIN32_THREAD_TRAMPOLINE *t = (_WIN32_THREAD_TRAMPOLINE *)malloc(sizeof(*t));
    if (!t) { pthread_attr_destroy(&attr); return NULL; }
    t->fn = fn;
    t->arg = arg;
    int rc = pthread_create(&pt, &attr, _win32_thread_start, t);
    pthread_attr_destroy(&attr);
    if (rc != 0) { free(t); return NULL; }
    if (tid) *tid = (DWORD)(uintptr_t)pt;
    return (HANDLE)(uintptr_t)pt;
}

/* ---- UTF-16/UTF-32 <-> UTF-8 helpers (PS5 wchar_t is 2 bytes UTF-16LE!) ---- */
static inline int WideCharToMultiByte(UINT cp, DWORD fl, LPCWSTR src, int srclen, LPSTR dst, int dstlen, LPCSTR dc, BOOL *ud) {
    (void)cp; (void)fl; (void)dc; (void)ud;
    if (!src) return 0;
    size_t n = 0;
    if (srclen < 0) { while (src[n]) ++n; ++n; } else { n = (size_t)srclen; }
    if (!dst || dstlen <= 0) return (int)_w32_wide_to_utf8_core(src, n, NULL, 0, 0);
    return (int)_w32_wide_to_utf8_core(src, n, dst, (size_t)dstlen, 0);
}

static inline int MultiByteToWideChar(UINT cp, DWORD fl, LPCSTR src, int srclen, LPWSTR dst, int dstlen) {
    (void)cp; (void)fl;
    if (!src) return 0;
    size_t n = (srclen < 0) ? (strlen(src) + 1) : (size_t)srclen;
    if (!dst || dstlen <= 0) return (int)_w32_utf8_to_wide_core(src, n, NULL, 0);
    return (int)_w32_utf8_to_wide_core(src, n, dst, (size_t)dstlen);
}

/* ---- Registry / Module stubs ---- */
static inline LSTATUS RegGetValueA(HKEY h, LPCSTR sub, LPCSTR val, DWORD fl, DWORD *type, PVOID data, DWORD *cb) {
    (void)h; (void)sub; (void)val; (void)fl; (void)type; (void)data; (void)cb;
    return ERROR_FILE_NOT_FOUND;
}
static inline DWORD GetModuleFileNameA(HMODULE h, LPSTR buf, DWORD sz) {
    (void)h;
    const char *p = "/app0/eboot.bin";
    if (!buf || sz == 0) return 0;
    size_t n = strlen(p);
    if (n >= sz) n = sz - 1;
    memcpy(buf, p, n);
    buf[n] = '\0';
    return (DWORD)n;
}
static inline DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buf, DWORD sz) {
    const char *v = name ? getenv(name) : NULL;
    if (!v) return 0;
    size_t n = strlen(v);
    if (!buf || sz == 0) return (DWORD)(n + 1);
    if (n >= sz) return (DWORD)(n + 1);
    memcpy(buf, v, n + 1);
    return (DWORD)n;
}

/* ---- Interlocked Atomics ---- */
static inline LONG InterlockedIncrement(volatile LONG *a) { return __atomic_add_fetch(a, 1, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedDecrement(volatile LONG *a) { return __atomic_sub_fetch(a, 1, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedExchange(volatile LONG *t, LONG v) { return __atomic_exchange_n(t, v, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedCompareExchange(volatile LONG *d, LONG e, LONG c) {
    __atomic_compare_exchange_n(d, &c, e, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return c;
}
static inline LONGLONG InterlockedIncrement64(volatile LONGLONG *a) { return __atomic_add_fetch(a, 1, __ATOMIC_SEQ_CST); }
static inline LONGLONG InterlockedExchangeAdd64(volatile LONGLONG *a, LONGLONG v) { return __atomic_fetch_add(a, v, __ATOMIC_SEQ_CST); }

#ifdef __cplusplus
}
static inline HANDLE CreateFileW(const char *path, DWORD acc, DWORD sh, PVOID sa, DWORD disp, DWORD fl, HANDLE tmpl) {
    return CreateFileA(path, acc, sh, sa, disp, fl, tmpl);
}
static inline DWORD GetFileAttributesW(const char *path) {
    return GetFileAttributesA(path);
}
static inline BOOL DeleteFileW(const char *path) {
    return DeleteFileA(path);
}
static inline BOOL GetFileAttributesExW(const char *path, GET_FILEEX_INFO_LEVELS lvl, LPVOID out) {
    return GetFileAttributesExA(path, lvl, out);
}
static inline BOOL MoveFileExW(const char *src, const char *dst, DWORD fl) {
    (void)fl;
    return (src && dst && rename(src, dst) == 0) ? TRUE : FALSE;
}
#endif

#endif /* FEFW_PS5_WIN32_COMPAT_WINDOWS_H */
