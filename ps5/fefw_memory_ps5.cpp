/*
 * fefw-ps5-recomp — Native PS5 DMEM Guest Address Space for nxrt::mem
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Implements the complete nxrt/memory.h contract natively on PS5 FW 13.59 without
 * modifying third_party/upstream/:
 *   - Uses exact upstream identity VA addresses (0x60_0000_0000 .. 0x7E_0000_0000),
 *     hardware-verified live in PPSA99206 Phase 0 Smoke Gate.
 *   - Allocates 64 KiB DMEM granules with PS5_KERNEL_DIRECT_TYPE_CPU (12, Onion cached;
 *     Golden Rule §17.5 — NEVER type 3 WC_GARLIC).
 *   - Zeroes every newly allocated 64 KiB granule in a private temporary VA BEFORE
 *     mapping into the shared guest VA (Golden Rule §2.1).
 *   - Supports true Dual-VA Alias views (heap_alias / heap_private_view) by mapping
 *     the same physical DMEM offsets into both primary and alias VAs (Golden Rule §19.4).
 */
#include "nxrt/memory.h"
#include "nxrt/config.h"
#include "nxrt/game.h"
#include "nxrt/log.h"
#include "fefw_ps5_va.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef __PROSPERO__
#include <ps5platform/kernel.h>
#endif

