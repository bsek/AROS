#ifndef AROS_AARCH64_PLATFORMTIMER_H
#define AROS_AARCH64_PLATFORMTIMER_H

/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: The ARM generic timer as shared between kernel.resource and
          timer.device (KrnGetSystemAttr(KATTR_PlatformTimer)).
*/

#include <exec/types.h>

/*
 * The kernel keeps its periodic tick on each core's timer. timer.device
 * may ask for one earlier wakeup: it stores the absolute counter value
 * (0 = none) in kpt_Deadline and calls KrnPlatformTimerArm(). When that
 * time comes, the core whose timer fires runs the handlers of kpt_IRQ.
 * Called with interrupts disabled.
 */
struct KrnPlatformTimer
{
    volatile UQUAD  kpt_Deadline;
    ULONG           kpt_IRQ;
    ULONG           kpt_Frequency;
    ULONG           kpt_Virtual;    /* CNTV rather than CNTP */
};

/* CNTVCT for both: a hypervisor may trap CNTPCT, and without one CNTVOFF is 0 */
static inline UQUAD KrnPlatformTimerRead(void)
{
    UQUAD v;

    asm volatile("isb; mrs %0, cntvct_el0" : "=r"(v));
    return v;
}

/* Bring this core's compare forward if the deadline is earlier */
static inline void KrnPlatformTimerArm(struct KrnPlatformTimer *kpt)
{
    UQUAD d = kpt->kpt_Deadline, cur;

    if (!d)
        return;

    if (kpt->kpt_Virtual)
    {
        asm volatile("mrs %0, cntv_cval_el0" : "=r"(cur));
        if ((QUAD)(d - cur) < 0)
            asm volatile("msr cntv_cval_el0, %0; isb" :: "r"(d));
    }
    else
    {
        asm volatile("mrs %0, cntp_cval_el0" : "=r"(cur));
        if ((QUAD)(d - cur) < 0)
            asm volatile("msr cntp_cval_el0, %0; isb" :: "r"(d));
    }
}

#endif /* !AROS_AARCH64_PLATFORMTIMER_H */
