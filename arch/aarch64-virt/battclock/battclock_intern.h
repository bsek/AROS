/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Internal data structures for the PL031 battclock.resource
*/

#ifndef BATTCLOCK_INTERN_H
#define BATTCLOCK_INTERN_H

/* rom/battclock includes this too, without our include paths */
#include <exec/types.h>
#include <exec/libraries.h>

struct BattClockBase
{
    struct Library      bb_LibNode;
    volatile ULONG      *bb_RTC;    /* NULL without a PL031 */
    ULONG               bb_Time;    /* last write, used without one */
};

#endif /* BATTCLOCK_INTERN_H */
