/*
 * host_darwin_mem.c: the GBA memory regions on macOS, reserved at run time.
 *
 * On Linux the regions exist because gba_regions.ld makes them file-less
 * PT_LOAD segments the loader maps at their GBA addresses. ld64 cannot do
 * that, and gba_memmap.c documents the alternative: "Windows and macOS
 * linkers cannot do this; there init will reserve the regions at run time,
 * which the init/shutdown contract already allows." This module is that
 * reservation: it maps every region at its GBA address with mmap(MAP_FIXED)
 * and reports the spans to gba_memmap_init, which checks them exactly as it
 * checks the linked sections on Linux.
 *
 * The game's EWRAM_DATA/IWRAM_DATA globals are neutralized to ordinary bss on
 * Apple (include/gba/defines.h), so the regions hold only the fixed-address
 * state the game writes (REG_*, PLTT, VRAM, OAM, the save at SRAM), which is
 * all accessed by absolute pointer anyway. The call stack (the battle test
 * runner's stack) is one reserved 1 MiB mapping below the image.
 */
#include <inttypes.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#include "gba_memmap.h"
#include "host_memory.h"

/* --- region reservation ------------------------------------------------- */

static bool reserved[GBA_REGION_COUNT];

int gba_memmap_reserve(void)
{
    static const struct { uintptr_t base; size_t size; } region_layout[GBA_REGION_COUNT] = {
        [GBA_REGION_EWRAM] = {GBA_EWRAM_BASE, GBA_EWRAM_SIZE},
        [GBA_REGION_IWRAM] = {GBA_IWRAM_BASE, GBA_IWRAM_SIZE},
        [GBA_REGION_IO] = {GBA_IO_BASE, 0x1000},
        [GBA_REGION_MGBA_DEBUG] = {GBA_MGBA_DEBUG_BASE, GBA_MGBA_DEBUG_SIZE},
        [GBA_REGION_PALETTE_RAM] = {GBA_PALETTE_RAM_BASE, 0x1000},
        [GBA_REGION_VRAM] = {GBA_VRAM_BASE, GBA_VRAM_SIZE},
        [GBA_REGION_OAM] = {GBA_OAM_BASE, 0x1000},
        [GBA_REGION_SRAM] = {GBA_SRAM_BASE, GBA_SRAM_SIZE},
    };
    for (int id = GBA_REGION_NONE + 1; id < GBA_REGION_COUNT; id++) {
        if (reserved[id])
            continue;
        const uintptr_t base = region_layout[id].base;
        const size_t size = region_layout[id].size;
        /* Clear any mapping that already occupies the fixed GBA address
         * (dylibs, the loader, a prior reservation) so MAP_FIXED cannot fail.
         * Deallocating free address space is idempotent and safe. */
        /* The game is linked tiny-pagezero, so the region bases (0x20000000
         * and up) are in free, mappable space. Plain mmap(MAP_FIXED) works
         * there (mach_vm_allocate's deallocate+OVERWRITE path is unreliable). */
        void *mapped = mmap((void *)base, size, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
        if (mapped == MAP_FAILED || mapped != (void *)base) {
            (void)fprintf(stderr, "gba_memmap: mmap region %d at 0x%08" PRIxPTR " failed\n", id, base);
            return -1;
        }
        (void)fprintf(stderr, "gba_memmap: reserved region %d at 0x%llx\n",
                      id, (unsigned long long)base);
        /* Zero the fresh region. */
        memset((void *)base, 0, size);
        reserved[id] = true;
    }
    return 0;
}

struct host_span host_memory_region(enum gba_region region)
{
    if (region <= GBA_REGION_NONE || region >= GBA_REGION_COUNT || !reserved[region])
        return (struct host_span){.start = 0, .end = 0};
    switch (region) {
    case GBA_REGION_EWRAM: return host_span_of((void *)GBA_EWRAM_BASE, (void *)(GBA_EWRAM_BASE + GBA_EWRAM_SIZE));
    case GBA_REGION_IWRAM: return host_span_of((void *)GBA_IWRAM_BASE, (void *)(GBA_IWRAM_BASE + GBA_IWRAM_SIZE));
    case GBA_REGION_IO: return host_span_of((void *)GBA_IO_BASE, (void *)(GBA_IO_BASE + 0x1000));
    case GBA_REGION_MGBA_DEBUG: return host_span_of((void *)GBA_MGBA_DEBUG_BASE, (void *)(GBA_MGBA_DEBUG_BASE + GBA_MGBA_DEBUG_SIZE));
    case GBA_REGION_PALETTE_RAM: return host_span_of((void *)GBA_PALETTE_RAM_BASE, (void *)(GBA_PALETTE_RAM_BASE + 0x1000));
    case GBA_REGION_VRAM: return host_span_of((void *)GBA_VRAM_BASE, (void *)(GBA_VRAM_BASE + GBA_VRAM_SIZE));
    case GBA_REGION_OAM: return host_span_of((void *)GBA_OAM_BASE, (void *)(GBA_OAM_BASE + 0x1000));
    case GBA_REGION_SRAM: return host_span_of((void *)GBA_SRAM_BASE, (void *)(GBA_SRAM_BASE + GBA_SRAM_SIZE));
    default: return (struct host_span){.start = 0, .end = 0};
    }
}

struct host_span host_memory_call_stack(void)
{
    /* The battle runner's stack: one 1 MiB mapping below 2^27 (game_hooks.h).
     * Reserved lazily on first use. */
    static void *stack = NULL;
    if (stack == NULL) {
        /* Rosetta can place translated SDL code at 64 MiB. Ask for a
         * low free range without replacing an existing mapping. */
        const size_t size = 1024u * 1024u;
        void *candidate = mmap((void *)UINT32_C(0x07000000), size,
                               PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (candidate == MAP_FAILED)
            return (struct host_span){0, 0};
        if ((uintptr_t)candidate >= (UINT32_C(1) << 27) - size) {
            munmap(candidate, size);
            return (struct host_span){0, 0};
        }
        stack = candidate;
    }
    return host_span_of(stack, (unsigned char *)stack + 1024u * 1024u);
}

/* The malloc allocation-site base (src/malloc.c): on Linux the GNU linker
 * script set it to __executable_start so debug labels read as pointers in
 * the image. Mach-O defines no such symbol; the image header is the closest
 * equivalent base the debug output can use. */
extern const unsigned char _mh_execute_header[];
const void *const PlatformAllocationSiteBase = (const void *)_mh_execute_header;
