/*
 * fefw-ps5-recomp — Tier-2 Zen 2 CCX L3 Affinity & Priority Pinning for nxrt threads.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Intercepts nxrt::log_set_thread_name(const char*) via --wrap=_ZN4nxrt19log_set_thread_nameEPKc
 * (leaving third_party/upstream/ 100% immutable) and pins real nxrt threads onto the two
 * PS5 Zen 2 L3 CCX domains probed dynamically via cpuid(0x8000001e / 0x8000001d):
 *   - 4-core L3 CCX (8 SMT, ABOVE_NORMAL): nvn-render, nvn-rec, nvn-reap, nvn-pool-import, nvn-ww-arm
 *   - 4-core L3 CCX (HIGHEST):             present-wait
 *   - 3-core L3 CCX (5 SMT, BELOW_NORMAL): nvn-astcgpu*, nvn-gpl*, nvn-prewarm, nvn-rewarm,
 *                                          nvn-cache-save, nvn-build, nvn-pack-*, nvn-order-write,
 *                                          nvn-tex*, fault-watch, hitch*, telemetry, watchdog, lat-watch
 */
#include <cstdint>
#include <cstring>

extern "C" int fefw_classify_ccx_thread(const char *name) {
    if (!name || !name[0]) return 0;

    /* 2 = Present critical path (4-core CCX + HIGHEST priority) */
    if (std::strcmp(name, "present-wait") == 0) {
        return 2;
    }

    /* 1 = Vulkan render/record/reap hot path (4-core L3 CCX + ABOVE_NORMAL priority) */
    if (std::strcmp(name, "nvn-render") == 0 ||
        std::strcmp(name, "nvn-rec") == 0 ||
        std::strcmp(name, "nvn-reap") == 0 ||
        std::strcmp(name, "nvn-pool-import") == 0 ||
        std::strcmp(name, "nvn-ww-arm") == 0) {
        return 1;
    }

    /* -1 = Background shader/ASTC/pipeline/cache/telemetry workers (3-core L3 CCX + BELOW_NORMAL) */
    if (std::strncmp(name, "nvn-astcgpu", 11) == 0 ||
        std::strncmp(name, "nvn-gpl", 7) == 0 ||
        std::strcmp(name, "nvn-prewarm") == 0 ||
        std::strcmp(name, "nvn-rewarm") == 0 ||
        std::strcmp(name, "nvn-cache-save") == 0 ||
        std::strcmp(name, "nvn-build") == 0 ||
        std::strncmp(name, "nvn-pack-", 9) == 0 ||
        std::strcmp(name, "nvn-order-write") == 0 ||
        std::strncmp(name, "nvn-tex", 7) == 0 ||
        std::strcmp(name, "fault-watch") == 0 ||
        std::strncmp(name, "hitch", 5) == 0 ||
        std::strcmp(name, "telemetry") == 0 ||
        std::strcmp(name, "watchdog") == 0 ||
        std::strcmp(name, "lat-watch") == 0) {
        return -1;
    }

    return 0;
}

#ifdef __PROSPERO__
#include <cpuid.h>
#include <pthread.h>
#include <sched.h>
#include <cstdio>

extern "C" {
int32_t scePthreadGetaffinity(pthread_t thread, uint64_t *mask);
int32_t scePthreadSetaffinity(pthread_t thread, uint64_t mask);
int32_t scePthreadSetprio(pthread_t thread, int prio);
void __real__ZN4nxrt19log_set_thread_nameEPKc(const char *name);
}

