/*
 * fefw-ps5-recomp — PS5 FW 13.59 39-bit Guest Virtual Address Layout
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * All reservations stay strictly inside the verified W3 window [144 GiB, 256 GiB)
 * (< 0x80_0000_0000, matching nxrt's 39-bit kVmEnd) and <= 16 GiB per contiguous
 * sceKernelReserveVirtualRange() call (PS5 rejects > 16 GiB with 0x80ff0101).
 *
 * CRITICAL (Golden Rule §17.5):
 *   ALWAYS pass PS5_KERNEL_DIRECT_TYPE_CPU (12) to sceKernelAllocateDirectMemory()
 *   for guest RAM (Write-Back Onion CPU-cached, 40+ GB/s). NEVER pass 3 (WC_GARLIC).
 */
#ifndef FEFW_PS5_VA_H
#define FEFW_PS5_VA_H

#include <stdint.h>

/* Base of the Horizon 39-bit guest address space inside PS5 W3 [144 GiB, 256 GiB). */
#define FEFW_PS5_NX_BASE        UINT64_C(0x2400000000) /* 144 GiB */

/* Contiguous regions (every single reservation <= 16 GiB). */
#define FEFW_PS5_IMAGES_BASE    UINT64_C(0x2400000000) /* 144 GiB .. 148 GiB (4 GiB) */
#define FEFW_PS5_IMAGES_SIZE    UINT64_C(0x0100000000) /* 4 GiB */

#define FEFW_PS5_HEAP_BASE      UINT64_C(0x2500000000) /* 148 GiB .. 154 GiB (6 GiB) */
#define FEFW_PS5_HEAP_SIZE      UINT64_C(0x0180000000) /* 6 GiB */

#define FEFW_PS5_ALIAS_BASE     UINT64_C(0x2800000000) /* 160 GiB .. 176 GiB (16 GiB max) */
#define FEFW_PS5_ALIAS_SIZE     UINT64_C(0x0400000000) /* 16 GiB */

#define FEFW_PS5_STACK_BASE     UINT64_C(0x2C00000000) /* 176 GiB .. 180 GiB (4 GiB) */
#define FEFW_PS5_STACK_SIZE     UINT64_C(0x0100000000) /* 4 GiB */

#define FEFW_PS5_KERNEL_BASE    UINT64_C(0x2D00000000) /* 180 GiB .. 184 GiB (4 GiB) */
#define FEFW_PS5_KERNEL_SIZE    UINT64_C(0x0100000000) /* 4 GiB */

#define FEFW_PS5_THUNK_BASE     UINT64_C(0x2E00000000) /* 184 GiB (1 MiB) */
#define FEFW_PS5_THUNK_SIZE     UINT64_C(0x0000100000) /* 1 MiB */

#define FEFW_PS5_GUEST_END      (FEFW_PS5_THUNK_BASE + FEFW_PS5_THUNK_SIZE)

/* PS5 hardware page & demand-commit unit sizes. */
#define FEFW_PS5_HW_PAGE_SIZE   UINT64_C(0x4000)       /* 16 KiB */
#define FEFW_PS5_COMMIT_UNIT    UINT64_C(0x10000)      /* 64 KiB */

/* Mandatory CPU-cached Onion DMEM memory type (never use 3 / WC_GARLIC). */
#define FEFW_PS5_DMEM_CPU_TYPE  12

static inline int fefw_ps5_is_guest_va(uintptr_t addr) {
    return (uint64_t)addr >= FEFW_PS5_NX_BASE && (uint64_t)addr < FEFW_PS5_GUEST_END;
}

#endif /* FEFW_PS5_VA_H */
