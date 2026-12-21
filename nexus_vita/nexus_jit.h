#ifndef NEXUS_JIT_H
#define NEXUS_JIT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NexusJitMap {
    uintptr_t read[65536];
    uintptr_t write[65536];
    uintptr_t addr[65536];
    uintptr_t fpu_off[65536];
} NexusJitMap;

extern NexusJitMap nexus_jit_map;

void *nexus_jit_alloc(size_t size);
void nexus_jit_free(void *ptr, size_t size);
void nexus_jit_sync_begin(void);
void nexus_jit_sync_end(void);
void nexus_jit_flush_icache(void *start, void *stop);
void nexus_jit_reset_map(void);
void nexus_jit_map_bank(void *bank_ptr, int start, int size);
void nexus_jit_map_all(void);

void *nexus_mem_alloc_block(const char *name, size_t size, void **out_uid);
void nexus_mem_free_block(void *ptr);

uint32_t nexus_jit_slow_read_b(uint32_t addr);
uint32_t nexus_jit_slow_read_w(uint32_t addr);
uint32_t nexus_jit_slow_read_l(uint32_t addr);
void nexus_jit_slow_write_b(uint32_t addr, uint32_t val);
void nexus_jit_slow_write_w(uint32_t addr, uint32_t val);
void nexus_jit_slow_write_l(uint32_t addr, uint32_t val);
uintptr_t nexus_jit_slow_getaddr(uint32_t addr);

#ifdef __cplusplus
}
#endif

#endif
