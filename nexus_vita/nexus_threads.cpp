#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "SDL_thread.h"
#include "libco.h"
#include "vita/vita_port.h"

struct SDL_semaphore {
    SceUID uid;
};

struct SDL_Thread {
    SceUID uid;
    int (*fn)(void *);
    void *data;
    int status;
};

struct SDL_mutex {
    SceUID uid;
};

struct NexusCoThread {
    SceUID thread_uid;
    SceUID sem_uid;
    void (*entry)(void);
    int is_main;
    volatile int finished;
};

static NexusCoThread g_main_co = { -1, -1, NULL, 1, 0 };
static NexusCoThread *g_current_co = &g_main_co;

static int nexus_sdl_thread_entry(SceSize args, void *argp)
{
    (void)args;
    SDL_Thread *t = *(SDL_Thread **)argp;
    if (t && t->fn)
        t->status = t->fn(t->data);
    return 0;
}

static int nexus_co_thread_entry(SceSize args, void *argp)
{
    (void)args;
    NexusCoThread *co = *(NexusCoThread **)argp;
    sceKernelWaitSema(co->sem_uid, 1, NULL);
    if (co->entry)
        co->entry();
    co->finished = 1;
    sceKernelSignalSema(g_main_co.sem_uid, 1);
    return sceKernelExitDeleteThread(0);
}

extern "C" {

SDL_sem *SDL_CreateSemaphore(Uint32 initial_value)
{
    SDL_sem *s = (SDL_sem *)calloc(1, sizeof(SDL_sem));
    if (!s)
        return NULL;
    s->uid = sceKernelCreateSema("nexus_sem", 0, (int)initial_value, 0x7FFFFFFF, NULL);
    if (s->uid < 0) {
        free(s);
        return NULL;
    }
    return s;
}

void SDL_DestroySemaphore(SDL_sem *sem)
{
    if (!sem)
        return;
    if (sem->uid >= 0)
        sceKernelDeleteSema(sem->uid);
    free(sem);
}

int SDL_SemWait(SDL_sem *sem)
{
    if (!sem || sem->uid < 0)
        return -1;
    int r = sceKernelWaitSema(sem->uid, 1, NULL);
    __sync_synchronize();
    return r >= 0 ? 0 : -1;
}

int SDL_SemTryWait(SDL_sem *sem)
{
    if (!sem || sem->uid < 0)
        return -1;
    int r = sceKernelPollSema(sem->uid, 1);
    if (r < 0)
        return 1;
    __sync_synchronize();
    return 0;
}

int SDL_SemPost(SDL_sem *sem)
{
    if (!sem || sem->uid < 0)
        return -1;
    __sync_synchronize();
    return sceKernelSignalSema(sem->uid, 1) >= 0 ? 0 : -1;
}

Uint32 SDL_SemValue(SDL_sem *sem)
{
    if (!sem || sem->uid < 0)
        return 0;
    SceKernelSemaInfo info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (sceKernelGetSemaInfo(sem->uid, &info) < 0)
        return 0;
    return (Uint32)(info.currentCount > 0 ? info.currentCount : 0);
}

SDL_Thread *SDL_CreateThread(int (*fn)(void *), void *data)
{
    SDL_Thread *t = (SDL_Thread *)calloc(1, sizeof(SDL_Thread));
    if (!t)
        return NULL;
    t->fn = fn;
    t->data = data;
    t->uid = sceKernelCreateThread(
        "nexus_uae_thr",
        nexus_sdl_thread_entry,
        0x10000100,
        256 * 1024,
        0,
        SCE_KERNEL_CPU_MASK_USER_1 | SCE_KERNEL_CPU_MASK_USER_2,
        NULL);
    if (t->uid < 0) {
        free(t);
        return NULL;
    }
    SDL_Thread *ptr = t;
    if (sceKernelStartThread(t->uid, sizeof(ptr), &ptr) < 0) {
        sceKernelDeleteThread(t->uid);
        free(t);
        return NULL;
    }
    return t;
}

void SDL_WaitThread(SDL_Thread *thread, int *status)
{
    if (!thread)
        return;
    if (thread->uid >= 0) {
        sceKernelWaitThreadEnd(thread->uid, NULL, NULL);
        sceKernelDeleteThread(thread->uid);
    }
    if (status)
        *status = thread->status;
    free(thread);
}

SDL_mutex *SDL_CreateMutex(void)
{
    SDL_mutex *m = (SDL_mutex *)calloc(1, sizeof(SDL_mutex));
    if (!m)
        return NULL;
    m->uid = sceKernelCreateMutex("nexus_mtx", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL);
    if (m->uid < 0) {
        free(m);
        return NULL;
    }
    return m;
}

void SDL_DestroyMutex(SDL_mutex *mutex)
{
    if (!mutex)
        return;
    if (mutex->uid >= 0)
        sceKernelDeleteMutex(mutex->uid);
    free(mutex);
}

int SDL_LockMutex(SDL_mutex *mutex)
{
    if (!mutex || mutex->uid < 0)
        return -1;
    return sceKernelLockMutex(mutex->uid, 1, NULL) >= 0 ? 0 : -1;
}

int SDL_UnlockMutex(SDL_mutex *mutex)
{
    if (!mutex || mutex->uid < 0)
        return -1;
    return sceKernelUnlockMutex(mutex->uid, 1) >= 0 ? 0 : -1;
}

cothread_t co_active(void)
{
    if (g_main_co.sem_uid < 0)
        g_main_co.sem_uid = sceKernelCreateSema("nexus_co_main", 0, 0, 1, NULL);
    return (cothread_t)g_current_co;
}

cothread_t co_create(unsigned int heapsize, void (*entrypoint)(void))
{
    if (g_main_co.sem_uid < 0)
        g_main_co.sem_uid = sceKernelCreateSema("nexus_co_main", 0, 0, 1, NULL);

    unsigned int stack_size = heapsize;
    if (stack_size < 1024u * 1024u)
        stack_size = 1024u * 1024u;
    stack_size = (stack_size + 0xFFFu) & ~0xFFFu;

    NexusCoThread *co = (NexusCoThread *)calloc(1, sizeof(NexusCoThread));
    if (!co)
        return NULL;
    co->entry = entrypoint;
    co->sem_uid = sceKernelCreateSema("nexus_co_emu", 0, 0, 1, NULL);
    if (co->sem_uid < 0) {
        free(co);
        return NULL;
    }
    co->thread_uid = sceKernelCreateThread(
        "nexus_emu_core0",
        nexus_co_thread_entry,
        0x10000100,
        stack_size,
        0,
        SCE_KERNEL_CPU_MASK_USER_0,
        NULL);
    if (co->thread_uid < 0) {
        sceKernelDeleteSema(co->sem_uid);
        free(co);
        return NULL;
    }
    NexusCoThread *ptr = co;
    if (sceKernelStartThread(co->thread_uid, sizeof(ptr), &ptr) < 0) {
        sceKernelDeleteThread(co->thread_uid);
        sceKernelDeleteSema(co->sem_uid);
        free(co);
        return NULL;
    }
    return (cothread_t)co;
}

void co_delete(cothread_t cothread)
{
    NexusCoThread *co = (NexusCoThread *)cothread;
    if (!co || co->is_main)
        return;
    if (co->thread_uid >= 0) {
        if (co->finished)
            sceKernelWaitThreadEnd(co->thread_uid, NULL, NULL);
        sceKernelDeleteThread(co->thread_uid);
    }
    if (co->sem_uid >= 0)
        sceKernelDeleteSema(co->sem_uid);
    free(co);
}

void co_switch(cothread_t cothread)
{
    NexusCoThread *next = (NexusCoThread *)cothread;
    NexusCoThread *prev = g_current_co;
    if (!next || next == prev || next->finished)
        return;
    if (g_main_co.sem_uid < 0)
        g_main_co.sem_uid = sceKernelCreateSema("nexus_co_main", 0, 0, 1, NULL);
    g_current_co = next;
    sceKernelSignalSema(next->sem_uid, 1);
    sceKernelWaitSema(prev->sem_uid, 1, NULL);
}

}

