#include "nexus_jit.h"

#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>
#include <stdlib.h>
#include <string.h>

#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "include/memory.h"
#include "newcpu.h"

NexusJitMap nexus_jit_map;
static uae_u8 g_jit_scratch[0x10000 + 256] __attribute__((aligned(16)));

static SceUID g_jit_uid = -1;
static void *g_jit_base = NULL;
static size_t g_jit_size = 0;
static int g_vm_opened = 0;

static int g_sync_depth = 0;
static uintptr_t g_sync_lo = 0;
static uintptr_t g_sync_hi = 0;

struct MemBlockEntry {
    void *ptr;
    SceUID uid;
    size_t size;
};

static MemBlockEntry g_mem_blocks[32];
static int g_mem_block_count = 0;

static void nexus_jit_flush_range(uintptr_t lo, uintptr_t hi)
{
    if (g_jit_uid < 0 || !g_jit_base || hi <= lo)
        return;
    uintptr_t base = (uintptr_t)g_jit_base;
    uintptr_t end = base + g_jit_size;
    if (lo < base)
        lo = base;
    if (hi > end)
        hi = end;
    if (hi <= lo)
        return;
    uintptr_t a_lo = lo & ~(uintptr_t)31;
    uintptr_t a_hi = (hi + 31) & ~(uintptr_t)31;
    if (a_hi > end)
        a_hi = end;
    if (a_hi > a_lo)
        sceKernelSyncVMDomain(g_jit_uid, (void *)a_lo, (unsigned int)(a_hi - a_lo));
}

