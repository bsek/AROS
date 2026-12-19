/*
    Copyright (C) 1995-2026, The AROS Development Team. All rights reserved.

    C99 function malloc().
*/

#include "__stdc_intbase.h"
#include "__memalign.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <proto/task.h>
#include <aros/symbolsets.h>
#include <aros/libcall.h>
#include <aros/debug.h>

#include "debug.h"

/* Pool lock: spins, hands off to one queued waiter (next), nests for
   memory handlers. */
#if defined(__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4)
#define MEMLOCK_FAST    100
#define MEMLOCK_SPIN    2000

#if defined(__aarch64__)
#define CPU_RELAX() __asm__ __volatile__("yield" ::: "memory")
#elif defined(__i386__) || defined(__x86_64__)
#define CPU_RELAX() __asm__ __volatile__("pause" ::: "memory")
#else
#define CPU_RELAX() __asm__ __volatile__("" ::: "memory")
#endif

static void ml_guard(struct __stdc_memlock *l)
{
    Forbid();
    while (__atomic_exchange_n(&l->guard, 1, __ATOMIC_ACQUIRE))
        CPU_RELAX();
}

static void ml_unguard(struct __stdc_memlock *l)
{
    __atomic_store_n(&l->guard, 0, __ATOMIC_RELEASE);
    Permit();
}

static BOOL ml_take(struct __stdc_memlock *l, struct Task *me)
{
    if (__atomic_load_n(&l->grant, __ATOMIC_ACQUIRE) == me)
        return TRUE;
    return !l->held && !__atomic_exchange_n(&l->held, 1, __ATOMIC_ACQUIRE);
}

/* Under the guard. One signal per sleep, so next can wait for each */
static void ml_wake(struct __stdc_memlock *l)
{
    if (__atomic_load_n(&l->asleep, __ATOMIC_ACQUIRE)) {
        l->asleep = 0;
        Signal(l->next, SIGF_SINGLE);
    }
}

static void mem_lock(struct __stdc_memctx *ctx)
{
    struct __stdc_memlock *l = &ctx->lock;
    struct Task *me = FindTask(NULL);
    BOOL armed = FALSE, signalled;
    int i;

    if (l->owner == me) {
        l->nest++;
        return;
    }
    for (i = 0; i < MEMLOCK_SPIN; i++) {
        if (ml_take(l, me))
            goto locked;
        if (i >= MEMLOCK_FAST && l->sleep.ss_QueueCount < 0
                && AttemptSemaphore(&l->sleep))
            goto next;
        CPU_RELAX();
    }
    ObtainSemaphore(&l->sleep);

next:
    l->next = me;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    for (i = 0; i < MEMLOCK_SPIN; i++) {
        if (ml_take(l, me))
            goto taken;
        CPU_RELAX();
    }
    armed = TRUE;
    for (;;) {
        __atomic_store_n(&l->asleep, 1, __ATOMIC_RELEASE);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        if (ml_take(l, me))
            break;
        Wait(SIGF_SINGLE);
    }

taken:
    ml_guard(l);
    signalled = armed && !l->asleep;
    l->next = NULL;
    l->asleep = 0;
    ml_unguard(l);
    l->grant = NULL;
    /* Take the signal (maybe still on its way by IPI) sent for this sleep */
    if (signalled)
        Wait(SIGF_SINGLE);
    ReleaseSemaphore(&l->sleep);

locked:
    l->owner = me;
    l->nest = 1;
}

static void mem_unlock(struct __stdc_memctx *ctx)
{
    struct __stdc_memlock *l = &ctx->lock;

    if (--l->nest > 0)
        return;
    l->owner = NULL;
    if (l->next) {
        ml_guard(l);
        if (l->next) {
            /* held stays set */
            __atomic_store_n(&l->grant, l->next, __ATOMIC_RELEASE);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            ml_wake(l);
            ml_unguard(l);
            return;
        }
        ml_unguard(l);
    }
    __atomic_store_n(&l->held, 0, __ATOMIC_RELEASE);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    /* next may have gone to sleep since we looked */
    if (l->asleep) {
        ml_guard(l);
        ml_wake(l);
        ml_unguard(l);
    }
}

static BOOL mem_locked_by_me(struct __stdc_memctx *ctx)
{
    return ctx->lock.owner == FindTask(NULL);
}
#else
static void mem_lock(struct __stdc_memctx *ctx)
{
    ObtainSemaphore(&ctx->lock.sleep);
}

static BOOL mem_locked_by_me(struct __stdc_memctx *ctx)
{
    return ctx->lock.sleep.ss_Owner == FindTask(NULL);
}

static void mem_unlock(struct __stdc_memctx *ctx)
{
    ReleaseSemaphore(&ctx->lock.sleep);
}
#endif

