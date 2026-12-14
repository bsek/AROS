/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: QEMU arm virt machine: GICv2, the ARM generic timer, PSCI and a
          PL011, all found through the device tree.
*/

#include <aros/kernel.h>
#include <aros/symbolsets.h>

#include "kernel_base.h"

#include <proto/kernel.h>
#include <proto/exec.h>

#include <inttypes.h>

#include "kernel_intern.h"
#include "kernel_debug.h"
#include "io.h"

#include "gic400.h"
#include "gentimer.h"

#include <fdt.h>

/* PL011 registers */
#define UART_DR     0x00
#define UART_FR     0x18
#define UART_FR_RXFE    (1 << 4)
#define UART_FR_TXFF    (1 << 5)

/* The UART the bootstrap printed through */
extern uintptr_t krn_dbg_uart;

static void virt_ser_putc(uint8_t chr)
{
    if (!krn_dbg_uart)
        return;

    if (chr == '\n')
    {
        while (rd32le(krn_dbg_uart + UART_FR) & UART_FR_TXFF)
            ;
        wr32le(krn_dbg_uart + UART_DR, '\r');
    }
    while (rd32le(krn_dbg_uart + UART_FR) & UART_FR_TXFF)
        ;
    wr32le(krn_dbg_uart + UART_DR, chr);
}

static int virt_ser_getc(void)
{
    if (!krn_dbg_uart || (rd32le(krn_dbg_uart + UART_FR) & UART_FR_RXFE))
        return -1;

    return (int)(rd32le(krn_dbg_uart + UART_DR) & 0xff);
}

static IPTR virt_probe(struct ARM_Implementation *krnARMImpl, struct TagItem *msg)
{
    fdt_node_t gic;
    UQUAD dist, cpu;

    if (!FDT_Open((const void *)krnGetTagData(KRN_FlattenedDeviceTree, 0, msg)) ||
        !FDT_IsCompatible(FDT_Root(), (CONST_STRPTR)"linux,dummy-virt"))
        return FALSE;

    gic = FDT_FindCompatible(FDT_NONE, (CONST_STRPTR)"arm,cortex-a15-gic");
    if (gic == FDT_NONE)
        gic = FDT_FindCompatible(FDT_NONE, (CONST_STRPTR)"arm,gic-400");
    if (!FDT_GetReg(gic, 0, &dist, NULL) || !FDT_GetReg(gic, 1, &cpu, NULL))
    {
        bug("[Kernel] virt: no GICv2 in the device tree\n");
        return FALSE;
    }

    gic400_setbase(dist, cpu);

    krnARMImpl->ARMI_InitCore = &gic400_init_cpu;
    krnARMImpl->ARMI_SendIPI = &gic400_send_ipi;

    /* QEMU's TCG, HVF and KVM all give the guest the virtual timer */
    gentimer_use_virtual();
    krnARMImpl->ARMI_GetTime = &gentimer_get_time;
    krnARMImpl->ARMI_InitTimer = &gentimer_init;
#if defined(__AROSEXEC_SMP__)
    krnARMImpl->ARMI_InitTimerCore = &gentimer_init_core;
#endif

    krnARMImpl->ARMI_SerPutChar = &virt_ser_putc;
    krnARMImpl->ARMI_SerGetChar = &virt_ser_getc;

    krnARMImpl->ARMI_IRQInit = &gic400_irq_init;
    krnARMImpl->ARMI_IRQEnable = &gic400_irq_enable;
    krnARMImpl->ARMI_IRQDisable = &gic400_irq_disable;
    krnARMImpl->ARMI_IRQProcess = &gic400_irq_process;
    krnARMImpl->ARMI_IRQSetTarget = &gic400_irq_settarget;
    krnARMImpl->ARMI_IRQGetTarget = &gic400_irq_gettarget;

    /* Reset and power off go through PSCI */
    krnARMImpl->ARMI_Init = &krnStartCPUs;

    return TRUE;
}

ADD2SET(virt_probe, ARMPLATFORMS, 0);
