#ifndef ASM_TLS_H
#define ASM_TLS_H

#include <aros/config.h>

typedef struct tls
{
    struct ExecBase     *SysBase;
    void *              *KernelBase;    /* Base of kernel.resource */
    struct Task         *ThisTask;      /* Currently running task on this core */
    ULONG               ScheduleFlags;
    BYTE                IDNestCnt;
    BYTE                TDNestCnt;
    UWORD               Quantum;
    UWORD               Elapsed;
    ULONG               CPUNumber;      /* Logical id, set by the boot CPU;
                                         * MPIDR_EL1 is unreliable on Pi 3 */
} tls_t;

#define TLSSF_Quantum   (1 << 0)
#define TLSSF_Switch    (1 << 1)
#define TLSSF_Dispatch  (1 << 2)
#define TLSSF_Park      (1 << 3)        /* Wait() asks the next switch to park the task */
#define TLSSF_Evict     (1 << 4)        /* the task this CPU ran last was evicted and may be freed */

#define TLS_OFFSET(name) ((char *)&(((tls_t *)0)->name)-(char *)0)

/* AArch64: Use TPIDR_EL1 system register for TLS pointer */

#define TLS_PTR_GET() \
    ({ \
        tls_t *__tls; \
        asm volatile("mrs %0, tpidr_el1":"=r"(__tls)); \
        __tls;  \
    })

#if defined(__AROSEXEC_SMP__)
/* Masked: a task moved to another CPU between the two reads would get the
 * field of the CPU it left. */
#define TLS_GET(name) \
    ({ \
        tls_t *__tls; \
        unsigned long __daif; \
        asm volatile("mrs %0, daif\n\tmsr daifset, #3\n\tmrs %1, tpidr_el1" \
                     : "=&r"(__daif), "=r"(__tls) : : "memory"); \
        typeof(__tls -> name) __ret = (__tls -> name); \
        asm volatile("msr daif, %0" : : "r"(__daif) : "memory"); \
        __ret;  \
    })
#else
#define TLS_GET(name) \
    ({ \
        tls_t *__tls; \
        asm volatile("mrs %0, tpidr_el1":"=r"(__tls)); \
        typeof(__tls -> name) __ret = (__tls -> name); \
        __ret;  \
    })
#endif

#define TLS_SET(name, val) \
    do { \
        tls_t *__tls; \
        asm volatile("mrs %0, tpidr_el1":"=r"(__tls)); \
        (__tls -> name) = val; \
    } while(0);

/* ThisTask is mirrored in TPIDRRO_EL0: one read, no migration window. */
#define THISTASK_SET(val) \
    do { \
        void *__val = (val); \
        TLS_SET(ThisTask, __val); \
        asm volatile("msr tpidrro_el0, %0" : : "r"(__val) : "memory"); \
    } while (0)

#if defined(THISTASK_CHECK)
/* Debug: trap (brk #0x7a) if the mirror differs from the TLS field */
#define THISTASK_GET() \
    ({ \
        void *__t, *__c; \
        unsigned long __daif; \
        asm volatile("mrs %0, daif\n\tmsr daifset, #3\n\tmrs %1, tpidrro_el0" \
                     : "=&r"(__daif), "=r"(__t) : : "memory"); \
        __c = TLS_PTR_GET()->ThisTask; \
        if (__c != __t) \
            asm volatile("brk #0x7a"); \
        asm volatile("msr daif, %0" : : "r"(__daif) : "memory"); \
        __t; \
    })
#else
#define THISTASK_GET() \
    ({ \
        void *__t; \
        asm volatile("mrs %0, tpidrro_el0" : "=r"(__t)); \
        __t; \
    })
#endif

#endif
