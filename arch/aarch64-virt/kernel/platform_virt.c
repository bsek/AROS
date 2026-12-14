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
#include "of_intern.h"
#include "io.h"

#include "gic400.h"
#include "gentimer.h"

/* PL011 registers */
#define UART_DR     0x00
#define UART_FR     0x18
#define UART_FR_RXFE    (1 << 4)
#define UART_FR_TXFF    (1 << 5)

/* The UART the bootstrap printed through */
extern uintptr_t krn_dbg_uart;

static int virt_strcmp(const char *a, const char *b)
{
    while (*a && (*a == *b))
    {
        a++;
        b++;
    }
    return *a - *b;
}

/* Whether a "compatible" string list holds compat */
static int virt_is_compatible(of_node_t *node, const char *compat)
{
    void *prop = dt_find_property(node, "compatible");
    const char *s;
    int len;

    if (!prop)
        return 0;

    s = dt_get_prop_value(prop);
    len = dt_get_prop_len(prop);
    while (len > 0)
    {
        int l = 0;

        if (!virt_strcmp(s, compat))
            return 1;
        while (s[l])
            l++;
        s += l + 1;
        len -= l + 1;
    }
    return 0;
}

/* The n-th address of a /node's "reg", in the root's cell sizes */
static uintptr_t virt_reg_addr(of_node_t *node, int n)
{
    void *acp = dt_find_property(dt_find_node("/"), "#address-cells");
    void *scp = dt_find_property(dt_find_node("/"), "#size-cells");
    void *prop = dt_find_property(node, "reg");
    int ac = acp ? AROS_BE2LONG(*(uint32_t *)dt_get_prop_value(acp)) : 2;
    int sc = scp ? AROS_BE2LONG(*(uint32_t *)dt_get_prop_value(scp)) : 2;
    uint32_t *cells;
    uintptr_t addr = 0;
    int i;

    if (!prop || dt_get_prop_len(prop) < (n + 1) * (ac + sc) * 4)
        return 0;

    cells = (uint32_t *)dt_get_prop_value(prop) + n * (ac + sc);
    for (i = 0; i < ac; i++)
        addr = (addr << 32) | AROS_BE2LONG(cells[i]);

    return addr;
}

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
    of_node_t *root = dt_find_node("/");
    of_node_t *node, *gic = NULL;

    if (!root || !virt_is_compatible(root, "linux,dummy-virt"))
        return FALSE;

    ForeachNode((struct List *)&root->on_children, node)
    {
        if (virt_is_compatible(node, "arm,cortex-a15-gic") ||
            virt_is_compatible(node, "arm,gic-400"))
        {
            gic = node;
            break;
        }
    }
    if (!gic)
    {
        bug("[Kernel] virt: no GICv2 in the device tree\n");
        return FALSE;
    }

    gic400_setbase(virt_reg_addr(gic, 0), virt_reg_addr(gic, 1));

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
