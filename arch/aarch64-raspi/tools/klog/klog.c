/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Write the kernel debug log to a file, for machines without a UART.

    Copies everything since boot, then new output once a second until
    Ctrl-C. The file is closed after every write so a hang loses at most
    the last second. An existing FILE is kept as FILE.old.

    Usage: Run >NIL: KLog <FILE>     (first line of S:Startup-Sequence)
*/

#include <aros/kernel.h>

#include <exec/types.h>
#include <dos/dos.h>

#include <proto/exec.h>
#include <proto/kernel.h>
#include <proto/dos.h>

#include <stdio.h>

#define TEMPLATE "FILE/A"

/* Append log bytes [from, to) to name; FALSE if it can't be written yet. */
static BOOL klog_write(CONST_STRPTR name, struct KrnDebugLog *log, IPTR from, IPTR to, BOOL first)
{
    BPTR fh;
    IPTR off, n;
    BOOL ok = TRUE;

    if (!(fh = Open(name, first ? MODE_NEWFILE : MODE_READWRITE)))
        return FALSE;
    Seek(fh, 0, OFFSET_END);

    while (ok && (from < to))
    {
        off = from % log->kdl_Size;
        n = to - from;
        if (n > log->kdl_Size - off)
            n = log->kdl_Size - off;
        ok = (Write(fh, log->kdl_Buffer + off, n) == (LONG)n);
        from += n;
    }
    Close(fh);
    return ok;
}

int main(void)
{
    APTR KernelBase = OpenResource("kernel.resource");
    struct KrnDebugLog *log;
    struct RDArgs *rda;
    IPTR args[1] = { 0 };
    char old[256];
    IPTR last = 0, pos;
    BOOL first = TRUE;

    if (!(rda = ReadArgs(TEMPLATE, args, NULL)))
    {
        PrintFault(IoErr(), "KLog");
        return RETURN_FAIL;
    }

    log = KernelBase ? (struct KrnDebugLog *)KrnGetSystemAttr(KATTR_DebugLog) : NULL;
    if (!log || (log == (struct KrnDebugLog *)-1))
    {
        PutStr("KLog: this kernel keeps no debug log\n");
        FreeArgs(rda);
        return RETURN_FAIL;
    }

    snprintf(old, sizeof(old), "%s.old", (char *)args[0]);
    DeleteFile(old);
    Rename((CONST_STRPTR)args[0], old);

    /* Stay ahead of busy programs */
    SetTaskPri(FindTask(NULL), 5);

    while (!(CheckSignal(SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C))
    {
        pos = __atomic_load_n(&log->kdl_Pos, __ATOMIC_ACQUIRE);
        if (pos - last > log->kdl_Size)
            last = pos - log->kdl_Size;     /* overwritten before we got to it */
        if ((pos != last || first)
            && klog_write((CONST_STRPTR)args[0], log, last, pos, first))
        {
            last = pos;
            first = FALSE;
        }
        Delay(50);
    }

    FreeArgs(rda);
    return RETURN_OK;
}
