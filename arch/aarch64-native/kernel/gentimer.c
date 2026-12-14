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

uint32_t gentimer_ppi = GENTIMER_PPI;

/* Under a hypervisor (HVF, KVM) only the virtual timer is the guest's */
void gentimer_use_virtual(void)
{
    gentimer_ppi = GENTIMER_VIRT_PPI;
}

static inline void gentimer_arm(void)
{
    if (gentimer_ppi == GENTIMER_VIRT_PPI)
        __asm__ volatile("msr cntv_tval_el0, %0" :: "r"(gentimer_interval));
    else
        __asm__ volatile("msr cntp_tval_el0, %0" :: "r"(gentimer_interval));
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
    /* Reload the compare for the next quantum. */
    gentimer_arm();

#if defined(__AROSEXEC_SMP__)
    /* The PPI is banked: each core expires its own quantum, VBlank stays on core 0 */
    gentimer_sched_tick();

    if (GetCPUNumber() != 0)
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
    }

    __arm_arosintern.ARMI_IRQEnable(gentimer_ppi);

    gentimer_arm();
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
