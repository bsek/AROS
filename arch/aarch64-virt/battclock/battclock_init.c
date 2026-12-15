/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: PL031 battclock.resource - finding the RTC
*/

#define DEBUG 0
#include <aros/debug.h>

#include <aros/kernel.h>
#include <aros/symbolsets.h>

#include <proto/exec.h>
#include <proto/kernel.h>
#include <proto/utility.h>

#include <fdt.h>

#include "battclock_intern.h"
#include "pl031.h"

static int BattClock_Init(struct BattClockBase *BattClockBase)
{
    APTR KernelBase = OpenResource("kernel.resource");
    APTR dtb = NULL;
    fdt_node_t rtc;
    UQUAD base;

    if (KernelBase)
        dtb = (APTR)GetTagData(KRN_FlattenedDeviceTree, 0, KrnGetBootInfo());

    /* No RTC is not an error: the resource then keeps the last write */
    if (!dtb || !FDT_Open(dtb))
        return 1;

    rtc = FDT_FindCompatible(FDT_NONE, "arm,pl031");
    if (rtc == FDT_NONE || !FDT_GetReg(rtc, 0, &base, NULL))
        return 1;

    /* Root bus devices are identity mapped as Device memory at boot */
    BattClockBase->bb_RTC = (volatile ULONG *)(IPTR)base;
    if (!(BattClockBase->bb_RTC[PL031_CR] & PL031_CR_START))
        BattClockBase->bb_RTC[PL031_CR] = PL031_CR_START;

    D(bug("[BattClock] PL031 at %p\n", BattClockBase->bb_RTC));

    return 1;
}

ADD2INITLIB(BattClock_Init, 0)
