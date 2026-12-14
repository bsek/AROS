/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Scheduler heartbeat from the ARM generic timer (CNTP), for
          platforms whose interrupt controller delivers its PPI.
*/

#include <aros/kernel.h>

#include "kernel_base.h"

#include <proto/kernel.h>
#include <proto/exec.h>

#include <inttypes.h>
#include <hardware/intbits.h>

#include "kernel_intern.h"
#include "kernel_debug.h"
#include "kernel_cpu.h"
#include "kernel_interrupts.h"
#include "kernel_intr.h"
#include "tls.h"

#include "exec_platform.h"

#include "gentimer.h"

#define DTIMER(x)

#define GENTIMER_HZ     50

static uint64_t gentimer_interval;
/* Each core's next tick, in counter ticks */
static uint64_t gentimer_next[AARCH64_MAXCPUS];

uint32_t gentimer_ppi = GENTIMER_PPI;

/* Shared with timer.device, see <aros/aarch64/platformtimer.h> */
struct KrnPlatformTimer gentimer_kpt = { 0, GENTIMER_PPI, 0, 0 };

/* Under a hypervisor (HVF, KVM) only the virtual timer is the guest's */
void gentimer_use_virtual(void)
{
    gentimer_ppi = GENTIMER_VIRT_PPI;
    gentimer_kpt.kpt_IRQ = GENTIMER_VIRT_PPI;
    gentimer_kpt.kpt_Virtual = 1;
}

static inline uint32_t gentimer_cpu(void)
{
#if defined(__AROSEXEC_SMP__)
    return GetCPUNumber();
#else
    return 0;
#endif
}

/* Compare for the earlier of this core's tick and timer.device's deadline */
static inline void gentimer_arm(uint32_t cpu)
{
    uint64_t when = gentimer_next[cpu];
    uint64_t d = gentimer_kpt.kpt_Deadline;

    if (d && (int64_t)(d - when) < 0)
        when = d;

    if (gentimer_ppi == GENTIMER_VIRT_PPI)
        __asm__ volatile("msr cntv_cval_el0, %0; isb" :: "r"(when));
    else
        __asm__ volatile("msr cntp_cval_el0, %0; isb" :: "r"(when));
}

#if defined(__AROSEXEC_SMP__)
/* The quantum bookkeeping of a tick, without the rearm */
void gentimer_sched_tick(void)
{
    tls_t *__tls;

    /* Not gated on IDNESTCOUNT: a task busy-looping in short Disable
     * windows must still expire its quantum. */
    if (!SysBase || !KernelBase)
        return;

    /* Per-CPU TLS, owning core only, so no atomics. */
    __tls = TLS_PTR_GET();
    if (__tls->Elapsed)
        __tls->Elapsed--;
    if (__tls->Elapsed == 0)
        __tls->ScheduleFlags |= (TLSSF_Quantum | TLSSF_Switch);

    /* Every core ticks here, so every core has a load (KATTR_CPULoad) */
    core_CPULoadTick();
}
#endif

void gentimer_tick(void)
{
    struct KrnPlatformTimer *kpt = &gentimer_kpt;
    uint32_t cpu = gentimer_cpu();
    uint64_t now = KrnPlatformTimerRead();
    uint64_t d = kpt->kpt_Deadline;

    /* timer.device's deadline: it sets the next one from its handler */
    if (d && KernelBase && (int64_t)(now - d) >= 0)
    {
        krnRunIRQHandlers(KernelBase, kpt->kpt_IRQ);
        now = KrnPlatformTimerRead();
    }

    if ((int64_t)(now - gentimer_next[cpu]) < 0)
    {
        gentimer_arm(cpu);
        return;
    }

    gentimer_next[cpu] += gentimer_interval;
    if ((int64_t)(gentimer_next[cpu] - now) <= 0)
        gentimer_next[cpu] = now + gentimer_interval;
    gentimer_arm(cpu);

#if defined(__AROSEXEC_SMP__)
    /* The PPI is banked: each core expires its own quantum, VBlank stays on core 0 */
    gentimer_sched_tick();

    if (cpu != 0)
        return;
#endif

    if (SysBase && (IDNESTCOUNT_GET < 0))
        core_Cause(INTB_VERTB, 1L << INTB_VERTB);

    /* Without this TaskTag_CPUUsage never advances */
    core_TaskCPUUsage();
}

/* ARMI_GetTime: microseconds of the system counter */
uint64_t gentimer_get_time(void)
{
    uint64_t cnt, freq;

    /* CNTVCT: a hypervisor may trap CNTPCT; with CNTVOFF 0 they agree */
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(cnt));
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq));

    /* Split, so cnt * 1000000 cannot overflow */
    return (cnt / freq) * 1000000 + ((cnt % freq) * 1000000) / freq;
}

/* The timer and its PPI are per core */
void gentimer_init_core(void)
{
    if (!gentimer_interval)
    {
        uint64_t freq;

        __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq));
        gentimer_interval = freq / GENTIMER_HZ;
        gentimer_kpt.kpt_Frequency = (ULONG)freq;
    }

    __arm_arosintern.ARMI_IRQEnable(gentimer_ppi);

    gentimer_next[gentimer_cpu()] = KrnPlatformTimerRead() + gentimer_interval;
    gentimer_arm(gentimer_cpu());
    if (gentimer_ppi == GENTIMER_VIRT_PPI)
        __asm__ volatile("msr cntv_ctl_el0, %0" :: "r"((uint64_t)1));
    else
        __asm__ volatile("msr cntp_ctl_el0, %0" :: "r"((uint64_t)1));
}

APTR gentimer_init(APTR _kernelBase)
{
    DTIMER(bug("[Kernel] %s\n", __func__));

    gentimer_init_core();

    /* No IntrNode: the interrupt controller dispatches the tick directly */
    return _kernelBase;
}