static SceUID g_jit_block = -1;
static int g_vm_open = 0;
static int g_jit_alloc_bytes = 0;

void *vita_jit_alloc(int size)
{
    const int mb = 1024 * 1024;
    vita_jit_free();
    int req = (size + mb - 1) & ~(mb - 1);
    int tries[3] = { req, 4 * mb, 2 * mb };
    void *base = NULL;
    for (int i = 0; i < 3; i++) {
        int sz = tries[i];
        if (sz <= 0 || (i > 0 && sz >= req))
            continue;
        g_jit_block = sceKernelAllocMemBlockForVM("uae_jit", sz);
        if (g_jit_block >= 0) {
            if (sceKernelGetMemBlockBase(g_jit_block, &base) >= 0 && base) {
                g_jit_alloc_bytes = sz;
                break;
            }
            vita_jit_free();
            base = NULL;
        }
    }
    if (g_jit_block < 0 || !base)
        return NULL;
    if (!g_vm_open) {
        if (sceKernelOpenVMDomain() < 0) {
            vita_jit_free();
            return NULL;
        }
        g_vm_open = 1;
    }
    return base;
}

void vita_jit_free(void)
{
    if (g_jit_block >= 0)
        sceKernelFreeMemBlock(g_jit_block);
    g_jit_block = -1;
    g_jit_alloc_bytes = 0;
}

int vita_jit_capacity(void)
{
    return g_jit_alloc_bytes;
}

static unsigned g_syncs, g_sync_us;

static void vita_sync_range(uint8_t *start, uint8_t *stop)
{
    if (g_jit_block < 0 || !start || !stop || stop <= start)
        return;
    uintptr_t lo = ((uintptr_t)start) & ~(uintptr_t)31u;
    uintptr_t hi = (((uintptr_t)stop) + 31u) & ~(uintptr_t)31u;
    const unsigned t = sceKernelGetProcessTimeLow();
    sceKernelSyncVMDomain(g_jit_block, (void *)lo, hi - lo);
    g_sync_us += sceKernelGetProcessTimeLow() - t;
    g_syncs++;
}

static bool g_joining;
static uint8_t *g_join_start, *g_join_stop;

void vita_jit_sync(void *start, void *stop)
{
    uint8_t *a = (uint8_t *)start, *b = (uint8_t *)stop;
    if (!g_joining) {
        vita_sync_range(a, b);
    } else if (g_join_start && a <= g_join_stop + 512 && b + 512 >= g_join_start) {
        if (a < g_join_start) g_join_start = a;
        if (b > g_join_stop) g_join_stop = b;
    } else {
        if (g_join_start) vita_sync_range(g_join_start, g_join_stop);
        g_join_start = a;
        g_join_stop = b;
    }
}

void vita_jit_sync_begin(void) { g_joining = true; }

void vita_jit_sync_end(void)
{
    if (g_join_start) vita_sync_range(g_join_start, g_join_stop);
    g_join_start = g_join_stop = NULL;
    g_joining = false;
}

void vita_jit_stats(FILE *f)
{
    if (g_syncs) fprintf(f, "  jit: %u syncs, %u ms\n", g_syncs, g_sync_us / 1000);
    g_syncs = g_sync_us = 0;
}
