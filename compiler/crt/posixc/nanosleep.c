/*
    Copyright (C) 2008-2026, The AROS Development Team. All rights reserved.

    POSIX.1-2008 function nanosleep().
*/
#include <errno.h>
#include <unistd.h>

#include "__posixc_time.h"

/*****************************************************************************

    NAME */
#include <time.h>

        int nanosleep (

/*  SYNOPSIS */
        const struct timespec * req, struct timespec *rem)
        
/*  FUNCTION
        Suspends program execution for a given number of nanoseconds.

    INPUTS
        req - time to wait
        rem - remaining time, if nanosleep was interrupted by a signal

    RESULT
        0 on success, -1 on error

    NOTES
        Currently at most a resolution of milliseconds is supported.

    EXAMPLE

    BUGS

    SEE ALSO
        
    INTERNALS

******************************************************************************/
{
    ULONG secs, micro;

    /* Validate the requested interval (POSIX: EINVAL for an out-of-range
       nanosecond count or a NULL request). */
    if (req == NULL || req->tv_sec < 0 ||
        req->tv_nsec < 0 || req->tv_nsec > 999999999)
    {
        errno = EINVAL;
        return -1;
    }

    /* Round up: the wait must not be shorter than asked */
    micro = (req->tv_nsec + 999) / 1000;
    secs  = req->tv_sec + micro / 1000000;
    micro %= 1000000;

    /* Nothing to wait for */
    if ((secs || micro) && __posixc_delay(secs, micro) != 0)
    {
        /* Could not set up the timer device. */
        errno = EAGAIN;
        return -1;
    }

    if (rem)
    {
        rem->tv_sec = 0;
        rem->tv_nsec = 0;
    }

    return 0;
} /* nanosleep() */

