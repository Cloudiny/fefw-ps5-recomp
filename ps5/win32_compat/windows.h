/*
 * fefw-ps5-recomp — Win32-on-PS5 Compatibility Shim Header for Immutable Upstream nxrt
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Keeps third_party/upstream/runtime/ 100% unmodified (Golden Rule §1.1 & §19.1) by
 * providing the core Win32 primitives (SRWLOCK, CONDITION_VARIABLE, CRITICAL_SECTION,
 * QueryPerformanceCounter via sceKernelReadTsc, Sleep/SwitchToThread, Interlocked*)
 * on x86_64-sie-ps5 (FreeBSD/Prospero), while true OS-boundary TUs (memory, write_watch,
 * audio_xaudio2, movie_mf, platform, eh) are replaced by native ps5/ TUs.
 */
#ifndef FEFW_PS5_WIN32_COMPAT_WINDOWS_H
#define FEFW_PS5_WIN32_COMPAT_WINDOWS_H

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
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
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef uint32_t UINT;
typedef int32_t LONG;
typedef uint32_t ULONG;
typedef int64_t LONGLONG;
typedef uint64_t ULONGLONG;
typedef uintptr_t ULONG_PTR;
typedef intptr_t LONG_PTR;
typedef size_t SIZE_T;
typedef void *HANDLE;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef uint16_t WCHAR;
typedef WCHAR *LPWSTR;
typedef const WCHAR *LPCWSTR;
typedef int32_t HRESULT;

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
#ifndef MAX_PATH
#define MAX_PATH 260
#endif

#define WAIT_OBJECT_0 0x00000000u
#define WAIT_TIMEOUT  0x00000102u
#define WAIT_FAILED   0xFFFFFFFFu

typedef union _LARGE_INTEGER {
    struct {
        DWORD LowPart;
        LONG HighPart;
    };
    LONGLONG QuadPart;
} LARGE_INTEGER;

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

/* ---- Sleep / Thread Yield / IDs ---- */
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

static inline BOOL SwitchToThread(void) {
    sched_yield();
    return TRUE;
}

static inline void YieldProcessor(void) {
#if defined(__x86_64__) || defined(__i386__)
    __asm__ __volatile__("pause" ::: "memory");
#endif
}

static inline DWORD GetCurrentThreadId(void) {
    return (DWORD)(uintptr_t)pthread_self();
}

static inline DWORD GetLastError(void) {
    return (DWORD)errno;
}

static inline void SetLastError(DWORD err) {
    errno = (int)err;
}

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

static inline void DeleteCriticalSection(CRITICAL_SECTION *cs) {
    pthread_mutex_destroy(&cs->mtx);
}

static inline void EnterCriticalSection(CRITICAL_SECTION *cs) {
    pthread_mutex_lock(&cs->mtx);
}

static inline BOOL TryEnterCriticalSection(CRITICAL_SECTION *cs) {
    return pthread_mutex_trylock(&cs->mtx) == 0 ? TRUE : FALSE;
}

static inline void LeaveCriticalSection(CRITICAL_SECTION *cs) {
    pthread_mutex_unlock(&cs->mtx);
}

/* ---- SRWLOCK & CONDITION_VARIABLE ---- */
typedef struct _SRWLOCK {
    pthread_rwlock_t rw;
    int initialized;
} SRWLOCK;

#define SRWLOCK_INIT { PTHREAD_RWLOCK_INITIALIZER, 1 }

static inline void InitializeSRWLock(SRWLOCK *lock) {
    pthread_rwlock_init(&lock->rw, NULL);
    lock->initialized = 1;
}

static inline void AcquireSRWLockExclusive(SRWLOCK *lock) {
    pthread_rwlock_wrlock(&lock->rw);
}

static inline void ReleaseSRWLockExclusive(SRWLOCK *lock) {
    pthread_rwlock_unlock(&lock->rw);
}

static inline void AcquireSRWLockShared(SRWLOCK *lock) {
    pthread_rwlock_rdlock(&lock->rw);
}

static inline void ReleaseSRWLockShared(SRWLOCK *lock) {
    pthread_rwlock_unlock(&lock->rw);
}

typedef struct _CONDITION_VARIABLE {
    pthread_cond_t cv;
} CONDITION_VARIABLE;

#define CONDITION_VARIABLE_INIT { PTHREAD_COND_INITIALIZER }

static inline void InitializeConditionVariable(CONDITION_VARIABLE *cv) {
    pthread_cond_init(&cv->cv, NULL);
}

static inline void WakeConditionVariable(CONDITION_VARIABLE *cv) {
    pthread_cond_signal(&cv->cv);
}

static inline void WakeAllConditionVariable(CONDITION_VARIABLE *cv) {
    pthread_cond_broadcast(&cv->cv);
}

static inline BOOL SleepConditionVariableCS(
    CONDITION_VARIABLE *cv,
    CRITICAL_SECTION *cs,
    DWORD dwMilliseconds
) {
    if (dwMilliseconds == INFINITE) {
        return pthread_cond_wait(&cv->cv, &cs->mtx) == 0 ? TRUE : FALSE;
    }
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += (time_t)(dwMilliseconds / 1000u);
    ts.tv_nsec += (long)(dwMilliseconds % 1000u) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000L;
    }
    int rc = pthread_cond_timedwait(&cv->cv, &cs->mtx, &ts);
    if (rc == ETIMEDOUT) {
        errno = ETIMEDOUT;
        return FALSE;
    }
    return rc == 0 ? TRUE : FALSE;
}

/* ---- Interlocked Atomics ---- */
static inline LONG InterlockedIncrement(volatile LONG *addend) {
    return __atomic_add_fetch(addend, 1, __ATOMIC_SEQ_CST);
}

static inline LONG InterlockedDecrement(volatile LONG *addend) {
    return __atomic_sub_fetch(addend, 1, __ATOMIC_SEQ_CST);
}

static inline LONG InterlockedExchange(volatile LONG *target, LONG value) {
    return __atomic_exchange_n(target, value, __ATOMIC_SEQ_CST);
}

static inline LONG InterlockedCompareExchange(volatile LONG *dest, LONG exch, LONG cmp) {
    __atomic_compare_exchange_n(dest, &cmp, exch, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return cmp;
}

static inline LONGLONG InterlockedIncrement64(volatile LONGLONG *addend) {
    return __atomic_add_fetch(addend, 1, __ATOMIC_SEQ_CST);
}

static inline LONGLONG InterlockedExchangeAdd64(volatile LONGLONG *addend, LONGLONG value) {
    return __atomic_fetch_add(addend, value, __ATOMIC_SEQ_CST);
}

#ifdef __cplusplus
}
#endif

#endif /* FEFW_PS5_WIN32_COMPAT_WINDOWS_H */