/* Each task keeps freed blocks of up to TC_MAXSIZE bytes in a cache of its
   own, so most calls take no lock. Blocks are still single pool
   allocations, any task of the program may free them. */
#define TC_MAXSIZE      1024
#define TC_CLASSES      20
#define TC_BYTES        4096

struct __stdc_tcache {
    struct MinNode          node;
    struct Task             *task;
    struct __stdc_memctx    *ctx;
    UBYTE                   *bin[TC_CLASSES];
    UWORD                   count[TC_CLASSES];
};

static LONG __stdc_tcslot;

/* Steps of 16 bytes up to 128, then four per power of two */
static inline int tc_class(size_t size)
{
    int shift;

    if (size <= 128)
        return size ? (size - 1) >> 4 : 0;
    shift = (int)(sizeof(unsigned long) * 8 - 1) - __builtin_clzl(size - 1);
    return 4 + ((shift - 7) << 2) + (int)((size - 1) >> (shift - 2));
}

static inline size_t tc_size(int c)
{
    if (c < 8)
        return (size_t)(c + 1) << 4;
    return (size_t)((c & 3) + 5) << ((c >> 2) + 3);
}

static inline int tc_cap(int c)
{
    size_t n = TC_BYTES / tc_size(c);

    return n > 32 ? 32 : (n < 4 ? 4 : (int)n);
}

#define TC_NEXT(blk) (*(UBYTE **)((blk) + MALLOC_HDRSIZE))

/* Call with ctx->lock held */
static void tc_drop(struct __stdc_memctx *ctx, struct __stdc_tcache *tc)
{
    UBYTE *blk;
    int c;

    for (c = 0; c < TC_CLASSES; c++) {
        while ((blk = tc->bin[c])) {
            tc->bin[c] = TC_NEXT(blk);
            FreePooled(ctx->pool, blk, tc_size(c) + MALLOC_HDRSIZE);
        }
    }
    Remove((struct Node *)tc);
    tc->ctx = NULL;
    FreePooled(ctx->pool, tc, sizeof(*tc));
}

static struct __stdc_tcache *tc_new(struct __stdc_memctx *ctx, struct Task *me)
{
    struct __stdc_tcache *tc, *it;

    /* Tasks without storage slots use the pool directly */
    if (!SetTaskStorageSlot(__stdc_tcslot, 0))
        return NULL;

    mem_lock(ctx);
    tc = NULL;
    ForeachNode(&ctx->tcaches, it) {
        if (it->task == me) {
            tc = it;
            break;
        }
    }
    if (!tc) {
        tc = AllocPooled(ctx->pool, sizeof(*tc));
        if (tc) {
            memset(tc, 0, sizeof(*tc));
            tc->task = me;
            tc->ctx = ctx;
            AddTail((struct List *)&ctx->tcaches, (struct Node *)tc);
        }
    }
    mem_unlock(ctx);

    if (tc)
        SetTaskStorageSlot(__stdc_tcslot, (IPTR)tc);
    return tc;
}

/* Only malloc() creates a cache: free() must not allocate */
static struct __stdc_tcache *tc_get(struct __stdc_memctx *ctx, BOOL create)
{
    struct Task *me = FindTask(NULL);
    struct __stdc_tcache *tc;

    if (__stdc_tcslot <= 0)
        return NULL;
    tc = (struct __stdc_tcache *)GetTaskStorageSlot(__stdc_tcslot);
    if (tc && tc->ctx == ctx && tc->task == me)
        return tc;
    return create ? tc_new(ctx, me) : NULL;
}

/* Returns one block and puts up to half a cache more in the bin */
static UBYTE *tc_refill(struct __stdc_memctx *ctx, struct __stdc_tcache *tc, int c)
{
    ULONG bytes = tc_size(c) + MALLOC_HDRSIZE;
    int n = tc ? tc_cap(c) / 2 : 0;
    UBYTE *mem, *blk;

    mem_lock(ctx);
    mem = AllocPooled(ctx->pool, bytes);
    while (mem && --n > 0 && (blk = AllocPooled(ctx->pool, bytes))) {
        TC_NEXT(blk) = tc->bin[c];
        tc->bin[c] = blk;
        tc->count[c]++;
    }
    mem_unlock(ctx);

    return mem;
}

