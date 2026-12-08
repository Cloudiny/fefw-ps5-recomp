/*
 * fefw-ps5-recomp — PS5 C++20 / FreeBSD compatibility prefix header (-include ps5/fefw_ps5_compat.h)
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef FEFW_PS5_COMPAT_H
#define FEFW_PS5_COMPAT_H

#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifndef _stricmp
#define _stricmp strcasecmp
#endif
#ifndef _strnicmp
#define _strnicmp strncasecmp
#endif
#ifndef _strtoui64
#define _strtoui64 strtoull
#endif
#ifndef _strtoi64
#define _strtoi64 strtoll
#endif
#ifndef _fseeki64
#define _fseeki64 fseeko
#endif
#ifndef _ftelli64
#define _ftelli64 ftello
#endif
#ifndef __try
#define __try if (1)
#endif
#ifndef __except
#define __except(x) else if (0)
#endif
#ifndef __stdcall
#define __stdcall
#endif
#ifndef __cdecl
#define __cdecl
#endif
static inline int _wcsicmp(const wchar_t *a, const wchar_t *b) {
    if (!a || !b) return (a == b) ? 0 : (a ? 1 : -1);
    while (*a && *b) {
        wchar_t ca = (*a >= L'A' && *a <= L'Z') ? (*a + 32) : *a;
        wchar_t cb = (*b >= L'A' && *b <= L'Z') ? (*b + 32) : *b;
        if (ca != cb) return (int)ca - (int)cb;
        ++a; ++b;
    }
    return (int)*a - (int)*b;
}
#ifdef __cplusplus
static inline FILE *_wfopen(const char *path, const wchar_t *mode) {
    if (!path || !mode) return NULL;
    char pbuf[1024], mbuf[16];
    size_t i = 0;
    while (path[i] && i + 1 < sizeof(pbuf)) { pbuf[i] = (path[i] == '\\') ? '/' : path[i]; ++i; }
    pbuf[i] = '\0';
    size_t j = 0;
    while (mode[j] && j + 1 < sizeof(mbuf)) { mbuf[j] = (mode[j] < 128) ? (char)mode[j] : 'r'; ++j; }
    mbuf[j] = '\0';
    return fopen(pbuf, mbuf);
}
#endif
static inline int _putenv_s(const char *name, const char *val) {
    return (name && val) ? setenv(name, val, 1) : -1;
}
static inline int gmtime_s(struct tm *out, const time_t *t) {
    return gmtime_r(t, out) ? 0 : -1;
}
static inline int localtime_s(struct tm *out, const time_t *t) {
    return localtime_r(t, out) ? 0 : -1;
}
static inline FILE *_wfopen(const wchar_t *path, const wchar_t *mode) {
    if (!path || !mode) return NULL;
    char pbuf[1024], mbuf[16];
    size_t i = 0;
    while (path[i] && i + 1 < sizeof(pbuf)) {
        char c = (path[i] < 128) ? (char)path[i] : '?';
        pbuf[i] = (c == '\\') ? '/' : c;
        ++i;
    }
    pbuf[i] = '\0';
    size_t j = 0;
    while (mode[j] && j + 1 < sizeof(mbuf)) { mbuf[j] = (mode[j] < 128) ? (char)mode[j] : 'r'; ++j; }
    mbuf[j] = '\0';
    return fopen(pbuf, mbuf);
}

#ifdef __cplusplus
#include <atomic>
#include <type_traits>

/* ps5-kit libc++ predates std::atomic_ref<T>; provide a lock-free C++20 polyfill. */
#if !defined(__cpp_lib_atomic_ref) || __cpp_lib_atomic_ref < 201806L
namespace std {
template <class T>
class atomic_ref {
    T *ptr_;
    static constexpr int _order(memory_order m) noexcept {
        switch (m) {
            case memory_order_relaxed: return __ATOMIC_RELAXED;
            case memory_order_consume: return __ATOMIC_CONSUME;
            case memory_order_acquire: return __ATOMIC_ACQUIRE;
            case memory_order_release: return __ATOMIC_RELEASE;
            case memory_order_acq_rel: return __ATOMIC_ACQ_REL;
            default: return __ATOMIC_SEQ_CST;
        }
    }
public:
    using value_type = T;
    static constexpr size_t required_alignment = alignof(T);
    static constexpr bool is_always_lock_free = true;

    explicit atomic_ref(T &obj) noexcept : ptr_(&obj) {}
    atomic_ref(const atomic_ref &) noexcept = default;
    atomic_ref &operator=(const atomic_ref &) = delete;

    T load(memory_order m = memory_order_seq_cst) const noexcept {
        T out;
        __atomic_load(ptr_, &out, _order(m));
        return out;
    }
    void store(T desired, memory_order m = memory_order_seq_cst) const noexcept {
        __atomic_store(ptr_, &desired, _order(m));
    }
    T exchange(T desired, memory_order m = memory_order_seq_cst) const noexcept {
        T out;
        __atomic_exchange(ptr_, &desired, &out, _order(m));
        return out;
    }
    bool compare_exchange_strong(T &expected, T desired,
                                 memory_order succ = memory_order_seq_cst,
                                 memory_order fail = memory_order_seq_cst) const noexcept {
        return __atomic_compare_exchange(ptr_, &expected, &desired, false, _order(succ), _order(fail));
    }
    bool compare_exchange_weak(T &expected, T desired,
                               memory_order succ = memory_order_seq_cst,
                               memory_order fail = memory_order_seq_cst) const noexcept {
        return __atomic_compare_exchange(ptr_, &expected, &desired, true, _order(succ), _order(fail));
    }
    T fetch_add(T arg, memory_order m = memory_order_seq_cst) const noexcept {
        return __atomic_fetch_add(ptr_, arg, _order(m));
    }
    T fetch_sub(T arg, memory_order m = memory_order_seq_cst) const noexcept {
        return __atomic_fetch_sub(ptr_, arg, _order(m));
    }
    T fetch_or(T arg, memory_order m = memory_order_seq_cst) const noexcept {
        return __atomic_fetch_or(ptr_, arg, _order(m));
    }
    T fetch_and(T arg, memory_order m = memory_order_seq_cst) const noexcept {
        return __atomic_fetch_and(ptr_, arg, _order(m));
    }
    operator T() const noexcept { return load(); }
    T operator=(T desired) const noexcept { store(desired); return desired; }
};
} // namespace std
#endif
#endif /* __cplusplus */

#endif /* FEFW_PS5_COMPAT_H */
