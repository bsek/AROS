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
#include "devicetree.h"

extern uintptr_t __uart_base;

static uint32_t root_cells(const char *name, uint32_t def)
{
    of_property_t *p = dt_find_property(dt_find_node("/"), name);

    return p ? AROS_BE2LONG(*(uint32_t *)p->op_value) : def;
}

/* The UART /chosen stdout-path names, without its ":options" */
static void find_uart(void)
{
    of_node_t *chosen = dt_find_node("/chosen");
    of_property_t *p = chosen ? dt_find_property(chosen, "stdout-path") : NULL;
    char path[64];
    of_node_t *uart;
    int i;

    if (!p)
        return;

    for (i = 0; i < (int)sizeof(path) - 1; i++)
    {
        char c = ((const char *)p->op_value)[i];

        if (!c || c == ':')
            break;
        path[i] = c;
    }
    path[i] = 0;

    if ((uart = dt_find_node(path)) != NULL &&
        (p = dt_find_property(uart, "reg")) != NULL)
    {
        volatile uint32_t *cell = p->op_value;
        uint32_t ac = root_cells("#address-cells", 2);
        uint64_t base = 0;

        for (i = 0; i < (int)ac; i++)
            base = (base << 32) | AROS_BE2LONG(*cell++);
        __uart_base = base;
    }
}

/* Every device on the root bus is MMIO, and all of it sits below RAM */
void platform_early(void)
{
    uint32_t ac = root_cells("#address-cells", 2);
    uint32_t sc = root_cells("#size-cells", 2);
    of_node_t *node;

    find_uart();

    ForeachNode(&dt_find_node("/")->on_children, node)
    {
        of_property_t *p = dt_find_property(node, "reg");
        volatile uint32_t *cell;
        uint32_t cells, used = 0;

        if (!p || !strncmp(node->on_name, "memory", 6))
            continue;

        cell = p->op_value;
        cells = p->op_length / 4;

        while (used + ac + sc <= cells)
        {
            uint64_t base = 0, size = 0;
            uint32_t i;

            for (i = 0; i < ac; i++)
                base = (base << 32) | AROS_BE2LONG(*cell++);
            for (i = 0; i < sc; i++)
                size = (size << 32) | AROS_BE2LONG(*cell++);
            used += ac + sc;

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
