/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: ReadBattClock() function.
*/

#include <proto/battclock.h>

#include "battclock_intern.h"
#include "pl031.h"

/* See rom/battclock/readbattclock.c for documentation */

AROS_LH0(ULONG, ReadBattClock,
         struct BattClockBase *, BattClockBase, 2, Battclock)
{
    AROS_LIBFUNC_INIT

    ULONG secs;

    if (!BattClockBase->bb_RTC)
        return BattClockBase->bb_Time;

    /* Before 1978 can't be expressed; treat it as unset */
    secs = BattClockBase->bb_RTC[PL031_DR];
    return (secs >= PL031_EPOCH_OFFSET) ? secs - PL031_EPOCH_OFFSET : 0;

    AROS_LIBFUNC_EXIT
} /* ReadBattClock */