/* free() of a block with a size in its header */
void __stdc_free_block(struct StdCIntBase *StdCBase, UBYTE *mem, size_t size)
{
    struct __stdc_memctx *ctx = StdCBase->memctx;

    if (size <= TC_MAXSIZE) {
        int c = tc_class(size);
        struct __stdc_tcache *tc = tc_get(ctx, FALSE);

        if (tc) {
            TC_NEXT(mem) = tc->bin[c];
            tc->bin[c] = mem;
            if (++tc->count[c] > tc_cap(c)) {
                /* Give half back */
                mem_lock(ctx);
                while (tc->count[c] > tc_cap(c) / 2) {
                    mem = tc->bin[c];
                    tc->bin[c] = TC_NEXT(mem);
                    tc->count[c]--;
                    FreePooled(ctx->pool, mem, tc_size(c) + MALLOC_HDRSIZE);
                }
                mem_unlock(ctx);
            }
            return;
        }
        size = tc_size(c);
    }

    mem_lock(ctx);
    FreePooled(ctx->pool, mem, size + MALLOC_HDRSIZE);
    mem_unlock(ctx);
}

/*****************************************************************************

    NAME */
#include <stdlib.h>

        void *malloc (

/*  SYNOPSIS */
        size_t size)

/*  FUNCTION
        Allocate size bytes of memory and return the address of the
        first byte.

    INPUTS
        size - How much memory to allocate.

    RESULT
        A pointer to the allocated memory or NULL. If you don't need the
        memory anymore, you can pass this pointer to free(). If you don't,
        the memory will be freed for you when the application exits.

    NOTES

    EXAMPLE

    BUGS

    SEE ALSO
        free()

    INTERNALS

******************************************************************************/
{
    struct StdCIntBase *StdCBase = (struct StdCIntBase *)__aros_getbase_StdCBase();
    struct __stdc_memctx *ctx = StdCBase->memctx;
    UBYTE *mem = NULL;

    /* Guard against (size + header) wrapping size_t, which would otherwise
       under-allocate the block and let the caller overrun it. */
    if(size > SIZE_MAX - MALLOC_HDRSIZE) {
        errno = ENOMEM;
        return NULL;
    }

    /* Allocate the memory */
    if(size <= TC_MAXSIZE) {
        int c = tc_class(size);
        struct __stdc_tcache *tc = tc_get(ctx, TRUE);

        if(tc && (mem = tc->bin[c])) {
            tc->bin[c] = TC_NEXT(mem);
            tc->count[c]--;
        } else
            mem = tc_refill(ctx, tc, c);
    } else {
        mem_lock(ctx);
        mem = AllocPooled(ctx->pool, size + MALLOC_HDRSIZE);
        mem_unlock(ctx);
    }
    if(mem) {
        *((size_t *)mem) = size;
        mem += MALLOC_HDRSIZE;
    } else
        errno = ENOMEM;

    return mem;

} /* malloc */


/* Besides the program's own base, stdcio opens a stdc base of its own, and
   so does posixc for pthread workers and the vfork() child. All bases of one
   program share one pool, so memory may cross between them. The pool is
   found through a task storage slot and dies with its last base. */
extern APTR TaskResBase;
static LONG __stdc_memslot;
static struct MinList __stdc_memctxs;
static struct SignalSemaphore __stdc_memsem;

static APTR __stdc_retaddr(struct Task *task)
{
    if(task->tc_Node.ln_Type != NT_PROCESS)
        return NULL;
    return ((struct Process *)task)->pr_ReturnAddr;
}

/* Slots may name a context that has since been freed */
static BOOL __stdc_memctx_live(struct __stdc_memctx *ctx)
{
    struct __stdc_memctx *it;

    if(ctx) {
        ForeachNode(&__stdc_memctxs, it) {
            if(it == ctx)
                return TRUE;
        }
    }
    return FALSE;
}

int __init_memstuff(struct StdCIntBase *StdCBase)
{
    struct Task *me = FindTask(NULL);
    struct __stdc_memctx *ctx;

    D(bug("[%s] %s: task(0x%p), StdCBase(0x%p)\n", STDCNAME, __func__,
          me, StdCBase
         ));

    ObtainSemaphore(&__stdc_memsem);

    /* A program started by RunCommand() sees its caller's slot */
    ctx = NULL;
    if(__stdc_memslot > 0)
        ctx = (struct __stdc_memctx *)GetTaskStorageSlot(__stdc_memslot);
    if(!__stdc_memctx_live(ctx)
            || (ctx->task == me && ctx->retaddr != __stdc_retaddr(me)))
        ctx = NULL;

    if(!ctx) {
        ctx = AllocMem(sizeof(*ctx), MEMF_PUBLIC | MEMF_CLEAR);
        if(ctx) {
            ctx->pool = CreatePool(MEMF_ANY, 65536L, 4096L);
            if(ctx->pool) {
                InitSemaphore(&ctx->lock.sleep);
                NEWLIST((struct List *)&ctx->tcaches);
                ctx->task = me;
                ctx->retaddr = __stdc_retaddr(me);
                AddTail((struct List *)&__stdc_memctxs, (struct Node *)ctx);
                if(__stdc_memslot > 0)
                    SetTaskStorageSlot(__stdc_memslot, (IPTR)ctx);
            } else {
                FreeMem(ctx, sizeof(*ctx));
                ctx = NULL;
            }
        }
    }
    if(ctx)
        ctx->refcnt++;

    ReleaseSemaphore(&__stdc_memsem);

    StdCBase->memctx = ctx;
    StdCBase->mempool = ctx ? ctx->pool : NULL;

    D(bug("[%s] %s: StdCBase->mempool(0x%p)\n", STDCNAME, __func__, StdCBase->mempool));

    return ctx != NULL;
}


