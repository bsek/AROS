/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: boot_virt.c - QEMU arm virt hooks of the AArch64 bootstrap
*/

#include <exec/types.h>
#include <aros/macros.h>
#include <inttypes.h>
#include <string.h>
#include <stdint.h>

#include "boot.h"
#include "mmu.h"
#include <fdt.h>

extern uintptr_t __uart_base;

/* The UART /chosen stdout-path names, without its ":options" */
static void find_uart(void)
{
    CONST_STRPTR sp = FDT_GetPropStr(FDT_FindPath("/chosen"), "stdout-path");
    char path[64];
    UQUAD base;
    int i;

    if (!sp)
        return;

    for (i = 0; i < (int)sizeof(path) - 1 && sp[i] && sp[i] != ':'; i++)
        path[i] = sp[i];
    path[i] = 0;

    if (FDT_GetReg(FDT_FindPath(path), 0, &base, NULL))
        __uart_base = base;
}

/* Every device on the root bus is MMIO, and all of it sits below RAM */
void platform_early(void *dtb)
{
    fdt_node_t node;

    if (!FDT_Open(dtb))
        return;

    find_uart();

    for (node = FDT_FirstChild(FDT_Root()); node != FDT_NONE; node = FDT_NextSibling(node))
    {
        UQUAD base, size;
        ULONG i;

        if (!strcmp(FDT_NodeName(node), "memory"))
            continue;

        for (i = 0; FDT_GetReg(node, i, &base, &size); i++)
        {
            if (size)
                mmu_map_section(base, base, size, 0, 0, 3, 0);
        }
    }
}

void platform_init(void)
{
}

void platform_late(uint64_t first_mem_size)
{
}
