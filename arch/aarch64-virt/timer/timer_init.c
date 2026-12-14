/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Timer startup for the virt-aarch64 target.
*/

#define DEBUG 0
#include <aros/debug.h>

#include <aros/kernel.h>
#include <aros/symbolsets.h>
#include <exec/devices.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/execlock.h>
#include <proto/kernel.h>

#include "timer_intern.h"
#include "timervblank.h"

#define KernelBase LIBBASE->tb_KernelBase

/* Runs when the deadline placed in the shared descriptor comes due */
static void TimerInt(struct TimerBase *LIBBASE, struct ExecBase *SysBase)
{
    TimerClockRead(LIBBASE, TRUE, NULL, NULL);
    handleMicroHZ(LIBBASE, SysBase);
    Timer0Setup(LIBBASE);
}

static int hw_Init(struct TimerBase *LIBBASE)
{
    struct KrnPlatformTimer *kpt;

#if defined(__AROSEXEC_SMP__)
    struct ExecLockBase *ExecLockBase;
    if ((ExecLockBase = OpenResource("execlock.resource")) != NULL)
    {
        LIBBASE->tb_ExecLockBase = ExecLockBase;
        LIBBASE->tb_ListLock = AllocLock();
        LIBBASE->tb_ClockLock = AllocLock();
    }
#endif

    if (!KernelBase)
        return FALSE;

    kpt = (struct KrnPlatformTimer *)KrnGetSystemAttr(KATTR_PlatformTimer);
    if (!kpt || kpt == (APTR)-1 || !kpt->kpt_Frequency)
    {
        bug("[Timer] no usable platform timer\n");
        return FALSE;
    }

    LIBBASE->tb_Platform.tb_KPT = kpt;
    LIBBASE->tb_Platform.tb_LastTime = KrnPlatformTimerRead();

    /* The counter is the EClock; VBlank comes from the kernel tick */
    SysBase->VBlankFrequency    = 50;
    SysBase->ex_EClockFrequency = kpt->kpt_Frequency;
    LIBBASE->tb_eclock_rate     = kpt->kpt_Frequency;

    LIBBASE->tb_TimerIRQHandle = KrnAddIRQHandler(kpt->kpt_IRQ, TimerInt, LIBBASE, SysBase);
    if (!LIBBASE->tb_TimerIRQHandle)
        return FALSE;

    D(bug("[Timer] EClock %u Hz, IRQ %u\n", kpt->kpt_Frequency, kpt->kpt_IRQ));

    return vblank_Init(LIBBASE);
}

ADD2INITLIB(hw_Init, 0)
