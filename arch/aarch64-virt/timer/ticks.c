/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Hardware management routines for the virt-aarch64 timer.

    The ARM generic timer's counter is the EClock. Each core's timer
    belongs to kernel.resource, which keeps its tick on it; timer.device
    places the next MICROHZ expiry in the shared descriptor and brings
    the compare forward when that is earlier.
*/

#include <aros/debug.h>

#include <proto/exec.h>
#include <proto/execlock.h>

#include "timer_intern.h"
#include "timer_macros.h"

static inline ULONG tick2usec(struct TimerBase *TimerBase, ULONG tick)
{
    return (ULONG)(((UQUAD)tick * 1000000ULL) / TimerBase->tb_eclock_rate);
}

/* Add 'diff' counter ticks to a timeval whose fraction of second is kept in 'frac' */
static void addticks(struct TimerBase *TimerBase, struct timeval *time, ULONG *frac, UQUAD diff)
{
    UQUAD f = *frac + diff;

    if (f >= TimerBase->tb_eclock_rate)
    {
        time->tv_secs += (ULONG)(f / TimerBase->tb_eclock_rate);
        f %= TimerBase->tb_eclock_rate;
    }
    *frac = (ULONG)f;
    time->tv_micro = tick2usec(TimerBase, (ULONG)f);
}

void EClockUpdate(struct TimerBase *TimerBase)
{
    UQUAD now = KrnPlatformTimerRead();
    UQUAD diff = now - TimerBase->tb_Platform.tb_LastTime;

    TimerBase->tb_Platform.tb_LastTime = now;
    TimerBase->tb_ticks_total += diff;
    addticks(TimerBase, &TimerBase->tb_CurrentTime, &TimerBase->tb_ticks_sec, diff);
    addticks(TimerBase, &TimerBase->tb_Elapsed, &TimerBase->tb_ticks_elapsed, diff);
}

void EClockSet(struct TimerBase *TimerBase)
{
    TimerBase->tb_ticks_sec   = (ULONG)(((UQUAD)TimerBase->tb_CurrentTime.tv_micro *
                                         TimerBase->tb_eclock_rate) / 1000000ULL);
    TimerBase->tb_ticks_total = TimerBase->tb_ticks_sec +
                                (UQUAD)TimerBase->tb_CurrentTime.tv_secs * TimerBase->tb_eclock_rate;
    TimerBase->tb_Platform.tb_LastTime = KrnPlatformTimerRead();
}

/*
 * Ask for a wakeup at the first MICROHZ request. Called with interrupts
 * disabled, from BeginIO and from the timer interrupt.
 */
void Timer0Setup(struct TimerBase *TimerBase)
{
#if defined(__AROSEXEC_SMP__)
    struct ExecLockBase *ExecLockBase = TimerBase->tb_ExecLockBase;
#endif
    struct KrnPlatformTimer *kpt = TimerBase->tb_Platform.tb_KPT;
    struct timerequest *tr;
    UQUAD deadline = 0, last;

#if defined(__AROSEXEC_SMP__)
    /* Exclusive up to the deadline write, or another core can overwrite
     * our deadline with one computed from an older list */
    if (ExecLockBase)
        ObtainLock(TimerBase->tb_ListLock, SPINLOCK_MODE_WRITE, 0);
#endif
    if ((tr = (struct timerequest *)GetHead(&TimerBase->tb_Lists[TL_MICROHZ])) != NULL)
    {
        struct timeval time;

        time.tv_micro = tr->tr_time.tv_micro;
        time.tv_secs  = tr->tr_time.tv_secs;

        TimerClockLock(TimerBase);
        EClockUpdate(TimerBase);
        SUBTIME(&time, &TimerBase->tb_Elapsed);
        last = TimerBase->tb_Platform.tb_LastTime;
        TimerClockUnlock(TimerBase);

        if ((LONG)time.tv_secs < 0)
            deadline = last + 1;
        else
            deadline = last + (UQUAD)time.tv_secs * TimerBase->tb_eclock_rate +
                       ((UQUAD)time.tv_micro * TimerBase->tb_eclock_rate) / 1000000ULL;

        /* 0 means "nothing pending" to the kernel */
        if (!deadline)
            deadline = 1;
    }

    kpt->kpt_Deadline = deadline;
    KrnPlatformTimerArm(kpt);
#if defined(__AROSEXEC_SMP__)
    if (ExecLockBase)
        ReleaseLock(TimerBase->tb_ListLock, 0);
#endif
}
