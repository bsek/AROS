/*
    Copyright (C) 2015-2026, The AROS Development Team. All rights reserved.

    Desc: Start the secondary cores, by PSCI or the spin-table as each
          /cpus node's enable-method says.
*/

#include <aros/types/spinlock_s.h>
#include <aros/kernel.h>

#include "kernel_base.h"

#include <proto/kernel.h>
#include <proto/exec.h>

#include <inttypes.h>

#include <strings.h>

#include "kernel_intern.h"
#include "kernel_debug.h"
#include "of_intern.h"
#include "kernel_cpu.h"
#include "tls.h"
#include "io.h"

#include "exec_platform.h"

#include "psci.h"

#undef D
#define D(x)

extern void mpcore_trampoline();
extern uint64_t mpcore_end;
extern uint64_t mpcore_pde;
extern spinlock_t startup_lock;

extern void cpu_Register(void);
extern struct Task *cpu_InitBootStrap(struct ExecBase *, cpuid_t);
extern void cpu_DisposeBootStrap(struct Task *, struct ExecBase *);
extern void aarch64_flush_cache(uintptr_t, uint32_t);
#if defined(__AROSEXEC_SMP__)
extern void core_IPIInit(void);

struct cpu_ipidata
{
    uint32_t    ipi_data[4];
};

static int smp_streq(const char *a, const char *b)
{
    while (*a && (*a == *b))
    {
        a++;
        b++;
    }
    return *a == *b;
}

/* A 64-bit cell pair, or a single cell */
static uint64_t smp_read_cells(void *prop)
{
    uint32_t *cells = dt_get_prop_value(prop);

    if (dt_get_prop_len(prop) >= 8)
        return ((uint64_t)AROS_BE2LONG(cells[0]) << 32) | AROS_BE2LONG(cells[1]);

    return AROS_BE2LONG(cells[0]);
}

/* KernelBase is a parameter: the global is still NULL here and
 * KrnSpinIsLocked uses whichever one is in scope. */
static int smp_wait_core(struct KernelBase *KernelBase)
{
    uint64_t now, deadline;

    /* The counter needs no SoC peripheral mapped */
    asm volatile("mrs %0, cntvct_el0" : "=r"(now));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(deadline));
    deadline += now;

    while (KrnSpinIsLocked(&startup_lock))
    {
        asm volatile("mrs %0, cntvct_el0" : "=r"(now));
        if (now > deadline)
            return 0;
    }

    return 1;
}
#endif

