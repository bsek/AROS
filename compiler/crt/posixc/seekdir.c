/*
    Copyright (C) 1995-2012, The AROS Development Team. All rights reserved.
*/

#include <dos/dos.h>
#include <proto/dos.h>
#include "__fdesc.h"
#include "__dirdesc.h"

/*****************************************************************************

    NAME */

#include <dirent.h>

        void seekdir(

/*  SYNOPSIS */
        DIR *dir,
        off_t offset)

/*  FUNCTION

    INPUTS

    RESULT

    NOTES

    EXAMPLE

    BUGS

    SEE ALSO

    INTERNALS

******************************************************************************/
{
    int pos = offset;
    fdesc *desc = __getfdesc(dir->fd);
    if (!desc)
        return;

    __dir_reset(dir, desc->fcb->handle);

    if (offset > 1)
        for
        (
            pos = 2;
            (pos <= offset) && __dir_next(dir, desc->fcb->handle);
            pos++
        );
    dir->pos = pos;
}