extern "C" {

void *nexus_jit_alloc(size_t size)
{
    size_t aligned = (size + 0xFFFFFu) & ~0xFFFFFu;
    if (aligned < 0x100000u)
        aligned = 0x100000u;
    if (aligned > 16u * 1024u * 1024u)
        aligned = 16u * 1024u * 1024u;

    if (g_jit_uid >= 0) {
        sceKernelFreeMemBlock(g_jit_uid);
        g_jit_uid = -1;
        g_jit_base = NULL;
        g_jit_size = 0;
    }

    SceUID uid = sceKernelAllocMemBlockForVM("nexus_jit", (SceSize)aligned);
    if (uid < 0 && aligned > 9u * 1024u * 1024u) {
        aligned = 9u * 1024u * 1024u;
        uid = sceKernelAllocMemBlockForVM("nexus_jit", (SceSize)aligned);
    }
    if (uid < 0)
        return NULL;

    void *base = NULL;
    if (sceKernelGetMemBlockBase(uid, &base) < 0 || !base) {
        sceKernelFreeMemBlock(uid);
        return NULL;
    }

    if (!g_vm_opened) {
        if (sceKernelOpenVMDomain() < 0) {
            sceKernelFreeMemBlock(uid);
            return NULL;
        }
        g_vm_opened = 1;
    }

    g_jit_uid = uid;
    g_jit_base = base;
    g_jit_size = aligned;
    return base;
}

void nexus_jit_free(void *ptr, size_t size)
{
    (void)size;
    if (ptr && ptr == g_jit_base && g_jit_uid >= 0) {
        sceKernelFreeMemBlock(g_jit_uid);
        g_jit_uid = -1;
        g_jit_base = NULL;
        g_jit_size = 0;
    }
}

void nexus_jit_sync_begin(void)
{
    if (g_sync_depth == 0) {
        g_sync_lo = 0;
        g_sync_hi = 0;
    }
    g_sync_depth++;
}

void nexus_jit_sync_end(void)
{
    if (g_sync_depth <= 0)
        return;
    g_sync_depth--;
    if (g_sync_depth == 0 && g_sync_hi > g_sync_lo) {
        nexus_jit_flush_range(g_sync_lo, g_sync_hi);
        g_sync_lo = 0;
        g_sync_hi = 0;
    }
}

void nexus_jit_flush_icache(void *start, void *stop)
{
    uintptr_t lo = (uintptr_t)start;
    uintptr_t hi = (uintptr_t)stop;
    if (hi <= lo)
        return;
    if (g_sync_depth > 0) {
        if (g_sync_hi <= g_sync_lo) {
            g_sync_lo = lo;
            g_sync_hi = hi;
        } else if (lo <= g_sync_hi + 4096 && hi + 4096 >= g_sync_lo) {
            if (lo < g_sync_lo)
                g_sync_lo = lo;
            if (hi > g_sync_hi)
                g_sync_hi = hi;
        } else {
            nexus_jit_flush_range(g_sync_lo, g_sync_hi);
            g_sync_lo = lo;
            g_sync_hi = hi;
        }
        return;
    }
    nexus_jit_flush_range(lo, hi);
}

void nexus_jit_reset_map(void)
{
    memset(&nexus_jit_map, 0, sizeof(nexus_jit_map));
    for (int bnr = 0; bnr < 65536; bnr++) {
        uintptr_t am_addr = (uintptr_t)bnr << 16;
        nexus_jit_map.fpu_off[bnr] = (uintptr_t)g_jit_scratch - am_addr;
    }
}

void nexus_jit_map_bank(void *bank_ptr, int start, int size)
{
    addrbank *bank = (addrbank *)bank_ptr;
    if (!bank || size <= 0 || start < 0)
        return;
    if (start >= 65536)
        return;
    int end = start + size;
    if (end > 65536)
        end = 65536;

    int bad_flags = ABFLAG_IO | ABFLAG_NONE | ABFLAG_INDIRECT | ABFLAG_CIA | ABFLAG_PPCIOSPACE;
    int base_ok = (bank->baseaddr != NULL) &&
                  (bank->sub_banks == NULL) &&
                  ((bank->flags & (ABFLAG_RAM | ABFLAG_ROM)) != 0) &&
                  ((bank->flags & bad_flags) == 0);
    int allow_read = base_ok && (bank->jit_read_flag == 0);
    int allow_write = base_ok && (bank->jit_write_flag == 0) && ((bank->flags & ABFLAG_RAM) != 0) && ((bank->flags & ABFLAG_ROM) == 0);

    for (int bnr = start; bnr < end; bnr++) {
        uaecptr am_addr = (uaecptr)bnr << 16;
        uaecptr check_addr = currprefs.address_space_24 ? (am_addr & 0x00FFFFFFu) : am_addr;
        uintptr_t host_page = 0;
        if (base_ok && bank->check && bank->xlateaddr && bank->check(check_addr, 0x10000)) {
            host_page = (uintptr_t)bank->xlateaddr(check_addr);
        }
        if (host_page) {
            nexus_jit_map.read[bnr] = allow_read ? host_page : 0;
            nexus_jit_map.write[bnr] = allow_write ? host_page : 0;
            nexus_jit_map.addr[bnr] = host_page;
            nexus_jit_map.fpu_off[bnr] = host_page - (uintptr_t)am_addr;
        } else {
            nexus_jit_map.read[bnr] = 0;
            nexus_jit_map.write[bnr] = 0;
            nexus_jit_map.addr[bnr] = 0;
            if ((bnr < 0x100 || currprefs.address_space_24) && regs.natmem_offset)
                nexus_jit_map.fpu_off[bnr] = (uintptr_t)regs.natmem_offset - ((uintptr_t)am_addr & 0xFF000000u);
            else
                nexus_jit_map.fpu_off[bnr] = (uintptr_t)g_jit_scratch - (uintptr_t)am_addr;
        }
    }
}

void nexus_jit_map_all(void)
{
    for (int bnr = 0; bnr < 65536; bnr++) {
        if (mem_banks[bnr])
            nexus_jit_map_bank(mem_banks[bnr], bnr, 1);
    }
}

void *nexus_mem_alloc_block(const char *name, size_t size, void **out_uid)
{
    size_t aligned = (size + 0xFFFu) & ~0xFFFu;
    if (aligned == 0)
        aligned = 0x1000u;
    SceUID uid = sceKernelAllocMemBlock(name ? name : "nexus_mem", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, (SceSize)aligned, NULL);
    if (uid < 0)
        return NULL;
    void *base = NULL;
    if (sceKernelGetMemBlockBase(uid, &base) < 0 || !base) {
        sceKernelFreeMemBlock(uid);
        return NULL;
    }
    memset(base, 0, aligned);
    if (g_mem_block_count < 32) {
        g_mem_blocks[g_mem_block_count].ptr = base;
        g_mem_blocks[g_mem_block_count].uid = uid;
        g_mem_blocks[g_mem_block_count].size = aligned;
        g_mem_block_count++;
    }
    if (out_uid)
        *out_uid = (void *)(uintptr_t)uid;
    return base;
}

void nexus_mem_free_block(void *ptr)
{
    if (!ptr)
        return;
    for (int i = 0; i < g_mem_block_count; i++) {
        if (g_mem_blocks[i].ptr == ptr) {
            sceKernelFreeMemBlock(g_mem_blocks[i].uid);
            g_mem_blocks[i] = g_mem_blocks[g_mem_block_count - 1];
            g_mem_block_count--;
            return;
        }
    }
}

uint32_t nexus_jit_slow_read_b(uint32_t addr)
{
    return (uint32_t)(get_byte(addr) & 0xFFu);
}

uint32_t nexus_jit_slow_read_w(uint32_t addr)
{
    return (uint32_t)(get_word(addr) & 0xFFFFu);
}

uint32_t nexus_jit_slow_read_l(uint32_t addr)
{
    return (uint32_t)get_long(addr);
}

void nexus_jit_slow_write_b(uint32_t addr, uint32_t val)
{
    put_byte(addr, val & 0xFFu);
}

void nexus_jit_slow_write_w(uint32_t addr, uint32_t val)
{
    put_word(addr, val & 0xFFFFu);
}

void nexus_jit_slow_write_l(uint32_t addr, uint32_t val)
{
    put_long(addr, val);
}

uintptr_t nexus_jit_slow_getaddr(uint32_t addr)
{
    return (uintptr_t)get_real_address(addr);
}

}