namespace {

struct PhysCore {
    int l3;
    unsigned core;
    uint64_t smt_mask;
};

static int g_ccx_state = 0; /* 0 = uninit, 1 = probing, 2 = ready */
static uint64_t g_ccx_replay_mask = 0;
static uint64_t g_ccx_bg_mask = 0;

static void probe_zen2_ccx_once() {
    int expected = 0;
    if (!__atomic_compare_exchange_n(&g_ccx_state, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        while (expected == 1) {
            __asm__ __volatile__("pause");
            expected = __atomic_load_n(&g_ccx_state, __ATOMIC_ACQUIRE);
        }
        return;
    }

    uint64_t all_mask = 0;
    if (scePthreadGetaffinity(pthread_self(), &all_mask) != 0 || all_mask == 0) {
        all_mask = 0x1FFFULL; /* 13 logical SMT threads on PS5 Zen 2 */
    }

    PhysCore cores[64]{};
    int ncores = 0;
    for (int i = 0; i < 64; ++i) {
        if (((all_mask >> i) & 1ULL) == 0ULL) continue;
        if (scePthreadSetaffinity(pthread_self(), 1ULL << i) != 0) continue;
        sched_yield();

        unsigned a = 0, b = 0, c = 0, d = 0, share = 0;
        __cpuid_count(0x8000001eu, 0u, a, b, c, d);
        unsigned apic = a;
        unsigned core = b & 0xffu;

        __cpuid_count(0x8000001du, 3u, a, b, c, d);
        if ((a & 0x1fu) != 0u && ((a >> 5) & 7u) == 3u) {
            share = ((a >> 14) & 0xfffu) + 1u;
        }
        int l3 = static_cast<int>(apic);
        if (share > 0u) {
            for (unsigned s = share - 1u; s > 0u; s >>= 1) {
                l3 >>= 1;
            }
        }

        int found = -1;
        for (int k = 0; k < ncores; ++k) {
            if (cores[k].l3 == l3 && cores[k].core == core) {
                found = k;
                break;
            }
        }
        if (found >= 0) {
            cores[found].smt_mask |= (1ULL << i);
        } else if (ncores < 64) {
            cores[ncores].l3 = l3;
            cores[ncores].core = core;
            cores[ncores].smt_mask = (1ULL << i);
            ++ncores;
        }
    }
    (void)scePthreadSetaffinity(pthread_self(), all_mask);

    int l3_ids[8]{};
    int l3_cores[8]{};
    uint64_t l3_masks[8]{};
    int nl3 = 0;
    for (int k = 0; k < ncores; ++k) {
        int id = cores[k].l3;
        int idx = -1;
        for (int j = 0; j < nl3; ++j) {
            if (l3_ids[j] == id) { idx = j; break; }
        }
        if (idx < 0 && nl3 < 8) {
            idx = nl3++;
            l3_ids[idx] = id;
        }
        if (idx >= 0) {
            l3_cores[idx]++;
            l3_masks[idx] |= cores[k].smt_mask;
        }
    }

    if (nl3 >= 2) {
        int best = 0;
        for (int j = 1; j < nl3; ++j) {
            if (l3_cores[j] > l3_cores[best]) best = j;
        }
        g_ccx_replay_mask = l3_masks[best];
        uint64_t bg = 0;
        for (int j = 0; j < nl3; ++j) {
            if (j != best) bg |= l3_masks[j];
        }
        g_ccx_bg_mask = bg;
    }

    __atomic_store_n(&g_ccx_state, 2, __ATOMIC_RELEASE);
}

}  // namespace

extern "C" void __wrap__ZN4nxrt19log_set_thread_nameEPKc(const char *name) {
    __real__ZN4nxrt19log_set_thread_nameEPKc(name);
    int cls = fefw_classify_ccx_thread(name);
    if (cls == 0) return;

    if (__builtin_expect(__atomic_load_n(&g_ccx_state, __ATOMIC_ACQUIRE) != 2, 0)) {
        probe_zen2_ccx_once();
    }

    pthread_t self = pthread_self();
    if (cls == 2) {
        if (g_ccx_replay_mask) (void)scePthreadSetaffinity(self, g_ccx_replay_mask);
        (void)scePthreadSetprio(self, 480); /* HIGHEST */
    } else if (cls == 1) {
        if (g_ccx_replay_mask) (void)scePthreadSetaffinity(self, g_ccx_replay_mask);
        (void)scePthreadSetprio(self, 650); /* ABOVE_NORMAL */
    } else if (cls == -1) {
        if (g_ccx_bg_mask) (void)scePthreadSetaffinity(self, g_ccx_bg_mask);
        (void)scePthreadSetprio(self, 740); /* BELOW_NORMAL */
    }
}

/*
 * Co-pin the guest NVN submitter thread (calling queue_submit()) onto the same
 * 4-core Zen 2 L3 CCX as nvn-render so the NVN command ring stays L3-resident
 * without Infinity Fabric bouncing.
 * Uses a lock-free atomic cached pthread_t (avoiding -femulated-tls in hot paths)
 * so steady-state submits pay 1 atomic load and 0 syscalls.
 */
static uintptr_t g_pinned_submitter_tid = 0;

extern "C" void fefw_ps5_pin_replay_ccx_once(void) {
    pthread_t self = pthread_self();
    const uintptr_t tid = reinterpret_cast<uintptr_t>(self);
    if (__builtin_expect(__atomic_load_n(&g_pinned_submitter_tid, __ATOMIC_RELAXED) == tid, 1)) {
        return;
    }
    if (__builtin_expect(__atomic_load_n(&g_ccx_state, __ATOMIC_ACQUIRE) != 2, 0)) {
        probe_zen2_ccx_once();
    }
    if (g_ccx_replay_mask) {
        (void)scePthreadSetaffinity(self, g_ccx_replay_mask);
    }
    __atomic_store_n(&g_pinned_submitter_tid, tid, __ATOMIC_RELAXED);
}
#else
extern "C" void fefw_ps5_pin_replay_ccx_once(void) {}
#endif
