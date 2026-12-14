#ifndef _AARCH64_VIRT_TIMER_PLATFORM_H
#define _AARCH64_VIRT_TIMER_PLATFORM_H
/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: virt-aarch64 timer device private structures
*/

#include <aros/aarch64/platformtimer.h>

/* The kernel's 50 Hz tick causes INTB_VERTB, which serves UNIT_VBLANK */
#define USE_VBLANK_INT

struct PlatformTimer
{
    struct KrnPlatformTimer *tb_KPT;        /* The kernel's timer, shared with us   */
    UQUAD                    tb_LastTime;   /* Counter at the last EClock update    */
};

struct TimerBase;
void Timer0Setup(struct TimerBase *TimerBase);

#endif /* _AARCH64_VIRT_TIMER_PLATFORM_H */