namespace nxrt::mem {
namespace {

constexpr const char *kTag = "mem_ps5";
constexpr uint64_t kVmEnd = 0x8000000000ull; /* 39-bit Horizon limit */
constexpr uint64_t kGran = FEFW_PS5_COMMIT_UNIT; /* 64 KiB */

inline uint64_t align_up(uint64_t v, uint64_t a) { return (v + a - 1) & ~(a - 1); }
inline uint64_t align_dn(uint64_t v, uint64_t a) { return v & ~(a - 1); }

int ps5_prot(Prot p) {
#ifdef __PROSPERO__
    switch (p) {
        case Prot::R:   return PS5_KERNEL_PROT_CPU_READ;
        case Prot::RW:  return PS5_KERNEL_PROT_CPU_READ | PS5_KERNEL_PROT_CPU_WRITE;
        case Prot::RX:  return PS5_KERNEL_PROT_CPU_READ | PS5_KERNEL_PROT_CPU_EXEC;
        case Prot::RWX: return PS5_KERNEL_PROT_CPU_READ | PS5_KERNEL_PROT_CPU_WRITE | PS5_KERNEL_PROT_CPU_EXEC;
        case Prot::None: return 0;
    }
#endif
    return 0;
}

/* Allocate one 64 KiB CPU-cached Onion DMEM unit and zero it in a private temp VA (Golden Rule §2.1). */
bool alloc_zeroed_dmem_unit(int64_t *out_phys) {
#ifdef __PROSPERO__
    int64_t phys = 0;
    int64_t dmem_end = sceKernelGetDirectMemorySize();
    int rc = sceKernelAllocateDirectMemory(0, dmem_end, kGran, kGran, FEFW_PS5_DMEM_CPU_TYPE, &phys);
    if (rc != 0) {
        NXLOG_E(kTag, "sceKernelAllocateDirectMemory(64K, type=12) failed: 0x%x", static_cast<unsigned>(rc));
        return false;
    }
    void *tmp = nullptr;
    rc = sceKernelMapDirectMemory(
        &tmp, kGran,
        PS5_KERNEL_PROT_CPU_READ | PS5_KERNEL_PROT_CPU_WRITE,
        0, phys, kGran
    );
    if (rc != 0 || !tmp) {
        sceKernelReleaseDirectMemory(phys, kGran);
        NXLOG_E(kTag, "temp zero-map failed: 0x%x", static_cast<unsigned>(rc));
        return false;
    }
    std::memset(tmp, 0, kGran);
    sceKernelMunmap(tmp, kGran);
    *out_phys = phys;
    return true;
#else
    (void)out_phys;
    return false;
#endif
}

bool map_dmem_fixed(uint64_t va, int64_t phys, Prot p) {
#ifdef __PROSPERO__
    void *addr = reinterpret_cast<void *>(static_cast<uintptr_t>(va));
    int rc = sceKernelMapDirectMemory(&addr, kGran, ps5_prot(p), PS5_KERNEL_MAP_FIXED, phys, kGran);
    return rc == 0 && reinterpret_cast<uint64_t>(addr) == va;
#else
    (void)va; (void)phys; (void)p;
    return false;
#endif
}

struct FixedRegion {
    uint64_t size = 0;
    std::string tag;
    std::unordered_map<uint64_t, int64_t> units; /* unit_va -> phys */
};

struct AliasRec {
    uint64_t size = 0;
    uint64_t offset = 0;
};

std::mutex g_state_mu;
std::atomic<bool> g_inited{false};
std::atomic<uint64_t> g_default_heap{0};

std::mutex g_fixed_mu;
std::map<uint64_t, FixedRegion> g_fixed;

std::mutex g_heap_mu;
bool g_heap_reserved_va = false;
bool g_alias_reserved_va = false;
uint64_t g_heap_size = 0;
uint64_t g_heap_committed = 0;
std::vector<int64_t> g_heap_phys; /* -1 = uncommitted, >= 0 = DMEM phys */
std::vector<uint8_t> g_heap_cls;  /* per 4 KiB page: 0=reserved, 1=none, 2=ro, 3=rw */
std::atomic<uint64_t> g_heap_epoch{1};
std::map<uint64_t, AliasRec> g_aliases;
std::map<uint64_t, uint64_t> g_alias_used;
std::unordered_map<void *, uint64_t> g_priv_views;

std::mutex g_kernel_mu;
uint64_t g_kernel_next = kKernelBase;

std::mutex g_vm_mu;
std::map<uint64_t, VmInfo> g_vm;

std::atomic<uint64_t> g_video_heap_bytes{8ULL << 30};

uint64_t find_free_alias(uint64_t from, uint64_t size) {
    const uint64_t limit = kAliasBase + kAliasSize;
    uint64_t cand = std::max(from, kAliasBase);
    for (;;) {
        if (cand >= limit || size > limit - cand) return 0;
        bool moved = false;
        auto it = g_alias_used.upper_bound(cand);
        if (it != g_alias_used.begin()) {
            auto p = std::prev(it);
            if (p->first + p->second > cand) {
                cand = align_up(p->first + p->second, kGran);
                moved = true;
            }
        }
        if (!moved && it != g_alias_used.end() && it->first < cand + size) {
            cand = align_up(it->first + it->second, kGran);
            moved = true;
        }
        if (!moved) return cand;
    }
}

bool ensure_heap_unit_locked(uint64_t unit_idx) {
    if (unit_idx >= g_heap_phys.size()) return false;
    if (g_heap_phys[unit_idx] >= 0) return true;
    int64_t phys = -1;
    if (!alloc_zeroed_dmem_unit(&phys)) return false;
    const uint64_t va = kHeapBase + unit_idx * kGran;
    if (!map_dmem_fixed(va, phys, Prot::RW)) {
#ifdef __PROSPERO__
        sceKernelReleaseDirectMemory(phys, kGran);
#endif
        return false;
    }
    g_heap_phys[unit_idx] = phys;
    g_heap_committed += kGran;
    const uint64_t p0 = (unit_idx * kGran) / kPage;
    for (uint64_t i = 0; i < kGran / kPage && p0 + i < g_heap_cls.size(); ++i) {
        g_heap_cls[p0 + i] = 3;
    }
    g_heap_epoch.fetch_add(1, std::memory_order_release);
    return true;
}

}  // namespace

bool init(const Config &cfg) {
    std::lock_guard lk(g_state_mu);
    if (g_inited.load()) return true;

    uint64_t heap = cfg.heap_reserve;
    if (heap == 0) {
        int64_t gb = nxrt::config_get_int("memory", "heap_gb", 8);
        if (gb < 1 || gb > 12) gb = 8;
        heap = static_cast<uint64_t>(gb) << 30;
    }
    g_default_heap.store(align_up(heap, kGran));

    if (cfg.reserve_regions) {
        if (!reserve_fixed(kStackBase, kStackSize, "stack")) return false;
        if (!reserve_fixed(kKernelBase, kKernelSize, "kernel")) {
            release_fixed(kStackBase);
            return false;
        }
    }
    {
        std::lock_guard kl(g_kernel_mu);
        g_kernel_next = kKernelBase;
    }
    g_inited.store(true);
    NXLOG_I(kTag, "PS5 DMEM init OK (heap=%llu MiB, Onion CPU type=12)",
            static_cast<unsigned long long>(g_default_heap.load() >> 20));
    return true;
}

void shutdown() {
    std::lock_guard lk(g_state_mu);
    if (!g_inited.load()) return;
    {
        std::lock_guard hl(g_heap_mu);
#ifdef __PROSPERO__
        for (auto &[va, rec] : g_aliases) sceKernelMunmap(reinterpret_cast<void *>(va), rec.size);
        for (auto &[p, sz] : g_priv_views) sceKernelMunmap(p, sz);
        if (g_heap_reserved_va && g_heap_size) sceKernelMunmap(reinterpret_cast<void *>(kHeapBase), g_heap_size);
        if (g_alias_reserved_va) sceKernelMunmap(reinterpret_cast<void *>(kAliasBase), kAliasSize);
        for (int64_t phys : g_heap_phys) {
            if (phys >= 0) sceKernelReleaseDirectMemory(phys, kGran);
        }
#endif
        g_aliases.clear();
        g_alias_used.clear();
        g_priv_views.clear();
        g_heap_phys.clear();
        g_heap_cls.clear();
        g_heap_size = 0;
        g_heap_committed = 0;
        g_heap_reserved_va = false;
        g_alias_reserved_va = false;
    }
    {
        std::lock_guard fl(g_fixed_mu);
#ifdef __PROSPERO__
        for (auto &[base, reg] : g_fixed) {
            sceKernelMunmap(reinterpret_cast<void *>(base), reg.size);
            for (auto &[uva, phys] : reg.units) {
                (void)uva;
                sceKernelReleaseDirectMemory(phys, kGran);
            }
        }
#endif
        g_fixed.clear();
    }
    {
        std::lock_guard vl(g_vm_mu);
        g_vm.clear();
    }
    g_inited.store(false);
}

bool initialised() { return g_inited.load(); }

bool reserve_fixed(uint64_t addr, uint64_t size, const char *tag) {
    if (size == 0 || (addr % kGran) != 0) return false;
    size = align_up(size, kGran);
    std::lock_guard lk(g_fixed_mu);
#ifdef __PROSPERO__
    void *va = reinterpret_cast<void *>(static_cast<uintptr_t>(addr));
    int rc = sceKernelReserveVirtualRange(&va, size, 0, kGran);
    if (rc != 0 || reinterpret_cast<uint64_t>(va) != addr) {
        NXLOG_E(kTag, "reserve_fixed 0x%llx (+0x%llx) %s failed rc=0x%x got=%p",
                static_cast<unsigned long long>(addr), static_cast<unsigned long long>(size),
                tag ? tag : "", static_cast<unsigned>(rc), va);
        return false;
    }
#endif
    FixedRegion reg;
    reg.size = size;
    reg.tag = tag ? tag : "";
    g_fixed.emplace(addr, std::move(reg));
    return true;
}

bool release_fixed(uint64_t addr) {
    std::lock_guard lk(g_fixed_mu);
    auto it = g_fixed.find(addr);
    if (it == g_fixed.end()) return false;
#ifdef __PROSPERO__
    sceKernelMunmap(reinterpret_cast<void *>(addr), it->second.size);
    for (auto &[uva, phys] : it->second.units) {
        (void)uva;
        sceKernelReleaseDirectMemory(phys, kGran);
    }
#endif
    g_fixed.erase(it);
    return true;
}

bool commit(uint64_t addr, uint64_t size, Prot p) {
    if (size == 0) return true;
    if (addr >= kHeapBase && addr < kHeapBase + kHeapMax) {
        return heap_commit(addr - kHeapBase, size);
    }
    const uint64_t u0 = align_dn(addr, kGran);
    const uint64_t u1 = align_up(addr + size, kGran);
    std::lock_guard lk(g_fixed_mu);
    auto it = g_fixed.upper_bound(u0);
    if (it == g_fixed.begin()) return false;
    --it;
    if (u1 > it->first + it->second.size) return false;
    for (uint64_t u = u0; u < u1; u += kGran) {
        auto uit = it->second.units.find(u);
        if (uit == it->second.units.end()) {
            int64_t phys = -1;
            if (!alloc_zeroed_dmem_unit(&phys)) return false;
            if (!map_dmem_fixed(u, phys, p)) {
#ifdef __PROSPERO__
                sceKernelReleaseDirectMemory(phys, kGran);
#endif
                return false;
            }
            it->second.units.emplace(u, phys);
        } else {
            (void)map_dmem_fixed(u, uit->second, p);
        }
    }
    return true;
}

bool decommit(uint64_t addr, uint64_t size) {
    if (size == 0) return true;
    if (addr >= kHeapBase && addr < kHeapBase + kHeapMax) {
        return heap_decommit(addr - kHeapBase, size);
    }
    return protect(addr, size, Prot::None);
}

bool protect(uint64_t addr, uint64_t size, Prot p) {
    if (size == 0) return true;
#ifdef __PROSPERO__
    /*
     * PS5 hardware pages are 16 KiB while Switch NSO segments / RELRO are 4 KiB aligned.
     * When restricting permissions (R / RX / None), shrink inward to whole 16 KiB pages so
     * a 4 KiB .rodata/.relro boundary never marks adjacent writable .data/.bss read-only.
     * When granting write permission (RW / RWX), expand outward to cover the full 16 KiB pages.
     */
    const bool grants_write = (p == Prot::RW || p == Prot::RWX);
    const uint64_t p0 = grants_write ? align_dn(addr, FEFW_PS5_HW_PAGE_SIZE)
                                     : align_up(addr, FEFW_PS5_HW_PAGE_SIZE);
    const uint64_t p1 = grants_write ? align_up(addr + size, FEFW_PS5_HW_PAGE_SIZE)
                                     : align_dn(addr + size, FEFW_PS5_HW_PAGE_SIZE);
    if (p1 <= p0) return true;
    return sceKernelMprotect(reinterpret_cast<void *>(p0), p1 - p0, ps5_prot(p)) == 0;
#else
    (void)addr; (void)p;
    return true;
#endif
}

uint64_t alloc_kernel(uint64_t size, uint64_t align) {
    if (size == 0) return 0;
    align = std::max<uint64_t>(align, FEFW_PS5_HW_PAGE_SIZE);
    std::lock_guard lk(g_kernel_mu);
    const uint64_t a = align_up(g_kernel_next, align);
    const uint64_t sz = align_up(size, FEFW_PS5_HW_PAGE_SIZE);
    if (a + sz > kKernelBase + kKernelSize) return 0;
    if (!commit(a, sz, Prot::RW)) return 0;
    g_kernel_next = a + sz;
    return a;
}

bool is_mapped(uint64_t addr, uint64_t size) {
    if (size == 0) return true;
    if (addr + size < addr) return false;
    const uint64_t end = addr + size;
    const uint64_t u0 = align_dn(addr, kGran);
    const uint64_t u1 = align_up(end, kGran);
    /* 1. Check fixed regions (NSO modules, stacks, kernel, remote) */
    {
        std::lock_guard lk(g_fixed_mu);
        auto it = g_fixed.upper_bound(addr);
        if (it != g_fixed.begin()) {
            --it;
            if (addr >= it->first && end <= it->first + it->second.size) {
                for (uint64_t u = u0; u < u1; u += kGran) {
                    if (it->second.units.find(u) == it->second.units.end()) return false;
                }
                return true;
            }
        }
    }
    /* 2. Check guest heap & dual-VA aliases */
    {
        std::lock_guard lk(g_heap_mu);
        if (g_heap_size > 0 && addr >= kHeapBase && end <= kHeapBase + g_heap_size) {
            const uint64_t p0 = (addr - kHeapBase) / kPage;
            const uint64_t p1 = align_up(end - kHeapBase, kPage) / kPage;
            for (uint64_t p = p0; p < p1; ++p) {
                if (p >= g_heap_cls.size() || g_heap_cls[p] < 2) return false;
            }
            return true;
        }
        auto it = g_aliases.upper_bound(addr);
        if (it != g_aliases.begin()) {
            --it;
            if (addr >= it->first && end <= it->first + it->second.size) {
                const uint64_t off_base = it->second.offset;
                for (uint64_t u = u0; u < u1; u += kGran) {
                    size_t idx = static_cast<size_t>((off_base + (u - it->first)) / kGran);
                    if (idx >= g_heap_phys.size() || g_heap_phys[idx] < 0) return false;
                }
                return true;
            }
        }
    }
    /* 3. Check VM map table (svcMapSharedMemory / svcMapTransferMemory / svcMapPhysicalMemory, e.g. HID shm) */
    {
        uint64_t cur = addr;
        while (cur < end) {
            VmInfo v = vm_query(cur);
            if (v.state == kMemFree || v.size == 0) return false;
            uint64_t next = v.addr + v.size;
            if (next <= cur) return false;
            cur = next;
        }
        return true;
    }
}

void kernel_mark_pinned(uint64_t, uint64_t) {}
void unmapped_install() {}
void unmapped_release(uint64_t, uint64_t) {}

bool heap_create(uint64_t reserve_bytes) {
    std::lock_guard lk(g_heap_mu);
    if (g_heap_size != 0) return true;
    /* Reserve the full 12 GiB Switch 2 virtual heap window (0 physical DMEM until touched via lazy fault). */
    uint64_t sz = std::max<uint64_t>(reserve_bytes ? align_up(reserve_bytes, kGran) : kHeapMax, kHeapMax);
    if (sz > kHeapMax) sz = kHeapMax;
#ifdef __PROSPERO__
    void *hva = reinterpret_cast<void *>(kHeapBase);
    int rc = sceKernelReserveVirtualRange(&hva, sz, 0, kGran);
    if (rc != 0 || reinterpret_cast<uint64_t>(hva) != kHeapBase) {
        NXLOG_E(kTag, "heap_create reserve 0x%llx (+%llu MiB) failed rc=0x%x",
                static_cast<unsigned long long>(kHeapBase), static_cast<unsigned long long>(sz >> 20),
                static_cast<unsigned>(rc));
        return false;
    }
    g_heap_reserved_va = true;
    void *ava = reinterpret_cast<void *>(kAliasBase);
    rc = sceKernelReserveVirtualRange(&ava, kAliasSize, 0, kGran);
    if (rc == 0 && reinterpret_cast<uint64_t>(ava) == kAliasBase) {
        g_alias_reserved_va = true;
    }
#endif
    g_heap_size = sz;
    g_heap_phys.assign(static_cast<size_t>(sz / kGran), -1);
    g_heap_cls.assign(static_cast<size_t>(sz / kPage), 0);
    g_heap_committed = 0;
    NXLOG_I(kTag, "heap_create OK: %llu MiB VA reserved at 0x%llx (lazy DMEM, alias_va=%d)",
            static_cast<unsigned long long>(sz >> 20), static_cast<unsigned long long>(kHeapBase),
            g_alias_reserved_va ? 1 : 0);
    return true;
}

bool heap_exists() { std::lock_guard lk(g_heap_mu); return g_heap_size != 0; }
bool heap_has_section() { std::lock_guard lk(g_heap_mu); return g_heap_size != 0 && g_alias_reserved_va; }
uint64_t heap_reserved() { std::lock_guard lk(g_heap_mu); return g_heap_size; }
uint64_t heap_committed() { std::lock_guard lk(g_heap_mu); return g_heap_committed; }

bool heap_commit(uint64_t offset, uint64_t size) {
    if (size == 0) return true;
    std::lock_guard lk(g_heap_mu);
    if (offset > g_heap_size || size > g_heap_size - offset) return false;
    /* Logical lazy commit: mark 4 KiB pages RW; physical 64 KiB DMEM is allocated on first touch in heap_lazy_fault(). */
    const uint64_t p0 = offset / kPage;
    const uint64_t p1 = align_up(offset + size, kPage) / kPage;
    for (uint64_t p = p0; p < p1 && p < g_heap_cls.size(); ++p) {
        g_heap_cls[p] = 3;
    }
    const uint64_t u0 = offset / kGran;
    const uint64_t u1 = align_up(offset + size, kGran) / kGran;
    for (uint64_t u = u0; u < u1; ++u) {
        if (g_heap_phys[u] >= 0) {
#ifdef __PROSPERO__
            sceKernelMprotect(reinterpret_cast<void *>(kHeapBase + u * kGran), kGran,
                              PS5_KERNEL_PROT_CPU_READ | PS5_KERNEL_PROT_CPU_WRITE);
#endif
        }
    }
    g_heap_epoch.fetch_add(1, std::memory_order_release);
    return true;
}

bool heap_decommit(uint64_t offset, uint64_t size) {
    if (size == 0) return true;
    std::lock_guard lk(g_heap_mu);
    if (offset > g_heap_size || size > g_heap_size - offset) return false;
    const uint64_t u0 = offset / kGran;
    const uint64_t u1 = align_up(offset + size, kGran) / kGran;
    for (uint64_t u = u0; u < u1; ++u) {
        if (g_heap_phys[u] >= 0) {
#ifdef __PROSPERO__
            sceKernelMprotect(reinterpret_cast<void *>(kHeapBase + u * kGran), kGran, 0);
#endif
        }
        const uint64_t p0 = (u * kGran) / kPage;
        for (uint64_t i = 0; i < kGran / kPage && p0 + i < g_heap_cls.size(); ++i) g_heap_cls[p0 + i] = 1;
    }
    g_heap_epoch.fetch_add(1, std::memory_order_release);
    return true;
}

bool heap_touch(uint64_t addr, uint64_t size) {
    if (size == 0) return true;
    std::lock_guard lk(g_heap_mu);
    if (g_heap_size > 0 && addr >= kHeapBase && addr < kHeapBase + g_heap_size) {
        const uint64_t off = addr - kHeapBase;
        const uint64_t clamped = std::min(size, g_heap_size - off);
        const uint64_t u0 = off / kGran;
        const uint64_t u1 = align_up(off + clamped, kGran) / kGran;
        for (uint64_t u = u0; u < u1; ++u) {
            if (!ensure_heap_unit_locked(u)) return false;
        }
    }
    return true;
}

bool heap_lazy_fault(uint64_t addr) {
    if (addr < kHeapBase || addr >= kHeapBase + g_heap_size) return false;
    std::lock_guard lk(g_heap_mu);
    const uint64_t p = (addr - kHeapBase) / kPage;
    if (p >= g_heap_cls.size() || g_heap_cls[p] < 2) return false;
    const uint64_t u = (addr - kHeapBase) / kGran;
    if (u >= g_heap_phys.size()) return false;
    if (g_heap_phys[u] >= 0) {
        /* Concurrent first-touch race on the same 64 KiB unit (NO thread_local: -femulated-tls deadlocks in signal handlers!). */
        static uint64_t s_last_addr = 0;
        static int s_repeat = 0;
        if (addr == s_last_addr && ++s_repeat > 16) return false;
        if (addr != s_last_addr) { s_last_addr = addr; s_repeat = 0; }
        if (g_heap_cls[p] == 3) {
#ifdef __PROSPERO__
            sceKernelMprotect(reinterpret_cast<void *>(kHeapBase + u * kGran), kGran,
                              PS5_KERNEL_PROT_CPU_READ | PS5_KERNEL_PROT_CPU_WRITE);
#endif
            return true;
        }
        return false;
    }
    return ensure_heap_unit_locked(u);
}

uint64_t limits_ram_bytes() { return 12ULL << 30; }
void limits_note_video_heap(uint64_t bytes) { g_video_heap_bytes.store(bytes, std::memory_order_relaxed); }
uint64_t limits_video_heap_bytes() { return g_video_heap_bytes.load(std::memory_order_relaxed); }
bool limits_scaled() { return true; }
int64_t limit_by_ram(int64_t over16, int64_t at16, int64_t at8) { (void)over16; (void)at8; return at16; }

int heap_rw_pages(uint64_t addr, uint64_t size) {
    if (size == 0) return 1;
    std::lock_guard lk(g_heap_mu);
    if (!g_heap_size || addr < kHeapBase || addr - kHeapBase >= g_heap_size || size > g_heap_size - (addr - kHeapBase)) {
        return -1;
    }
    const uint64_t p0 = (addr - kHeapBase) / kPage;
    const uint64_t p1 = align_up((addr - kHeapBase) + size, kPage) / kPage;
    for (uint64_t p = p0; p < p1; ++p) {
        if (g_heap_cls[p] != 3) return 0;
    }
    return 1;
}

uint64_t heap_epoch() { return g_heap_epoch.load(std::memory_order_acquire); }

uint64_t heap_alias(uint64_t offset, uint64_t size, uint64_t at, Prot p) {
    std::lock_guard lk(g_heap_mu);
    if (!g_heap_size || size == 0 || (offset % kGran) != 0 || (size % kGran) != 0) return 0;
    if (offset > g_heap_size || size > g_heap_size - offset) return 0;
    const uint64_t u0 = offset / kGran;
    const uint64_t count = size / kGran;
    for (uint64_t i = 0; i < count; ++i) {
        if (!ensure_heap_unit_locked(u0 + i)) return 0;
    }
    uint64_t cand = at ? at : find_free_alias(kAliasBase, size);
    if (!cand) return 0;
    for (uint64_t i = 0; i < count; ++i) {
        if (!map_dmem_fixed(cand + i * kGran, g_heap_phys[u0 + i], p)) {
            return 0;
        }
    }
    g_aliases.emplace(cand, AliasRec{size, offset});
    g_alias_used[cand] = size;
    return cand;
}

bool heap_alias_unmap(uint64_t view_addr) {
    std::lock_guard lk(g_heap_mu);
    auto it = g_aliases.find(view_addr);
    if (it == g_aliases.end()) return false;
#ifdef __PROSPERO__
    sceKernelMprotect(reinterpret_cast<void *>(view_addr), it->second.size, 0);
#endif
    g_alias_used.erase(view_addr);
    g_aliases.erase(it);
    return true;
}

void *heap_private_view(uint64_t offset, uint64_t size) {
    uint64_t va = heap_alias(offset, align_up(size, kGran), 0, Prot::RW);
    if (!va) return nullptr;
    std::lock_guard lk(g_heap_mu);
    g_priv_views.emplace(reinterpret_cast<void *>(va), align_up(size, kGran));
    return reinterpret_cast<void *>(va);
}

bool heap_private_view_unmap(void *view) {
    if (!view) return false;
    {
        std::lock_guard lk(g_heap_mu);
        g_priv_views.erase(view);
    }
    return heap_alias_unmap(reinterpret_cast<uint64_t>(view));
}

size_t heap_alias_count() { std::lock_guard lk(g_heap_mu); return g_aliases.size(); }

void heap_alias_ranges(std::vector<std::pair<uint64_t, uint64_t>> &out) {
    std::lock_guard lk(g_heap_mu);
    for (const auto &a : g_aliases) out.emplace_back(a.second.offset, a.second.size);
}

bool heap_offset_of(uint64_t addr, uint64_t *offset) {
    if (!offset) return false;
    std::lock_guard lk(g_heap_mu);
    if (g_heap_size && addr >= kHeapBase && addr - kHeapBase < g_heap_size) {
        *offset = addr - kHeapBase;
        return true;
    }
    auto it = g_aliases.upper_bound(addr);
    if (it == g_aliases.begin()) return false;
    --it;
    if (addr - it->first < it->second.size) {
        *offset = it->second.offset + (addr - it->first);
        return true;
    }
    return false;
}

std::string describe_page(uint64_t addr) {
    char buf[192];
    std::snprintf(buf, sizeof(buf), "  ps5 dmem addr=0x%llx guest=%d\n",
                  static_cast<unsigned long long>(addr), fefw_ps5_is_guest_va(addr));
    return buf;
}

void vm_set(uint64_t addr, uint64_t size, uint32_t state, uint32_t perm) {
    if (size == 0 || addr + size < addr) return;
    const uint64_t end = addr + size;
    std::lock_guard lk(g_vm_mu);
    auto it = g_vm.lower_bound(addr);
    if (it != g_vm.begin()) {
        auto p = std::prev(it);
        if (p->second.addr + p->second.size > addr) it = p;
    }
    while (it != g_vm.end() && it->second.addr < end) {
        VmInfo b = it->second;
        it = g_vm.erase(it);
        if (b.addr < addr) g_vm.emplace(b.addr, VmInfo{b.addr, addr - b.addr, b.state, b.perm});
        if (b.addr + b.size > end) g_vm.emplace(end, VmInfo{end, b.addr + b.size - end, b.state, b.perm});
    }
    if (state != kMemFree) g_vm.emplace(addr, VmInfo{addr, size, state, perm});
}

VmInfo vm_query(uint64_t addr) {
    std::lock_guard lk(g_vm_mu);
    auto it = g_vm.upper_bound(addr);
    if (it != g_vm.begin()) {
        auto p = std::prev(it);
        if (addr < p->second.addr + p->second.size) return p->second;
        const uint64_t gap_start = p->second.addr + p->second.size;
        const uint64_t gap_end = (it == g_vm.end()) ? kVmEnd : it->first;
        return VmInfo{gap_start, gap_end - gap_start, kMemFree, 0};
    }
    const uint64_t gap_end = (it == g_vm.end()) ? kVmEnd : it->first;
    return VmInfo{0, gap_end, kMemFree, 0};
}

}  // namespace nxrt::mem
