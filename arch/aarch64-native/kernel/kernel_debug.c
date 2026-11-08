/*
    Copyright (C) 2024-2026, The AROS Development Team. All rights reserved.

    AArch64 low-level debug character output.
*/

#include <aros/kernel.h>
#include <inttypes.h>

#include <kernel_base.h>
#include <kernel_debug.h>
#include "kernel_intern.h"

/* Power of two, for the index mask */
#define KRN_DEBUGLOG_SIZE   (512 * 1024)

static struct KrnDebugLog krnDebugLog;
static char krnDebugLogBuf[KRN_DEBUGLOG_SIZE];

/* For KATTR_DebugLog: C:KLog writes it to a file on machines without a UART */
struct KrnDebugLog *krnGetDebugLog(void)
{
    krnDebugLog.kdl_Buffer = krnDebugLogBuf;
    krnDebugLog.kdl_Size = KRN_DEBUGLOG_SIZE;
    return &krnDebugLog;
}

/*
 * All bug()/KrnBug output ends up here. The generic rom/kernel stub discards
 * everything, leaving the kernel silent during boot. ARMI_PutChar is the
 * bootstrap's framebuffer console (KRN_FuncPutC), ARMI_SerPutChar the PL011;
 * both are set by the platform probe, which runs before the first bug().
 */
int krnPutC(int chr, struct KernelBase *KernelBase)
{
    if (chr == 0x03)
        __arm_arosintern.ARMI_PutChar = NULL;
    else
    {
        IPTR pos = __atomic_fetch_add(&krnDebugLog.kdl_Pos, 1, __ATOMIC_RELAXED);

        krnDebugLogBuf[pos & (KRN_DEBUGLOG_SIZE - 1)] = chr;

        if (__arm_arosintern.ARMI_PutChar)
            __arm_arosintern.ARMI_PutChar(chr);
        if (__arm_arosintern.ARMI_SerPutChar)
            __arm_arosintern.ARMI_SerPutChar(chr);
    }
    return 1;
}