void __exit_memstuff(struct StdCIntBase *StdCBase)
{
    struct __stdc_memctx *ctx = StdCBase->memctx;
    struct __stdc_tcache *tc, *it;
    struct Task *me = FindTask(NULL);

    D(bug("[%s] %s: task(0x%p), StdCBase(0x%p), acb_mempool(0x%p)\n", STDCNAME, __func__,
          me, StdCBase, StdCBase->mempool
         ));

    if(!ctx)
        return;

    /* A pthread worker closes its bases at exit: return its cache. Not
       from a memory handler inside malloc(), which still uses it, and not
       under __stdc_memsem, which such a handler may wait for. */
    if(!mem_locked_by_me(ctx)) {
        tc = NULL;
        mem_lock(ctx);
        ForeachNode(&ctx->tcaches, it) {
            if(it->task == me) {
                tc = it;
                break;
            }
        }
        if(tc)
            tc_drop(ctx, tc);
        mem_unlock(ctx);
        if(tc && GetTaskStorageSlot(__stdc_tcslot) == (IPTR)tc)
            SetTaskStorageSlot(__stdc_tcslot, 0);
    }

    ObtainSemaphore(&__stdc_memsem);
    if(--ctx->refcnt == 0) {
        /* Slots of other tasks may still name these caches */
        ForeachNode(&ctx->tcaches, it)
            it->ctx = NULL;
        Remove((struct Node *)ctx);
        if(__stdc_memslot > 0 && GetTaskStorageSlot(__stdc_memslot) == (IPTR)ctx)
            SetTaskStorageSlot(__stdc_memslot, 0);
        DeletePool(ctx->pool);
        FreeMem(ctx, sizeof(*ctx));
    }
    ReleaseSemaphore(&__stdc_memsem);

    StdCBase->memctx = NULL;
    StdCBase->mempool = NULL;
}


static int __init_memslot(struct StdCIntBase *StdCBase)
{
    NEWLIST((struct List *)&__stdc_memctxs);
    InitSemaphore(&__stdc_memsem);
    /* Without a slot (0) every base keeps a pool of its own */
    __stdc_memslot = AllocTaskStorageSlot();
    __stdc_tcslot = AllocTaskStorageSlot();

    return 1;
}


static int __exit_memslot(struct StdCIntBase *StdCBase)
{
    if(__stdc_memslot > 0)
        FreeTaskStorageSlot(__stdc_memslot);
    __stdc_memslot = 0;
    if(__stdc_tcslot > 0)
        FreeTaskStorageSlot(__stdc_tcslot);
    __stdc_tcslot = 0;

    return 1;
}

/*****************************************************************************

    NAME */
        AROS_LH1(void, __stdc_inherit_mempool,

/*  SYNOPSIS */
        AROS_LHA(int, inherit, D0),

/*  LOCATION */
        struct StdCIntBase *, StdCBase, 22, StdC)

/*  FUNCTION
        Decide which pool the stdc.library bases this task opens from now
        on will use.

    INPUTS
        inherit - non-zero to share the pool of the task that created this
                  one, zero to have the next base create a pool of its own.

    RESULT
        -

    NOTES
        This function is private to the C runtime. posixc.library calls it
        for pthread workers and for the vfork() child, which belong to the
        program of their creator. Any stdc.library base may be used for the
        call. Available from stdc.library 0.50.

    EXAMPLE

    BUGS

    SEE ALSO

    INTERNALS

******************************************************************************/
{
    AROS_LIBFUNC_INIT

    struct __stdc_memctx *ctx = NULL;

    if(__stdc_memslot <= 0)
        return;

    ObtainSemaphore(&__stdc_memsem);
    if(inherit) {
        ctx = (struct __stdc_memctx *)GetParentTaskStorageSlot(__stdc_memslot);
        if(!__stdc_memctx_live(ctx))
            ctx = NULL;
    }
    SetTaskStorageSlot(__stdc_memslot, (IPTR)ctx);
    ReleaseSemaphore(&__stdc_memsem);

    AROS_LIBFUNC_EXIT
} /* __stdc_inherit_mempool */

ADD2OPENLIB(__init_memstuff, 0);
ADD2CLOSELIB(__exit_memstuff, 0);
ADD2INITLIB(__init_memslot, 0);
ADD2EXPUNGELIB(__exit_memslot, 0);