/* ARMI_Init for any platform that boots its cores the standard way */
void krnStartCPUs(APTR _kernelBase, APTR _sysBase)
{
    struct ExecBase *SysBase = (struct ExecBase *)_sysBase;
    struct KernelBase *KernelBase = (struct KernelBase *)_kernelBase;

    KrnSpinInit(&startup_lock);

#if defined(__AROSEXEC_SMP__)
    core_IPIInit();
#endif

    D(bug("[Kernel] %s()\n", __PRETTY_FUNCTION__));

#if !defined(__AROSEXEC_SMP__)
    /* Uniprocessor: leave the secondaries parked. Releasing them would
     * run a core into cpu_Register with no VBAR, no scheduler and
     * no-op spinlocks. */
    bug("[Kernel] Uniprocessor build - secondary cores left parked\n");
#else
    void *trampoline_src = mpcore_trampoline;
    uint32_t trampoline_length = (uintptr_t)&mpcore_end - (uintptr_t)mpcore_trampoline;
    /* Not bootmem: on the Pi 5 low memory belongs to BL31 */
    void *trampoline_dst = AllocMem(trampoline_length, MEMF_CLEAR);
    uint32_t trampoline_data_offset = (uintptr_t)&mpcore_pde - (uintptr_t)mpcore_trampoline;
    uint64_t *trampoline_data = (uint64_t *)(trampoline_dst + trampoline_data_offset);
    of_node_t *cpus, *node;
    uint64_t *cpu_stack;
    uint64_t tmp, self;
    tls_t   *__tls;
    int cpu = 0;

    /* Register the boot CPU as an IPI receiver first, or IPIs aimed
     * at it are dropped. Secondaries do it in cpu_Register. */
    if (__arm_arosintern.ARMI_InitCore)
        __arm_arosintern.ARMI_InitCore(_kernelBase, _sysBase);

    bug("[Kernel] Initialising Multicore System\n");
    D(bug("[Kernel] %s: Copy SMP trampoline from %p to %p (%d bytes)\n", __PRETTY_FUNCTION__, trampoline_src, trampoline_dst, trampoline_length));

    bcopy(trampoline_src, trampoline_dst, trampoline_length);

    /* TTBR0_EL1, TCR_EL1 and MAIR_EL1 for the secondary cores */
    asm volatile("mrs %0, ttbr0_el1" : "=r"(tmp));
    trampoline_data[0] = tmp;
    trampoline_data[1] = (uint64_t)cpu_Register;
    asm volatile("mrs %0, tcr_el1" : "=r"(tmp));
    trampoline_data[4] = tmp;
    asm volatile("mrs %0, mair_el1" : "=r"(tmp));
    trampoline_data[5] = tmp;

    asm volatile("mrs %0, mpidr_el1" : "=r"(self));
    self &= 0xff00ffffffULL;

    if ((cpus = dt_find_node("/cpus")) == NULL)
        return;

    /* Logical numbers follow the tree's order, the boot CPU being 0 */
    ForeachNode((struct List *)&cpus->on_children, node)
    {
        void *prop;
        const char *method;
        uint64_t mpidr;
        int psci;

        prop = dt_find_property(node, "device_type");
        if (!prop || !smp_streq(dt_get_prop_value(prop), "cpu"))
            continue;
        prop = dt_find_property(node, "reg");
        if (!prop || (dt_get_prop_len(prop) < 4))
            continue;
        if ((mpidr = smp_read_cells(prop)) == self)
            continue;

        if (++cpu >= AARCH64_MAXCPUS)
        {
            bug("[Kernel] CPU %s: more cores than the kernel handles, left parked\n", node->on_name);
            break;
        }

        prop = dt_find_property(node, "enable-method");
        method = prop ? (const char *)dt_get_prop_value(prop) : NULL;
        psci = method && smp_streq(method, "psci");

        if (psci && !psci_available())
        {
            bug("[Kernel] CPU #%02d: no PSCI conduit in the tree, left parked\n", cpu);
            continue;
        }
        if (!psci && !dt_find_property(node, "cpu-release-addr"))
        {
            bug("[Kernel] CPU #%02d: no way to start it in the tree, left parked\n", cpu);
            continue;
        }

        cpu_stack = (uint64_t *)AllocMem(AROS_STACKSIZE * sizeof(uint64_t), MEMF_CLEAR);
        trampoline_data[2] = (uint64_t)&cpu_stack[AROS_STACKSIZE - sizeof(IPTR)];

        __tls = (tls_t *)AllocMem(sizeof(tls_t) + sizeof(struct cpu_ipidata), MEMF_CLEAR);
        __tls->SysBase = _sysBase;
        __tls->KernelBase = _kernelBase;
        __tls->CPUNumber = cpu;     /* logical id - GetCPUNumber reads this */
        /* The core itself must not allocate before it has a task */
        if ((__tls->ThisTask = cpu_InitBootStrap(SysBase, cpu)) == NULL)
        {
            FreeMem(__tls, sizeof(tls_t) + sizeof(struct cpu_ipidata));
            FreeMem(cpu_stack, AROS_STACKSIZE * sizeof(uint64_t));
            continue;
        }
        aarch64_flush_cache(((uintptr_t)__tls) & ~63, 512);
        trampoline_data[3] = (uint64_t)__tls;

        D(bug("[Kernel] %s: Attempting to wake CPU #%02d (%s)\n", __PRETTY_FUNCTION__, cpu, psci ? "psci" : "spin-table"));

        aarch64_flush_cache((uintptr_t)trampoline_dst, 512);

        /* cpu_Register unlocks it once the core is up */
        KrnSpinLock(&startup_lock, NULL, SPINLOCK_MODE_WRITE);

        dsb();

        if (psci)
        {
            int64_t err = psci_cpu_on(mpidr, (uint64_t)(uintptr_t)trampoline_dst);

            if (err)
            {
                bug("[Kernel] CPU #%02d: PSCI CPU_ON failed (%d)\n", cpu, (int)err);
                KrnSpinUnLock(&startup_lock);
                cpu_DisposeBootStrap(__tls->ThisTask, SysBase);
                continue;
            }
        }
        else
        {
            /* The parked core polls with the MMU off, so the entry
             * address has to reach memory, not just our cache. */
            volatile uint64_t *release = (volatile uint64_t *)(uintptr_t)
                smp_read_cells(dt_find_property(node, "cpu-release-addr"));

            D(bug("[Kernel] %s: CPU #%02d release @ 0x%p\n", __PRETTY_FUNCTION__, cpu, release));

            *release = (uint64_t)(uintptr_t)trampoline_dst;
            aarch64_flush_cache(((uintptr_t)release) & ~63, 64);

            dsb();
            sev();
        }

        if (!smp_wait_core(KernelBase))
        {
            bug("[Kernel] CPU #%02d did not report in\n", cpu);
            KrnSpinUnLock(&startup_lock);
        }
    }
#endif /* __AROSEXEC_SMP__ */
}
