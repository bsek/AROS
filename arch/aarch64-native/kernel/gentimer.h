/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Scheduler heartbeat from the ARM generic timer (CNTP or CNTV).
*/

#ifndef KERNEL_GENTIMER_H
#define KERNEL_GENTIMER_H

#include <exec/types.h>
#include <aros/aarch64/platformtimer.h>
#include <stdint.h>

/* EL1 non-secure physical and virtual timers, banked per core */
#define GENTIMER_PPI        30
#define GENTIMER_VIRT_PPI   27

/* The PPI of the timer in use */
extern uint32_t gentimer_ppi;
extern struct KrnPlatformTimer gentimer_kpt;

void gentimer_use_virtual(void);
void gentimer_tick(void);
uint64_t gentimer_get_time(void);
void gentimer_init_core(void);
APTR gentimer_init(APTR _kernelBase);
#if defined(__AROSEXEC_SMP__)
void gentimer_sched_tick(void);
#endif

#endif /* KERNEL_GENTIMER_H */
