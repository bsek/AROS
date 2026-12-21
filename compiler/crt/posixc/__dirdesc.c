/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Directory stream reading with ExAll()
*/

#include <proto/exec.h>
#include <proto/dos.h>

#include "__dirdesc.h"

#define DIRBUFSIZE 4096

struct ExAllData *__dir_next(DIR *dir, BPTR lock)
{
    struct ExAllData *ead;

    while (!dir->ead)
    {
        if (!dir->more)
        {
            SetIoErr(ERROR_NO_MORE_ENTRIES);
            return NULL;
        }

        if (!dir->eac)
        {
            dir->buf = AllocVec(DIRBUFSIZE, MEMF_ANY);
            dir->eac = AllocDosObject(DOS_EXALLCONTROL, NULL);
            if (!dir->buf || !dir->eac)
            {
                FreeVec(dir->buf);
                if (dir->eac)
                    FreeDosObject(DOS_EXALLCONTROL, dir->eac);
                dir->eac = NULL;
                SetIoErr(ERROR_NO_FREE_STORE);
                return NULL;
            }
        }

        /* The last batch may still hold entries */
        dir->more = ExAll(lock, dir->buf, DIRBUFSIZE, ED_TYPE, dir->eac);
        if (!dir->more && IoErr() != ERROR_NO_MORE_ENTRIES)
            return NULL;
        if (dir->eac->eac_Entries)
            dir->ead = dir->buf;
    }

    ead = dir->ead;
    dir->ead = ead->ed_Next;
    return ead;
}

void __dir_reset(DIR *dir, BPTR lock)
{
    if (dir->eac)
    {
        if (dir->more)
            ExAllEnd(lock, dir->buf, DIRBUFSIZE, ED_TYPE, dir->eac);
        FreeDosObject(DOS_EXALLCONTROL, dir->eac);
        FreeVec(dir->buf);
    }
    dir->eac  = NULL;
    dir->ead  = NULL;
    dir->more = TRUE;
}
