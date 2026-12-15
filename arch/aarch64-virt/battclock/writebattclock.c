/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: WriteBattClock() function.
*/

#include <proto/battclock.h>

#include "battclock_intern.h"
#include "pl031.h"

/* See rom/battclock/writebattclock.c for documentation */

AROS_LH1(void, WriteBattClock,
         AROS_LHA(ULONG, time, D0),
         struct BattClockBase *, BattClockBase, 3, Battclock)
{
    AROS_LIBFUNC_INIT

    BattClockBase->bb_Time = time;

    /* The counter is 32 bits from 1970, so this wraps in 2106 */
    if (BattClockBase->bb_RTC)
        BattClockBase->bb_RTC[PL031_LR] = time + PL031_EPOCH_OFFSET;

    AROS_LIBFUNC_EXIT
} /* WriteBattClock */
